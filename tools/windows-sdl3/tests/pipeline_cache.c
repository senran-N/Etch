// Exercise the Windows SDK cache with real files and a deterministic driver.
// Only the driver sees the opaque payload. No test switches in the runtime.
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include "etch_d3d12_cache.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static Uint32 layout = 1, data = 21;
static int builds, hits, exports, releases;
static bool reject, removed, unsupported;
static ID3DBlob signature, binary;
static ID3D12PipelineState pipeline;

static LPVOID STDMETHODCALLTYPE blob_data(ID3DBlob *blob)
{
    return blob == &signature ? &layout : &data;
}

static SIZE_T STDMETHODCALLTYPE blob_size(ID3DBlob *blob)
{
    (void)blob;
    return sizeof(data);
}

static ULONG STDMETHODCALLTYPE release_blob(ID3DBlob *blob)
{
    (void)blob;
    ++releases;
    return 0;
}

static HRESULT STDMETHODCALLTYPE get_blob(ID3D12PipelineState *pso, ID3DBlob **out)
{
    if (pso != &pipeline) return E_INVALIDARG;
    ++exports;
    *out = &binary;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE create(ID3D12Device *device, const D3D12_GRAPHICS_PIPELINE_STATE_DESC *desc,
                                         REFIID iid, void **out)
{
    (void)device;
    (void)iid;
    if (desc->CachedPSO.pCachedBlob) {
        ++hits;
        if (reject) return E_INVALIDARG;
        if (desc->CachedPSO.CachedBlobSizeInBytes != sizeof(data) ||
            SDL_memcmp(desc->CachedPSO.pCachedBlob, &data, sizeof(data))) return E_FAIL;
    } else {
        ++builds;
    }
    *out = &pipeline;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE status(ID3D12Device *device)
{
    (void)device;
    return removed ? DXGI_ERROR_DEVICE_REMOVED : S_OK;
}

static HRESULT STDMETHODCALLTYPE support(ID3D12Device *device, D3D12_FEATURE feature, void *out, UINT size)
{
    (void)device;
    if (unsupported || feature != D3D12_FEATURE_SHADER_CACHE || size != sizeof(D3D12_FEATURE_DATA_SHADER_CACHE)) return E_FAIL;
    ((D3D12_FEATURE_DATA_SHADER_CACHE *)out)->SupportFlags = D3D12_SHADER_CACHE_SUPPORT_SINGLE_PSO;
    return S_OK;
}

int main(void)
{
    ID3D10BlobVtbl blobs = {.GetBufferPointer = blob_data, .GetBufferSize = blob_size, .Release = release_blob};
    ID3D12DeviceVtbl api = {.CheckFeatureSupport = support, .CreateGraphicsPipelineState = create,
                             .GetDeviceRemovedReason = status};
    ID3D12PipelineStateVtbl psos = {.GetCachedBlob = get_blob};
    ID3D12Device device = {&api};
    signature.lpVtbl = binary.lpVtbl = &blobs;
    pipeline.lpVtbl = &psos;

    char *base = SDL_GetCurrentDirectory();
    SDL_PropertiesID props = SDL_CreateProperties();
    CHECK(base && SDL_SetStringProperty(props, "Etch.d3d12.cacheRoot", base));
    SDL_free(base);
    EtchPsoCache cache = {0};
    LARGE_INTEGER driver = {.QuadPart = 7};
    DXGI_ADAPTER_DESC1 gpu = {0};
    unsupported = true;
    EtchPsoInit(&cache, &device, &gpu, driver, props);
    CHECK(!cache.directory[0]);
    unsupported = false;
    CHECK(SDL_SetNumberProperty(props, SDL_PROP_GPU_DEVICE_CREATE_D3D12_AGILITY_SDK_VERSION_NUMBER, 1));
    EtchPsoInit(&cache, &device, &gpu, driver, props);
    CHECK(!cache.directory[0]);
    CHECK(SDL_ClearProperty(props, SDL_PROP_GPU_DEVICE_CREATE_D3D12_AGILITY_SDK_VERSION_NUMBER));
    EtchPsoInit(&cache, &device, &gpu, driver, props);
    CHECK(cache.directory[0]);

    Uint32 vs = 41, ps = 42, copy = vs;
    D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = {0};
    desc.VS = (D3D12_SHADER_BYTECODE){&vs, sizeof(vs)};
    desc.PS = (D3D12_SHADER_BYTECODE){&ps, sizeof(ps)};
    ID3D12PipelineState *pso = NULL;
#define RUN() EtchPsoCreate(&cache, &device, &signature, &desc, NULL, &pso)
    CHECK(SUCCEEDED(RUN()) && builds == 1 && exports == 1);
    desc.VS.pShaderBytecode = &copy;
    CHECK(SUCCEEDED(RUN()) && hits == 1 && builds == 1 && !desc.CachedPSO.pCachedBlob);
    // Simulate new devices through the same DXGI inputs as the backend.
    ++gpu.AdapterLuid.LowPart;
    SDL_zero(cache);
    EtchPsoInit(&cache, &device, &gpu, driver, props);
    CHECK(SUCCEEDED(RUN()) && builds == 2 && exports == 2);
    ++driver.QuadPart;
    SDL_zero(cache);
    EtchPsoInit(&cache, &device, &gpu, driver, props);
    SDL_DestroyProperties(props);
    CHECK(SUCCEEDED(RUN()) && builds == 3 && exports == 3);
    ++copy;
    CHECK(SUCCEEDED(RUN()) && builds == 4);
    ++ps;
    CHECK(SUCCEEDED(RUN()) && builds == 5);
    ++layout;
    CHECK(SUCCEEDED(RUN()) && builds == 6);
    desc.RTVFormats[0] = DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
    CHECK(SUCCEEDED(RUN()) && builds == 7);
    desc.BlendState.RenderTarget[0].BlendEnable = TRUE;
    CHECK(SUCCEEDED(RUN()) && builds == 8);
    desc.DepthStencilState.DepthEnable = TRUE;
    CHECK(SUCCEEDED(RUN()) && builds == 9);
    ++cache.identity.schema;
    CHECK(SUCCEEDED(RUN()) && builds == 10);

    reject = true;
    removed = true;
    CHECK(FAILED(RUN()) && hits == 2 && builds == 10);
    removed = false;
    ++data;
    CHECK(SUCCEEDED(RUN()) && hits == 3 && builds == 11);
    reject = false;
    CHECK(SUCCEEDED(RUN()) && hits == 4 && builds == 11 && exports == 11 && releases == exports);
    desc.InputLayout.NumElements = 1;
    CHECK(SUCCEEDED(RUN()) && hits == 4 && builds == 12 && exports == 11);
    puts("D3D12 cache: relocation, device/driver, shaders, root layout, PSO state, schema, removal and repair passed");
    return 0;
}
