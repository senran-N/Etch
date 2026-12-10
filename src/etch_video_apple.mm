#import <AVFoundation/AVFoundation.h>
#import <CoreVideo/CoreVideo.h>
#include "etch_internal.h"

@interface EtchAssetVideo : NSObject {
  @public
    etch::NativeVideoBridge bridge;
    AVURLAsset* asset;
    AVAssetTrack* track;
    AVAssetReader* reader;
    AVAssetReaderTrackOutput* output;
    AVAssetTrack* audioTrack;
    AVAssetReader* audioReader;
    AVAssetReaderTrackOutput* audioOutput;
    CMSampleBufferRef audioSample;
    NSMutableData* audioScratch;
    bool audioRequested, audioReady, audioFailed;
    int64_t audioSeek;
    uint8_t* rgba;
    size_t capacity;
    uint64_t nextTime, durationMs;
}
@end
@implementation EtchAssetVideo
- (void)dealloc {
    [reader cancelReading];
    [audioReader cancelReading];
    if (audioSample)
        CFRelease(audioSample);
    std::free(rgba);
}
@end

namespace etch {
namespace {
bool apple_media_seek(EtchAssetVideo* v, uint64_t ms) {
    [v->reader cancelReading];
    NSError* error = nil;
    v->reader = [[AVAssetReader alloc] initWithAsset:v->asset error:&error];
    NSDictionary* settings = @{
        (__bridge NSString*)
        kCVPixelBufferPixelFormatTypeKey : @(v->bridge.desc.transfer == NativeVideoTransfer::GpuImport
                                                 ? kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange
                                                 : kCVPixelFormatType_32BGRA),
        (__bridge NSString*)kCVPixelBufferMetalCompatibilityKey : @YES,
        (__bridge NSString*)kCVPixelBufferIOSurfacePropertiesKey : @{}
    };
    v->output = [[AVAssetReaderTrackOutput alloc] initWithTrack:v->track outputSettings:settings];
    v->output.alwaysCopiesSampleData = NO;
    if (![v->reader canAddOutput:v->output])
        return false;
    [v->reader addOutput:v->output];
    v->reader.timeRange = CMTimeRangeMake(CMTimeMake(static_cast<int64_t>(ms), 1000), kCMTimePositiveInfinity);
    return [v->reader startReading];
}
SDL_GPUTexture* apple_media_frame(void* user, SDL_GPUDevice* device, uint64_t gen, uint64_t pos, uint64_t* start,
                                  uint64_t* end, uint32_t* w, uint32_t* h) {
    @autoreleasepool {
        auto* v = (__bridge EtchAssetVideo*)user;
        if (v->durationMs && pos >= v->durationMs)
            pos = v->durationMs - 1u;
        if (pos > INT64_MAX)
            return nullptr;
        if (!v->reader || pos < v->nextTime || pos - v->nextTime > 300u) {
            if (!apple_media_seek(v, pos))
                return nullptr;
        }
        for (;;) {
            CMSampleBufferRef sample = [v->output copyNextSampleBuffer];
            if (!sample)
                return nullptr;
            const CMTime pts = CMTimeConvertScale(CMSampleBufferGetPresentationTimeStamp(sample), 1000,
                                                  kCMTimeRoundingMethod_RoundTowardZero);
            const CMTime dur = CMTimeConvertScale(CMSampleBufferGetDuration(sample), 1000,
                                                  kCMTimeRoundingMethod_RoundTowardPositiveInfinity);
            const uint64_t ms = CMTIME_IS_NUMERIC(pts) && pts.value > 0 ? uint64_t(pts.value) : 0;
            v->nextTime = ms + (CMTIME_IS_NUMERIC(dur) && dur.value > 0 ? uint64_t(dur.value) : 33u);
            if (v->nextTime <= pos) {
                CFRelease(sample);
                continue;
            }
            CVPixelBufferRef image = CMSampleBufferGetImageBuffer(sample);
            SDL_GPUTexture* result = nullptr;
            if (image) {
                *w = uint32_t(CVPixelBufferGetWidth(image));
                *h = uint32_t(CVPixelBufferGetHeight(image));
                if (v->bridge.desc.transfer == NativeVideoTransfer::GpuImport) {
                    if (CVPixelBufferGetIOSurface(image))
                        result =
                            v->bridge.desc.import(v->bridge.desc.user_data, device, gen,
                                                  uint32_t(NativeVideoSample::CVPixelBuffer), image, 0, *w, *h);
                } else if (*w && *h && *w <= 8192 && *h <= 8192 &&
                           CVPixelBufferLockBaseAddress(image, kCVPixelBufferLock_ReadOnly) == kCVReturnSuccess) {
                    const size_t need = size_t(*w) * (*h) * 4u;
                    if (need > v->capacity) {
                        auto* data = static_cast<uint8_t*>(std::realloc(v->rgba, need));
                        if (data) {
                            v->rgba = data;
                            v->capacity = need;
                        }
                    }
                    if (need <= v->capacity) {
                        const auto* base = static_cast<const uint8_t*>(CVPixelBufferGetBaseAddress(image));
                        size_t pitch = CVPixelBufferGetBytesPerRow(image);
                        for (uint32_t row = 0; row < *h; ++row) {
                            auto* dst = v->rgba + size_t(row) * (*w) * 4;
                            const auto* src = base + size_t(row) * pitch;
                            for (uint32_t x = 0; x < *w; ++x, src += 4, dst += 4) {
                                dst[0] = src[2];
                                dst[1] = src[1];
                                dst[2] = src[0];
                                dst[3] = src[3];
                            }
                        }
                        result = media_upload_rgba(v->bridge, v->rgba, *w, *h, *w * 4u);
                    }
                    CVPixelBufferUnlockBaseAddress(image, kCVPixelBufferLock_ReadOnly);
                }
                if (result) {
                    *start = std::min(ms, pos);
                    *end = v->durationMs && v->nextTime >= v->durationMs ? UINT64_MAX : v->nextTime;
                }
            }
            CFRelease(sample);
            return result;
        }
    }
}
void apple_media_reset(void* user, SDL_GPUDevice* device) {
    auto* v = (__bridge EtchAssetVideo*)user;
    media_reset_bridge(v->bridge, device);
    [v->reader cancelReading];
    v->reader = nil;
    v->output = nil;
}
VideoPcmRead apple_audio_pcm(void* user, int64_t seek, VideoPcm* out) {
    auto* v = (__bridge EtchAssetVideo*)user;
    @autoreleasepool {
        if (v->audioSample) {
            CFRelease(v->audioSample);
            v->audioSample = nullptr;
        }
        AVAssetTrack* track = nil;
        @synchronized(v) {
            if (!v->audioRequested) {
                v->audioRequested = true;
                if (@available(macOS 12.0, iOS 15.0, *)) {
                    [v->asset loadTracksWithMediaType:AVMediaTypeAudio
                                    completionHandler:^(NSArray<AVAssetTrack*>* tracks, NSError* error) {
                                      @synchronized(v) {
                                          v->audioTrack = tracks.firstObject;
                                          v->audioFailed = error != nil;
                                          v->audioReady = true;
                                      }
                                    }];
                } else {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
                    v->audioTrack = [v->asset tracksWithMediaType:AVMediaTypeAudio].firstObject;
#pragma clang diagnostic pop
                    v->audioReady = true;
                }
            }
            if (seek >= 0)
                v->audioSeek = seek;
            if (!v->audioReady)
                return VideoPcmRead::Again;
            if (v->audioFailed)
                return VideoPcmRead::Error;
            track = v->audioTrack;
        }
        if (!track)
            return VideoPcmRead::NoTrack;
        if (!v->audioReader || v->audioSeek >= 0) {
            [v->audioReader cancelReading];
            NSError* error = nil;
            v->audioReader = [[AVAssetReader alloc] initWithAsset:v->asset error:&error];
            v->audioOutput = [[AVAssetReaderTrackOutput alloc] initWithTrack:track
                                                              outputSettings:@{
                                                                  AVFormatIDKey : @(kAudioFormatLinearPCM),
                                                                  AVLinearPCMBitDepthKey : @32,
                                                                  AVLinearPCMIsFloatKey : @YES,
                                                                  AVLinearPCMIsNonInterleaved : @NO,
                                                                  AVLinearPCMIsBigEndianKey : @NO
                                                              }];
            if (!v->audioReader || ![v->audioReader canAddOutput:v->audioOutput])
                return VideoPcmRead::Error;
            [v->audioReader addOutput:v->audioOutput];
            const auto target = CMTimeMake(std::max<int64_t>(v->audioSeek, 0), 1000000);
            v->audioReader.timeRange = CMTimeRangeMake(target, kCMTimePositiveInfinity);
            v->audioSeek = -1;
            if (![v->audioReader startReading])
                return VideoPcmRead::Error;
        }
        v->audioSample = [v->audioOutput copyNextSampleBuffer];
        if (!v->audioSample)
            return v->audioReader.status == AVAssetReaderStatusCompleted ? VideoPcmRead::End : VideoPcmRead::Error;
        const auto* asbd =
            CMAudioFormatDescriptionGetStreamBasicDescription(CMSampleBufferGetFormatDescription(v->audioSample));
        auto* block = CMSampleBufferGetDataBuffer(v->audioSample);
        if (!asbd || !block || asbd->mChannelsPerFrame < 1 || asbd->mChannelsPerFrame > 8 ||
            asbd->mBitsPerChannel != 32 || !(asbd->mFormatFlags & kAudioFormatFlagIsFloat) ||
            (asbd->mFormatFlags & kAudioFormatFlagIsNonInterleaved) || asbd->mSampleRate < 8000 ||
            asbd->mSampleRate > 192000)
            return VideoPcmRead::Error;
        size_t contiguous = 0, size = 0;
        char* ptr = nullptr;
        if (CMBlockBufferGetDataPointer(block, 0, &contiguous, &size, &ptr) != kCMBlockBufferNoErr || !size ||
            size > 65536u * asbd->mChannelsPerFrame * sizeof(float))
            return VideoPcmRead::Error;
        if (contiguous != size) {
            if ([v->audioScratch length] < size)
                v->audioScratch = [NSMutableData dataWithLength:size];
            if (!v->audioScratch ||
                CMBlockBufferCopyDataBytes(block, 0, size, v->audioScratch.mutableBytes) != kCMBlockBufferNoErr)
                return VideoPcmRead::Error;
            ptr = static_cast<char*>(v->audioScratch.mutableBytes);
        }
        const auto ts = CMTimeConvertScale(CMSampleBufferGetPresentationTimeStamp(v->audioSample), 1000000,
                                           kCMTimeRoundingMethod_Default);
        if (!CMTIME_IS_NUMERIC(ts) || size % (sizeof(float) * asbd->mChannelsPerFrame))
            return VideoPcmRead::Error;
        *out = {reinterpret_cast<const float*>(ptr), uint64_t(std::max<int64_t>(ts.value, 0)),
                uint32_t(size / (sizeof(float) * asbd->mChannelsPerFrame)), asbd->mChannelsPerFrame,
                uint32_t(asbd->mSampleRate)};
        return VideoPcmRead::Data;
    }
}
void apple_media_close(void* user) { (void)CFBridgingRelease(user); }
uint64_t apple_media_timing(void* user, bool* exhausted) {
    auto* v = (__bridge EtchAssetVideo*)user;
    *exhausted = v->reader.status == AVAssetReaderStatusCompleted;
    return v->durationMs ? v->durationMs : UINT64_MAX;
}
} // namespace
VideoSurface* open_platform_video(Context* ctx, const NativeVideoDesc& desc) noexcept {
    @autoreleasepool {
        NSString* path = [NSString stringWithUTF8String:desc.source];
        if (!path)
            return nullptr;
        NSURL* url = [NSURL URLWithString:path];
        if (!url.scheme.length)
            url = [NSURL fileURLWithPath:path];
        if (!url)
            return nullptr;
        EtchAssetVideo* v = [[EtchAssetVideo alloc] init];
        v->bridge.ctx = ctx;
        v->bridge.desc = desc;
        v->asset = [AVURLAsset URLAssetWithURL:url options:nil];
        if (@available(macOS 12.0, iOS 15.0, *)) {
            dispatch_semaphore_t done = dispatch_semaphore_create(0);
            [v->asset loadTracksWithMediaType:AVMediaTypeVideo
                            completionHandler:^(NSArray<AVAssetTrack*>* tracks, NSError* error) {
                              if (!error)
                                  v->track = tracks.firstObject;
                              dispatch_semaphore_signal(done);
                            }];
            dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
        } else {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
            v->track = [v->asset tracksWithMediaType:AVMediaTypeVideo].firstObject;
#pragma clang diagnostic pop
        }
        if (!v->track || !apple_media_seek(v, 0))
            return nullptr;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        const auto duration =
            CMTimeConvertScale(v->asset.duration, 1000, kCMTimeRoundingMethod_RoundTowardPositiveInfinity);
#pragma clang diagnostic pop
        if (CMTIME_IS_NUMERIC(duration) && duration.value > 0)
            v->durationMs = uint64_t(duration.value);
        void* owned = (__bridge_retained void*)v;
        auto* s = create_video_surface(ctx, {owned, apple_media_frame, apple_media_reset, apple_media_close,
                                             apple_media_timing, apple_audio_pcm});
        if (!s)
            apple_media_close(owned);
        return s;
    }
}
} // namespace etch
