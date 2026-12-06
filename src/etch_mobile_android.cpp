#include "etch_internal.h"

#if defined(__ANDROID__)
#include <jni.h>

namespace etch {
namespace {

constexpr const char* kAndroidContextProperty = "etch.android.context";

bool android_jni_failed(JNIEnv* env) noexcept {
    if (!env->ExceptionCheck()) return false;
    env->ExceptionClear();
    return true;
}

jobject android_object_property(JNIEnv* env, jobject object, const char* name, const char* signature) noexcept {
    if (!object) return nullptr;
    jclass cls = env->GetObjectClass(object);
    if (!cls) return nullptr;
    jmethodID getter = env->GetMethodID(cls, name, signature);
    return getter ? env->CallObjectMethod(object, getter) : nullptr;
}

Context* android_window_context(SDL_Window* window) noexcept {
    return static_cast<Context*>(SDL_GetPointerProperty(
        SDL_GetWindowProperties(window), kAndroidContextProperty, nullptr));
}

struct AndroidKeyboardInsets {
    SafeAreaInsets pixels;
};

void SDLCALL android_apply_keyboard_insets(void* data) {
    auto* update = static_cast<AndroidKeyboardInsets*>(data);
    SDL_Window* window = SDL_GetKeyboardFocus();
    if (!window) {
        if (Context* ctx = current_context()) window = ctx->window;
    }
    if (window) {
        if (Context* ctx = android_window_context(window)) {
            WindowUiState* ui = window_ui(ctx, window);
            if (ui && ui->dpi_scale > 0.0f) {
                const float scale = ui->dpi_scale;
                const auto& p = update->pixels;
                set_window_keyboard_insets(ctx, {p.top / scale, p.right / scale, p.bottom / scale, p.left / scale}, window);
            }
        }
    }
    std::free(update);
}

void SDLCALL android_notify_low_memory(void*) {
    SDL_Event event = {};
    event.type = SDL_EVENT_LOW_MEMORY;
    SDL_PushEvent(&event);
}

} // namespace

void mobile_android_attach_window(Context* ctx, SDL_Window* window) noexcept {
    SDL_SetPointerProperty(SDL_GetWindowProperties(window), kAndroidContextProperty, ctx);
}

void mobile_android_detach_window(SDL_Window* window) noexcept {
    SDL_ClearProperty(SDL_GetWindowProperties(window), kAndroidContextProperty);
}

void mobile_trigger_haptic_android(HapticStyle style) noexcept {
    auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    if (!env) return;
    if (env->PushLocalFrame(12) < 0) {
        android_jni_failed(env);
        return;
    }
    auto activity = static_cast<jobject>(SDL_GetAndroidActivity());
    jobject window = android_object_property(env, activity, "getWindow", "()Landroid/view/Window;");
    jobject decor = android_jni_failed(env) ? nullptr
        : android_object_property(env, window, "getDecorView", "()Landroid/view/View;");
    if (!android_jni_failed(env) && decor) {
        jclass cls = env->GetObjectClass(decor);
        jmethodID perform = cls ? env->GetMethodID(cls, "performHapticFeedback", "(I)Z") : nullptr;
        if (perform) {
            // HapticFeedbackConstants in HapticStyle order.
            constexpr jint feedback[] = {4, 3, 0, 4, 16, 17, 17};
            const unsigned index = static_cast<unsigned>(style);
            const jint kind = feedback[index < ETCH_COUNTOF(feedback) ? index : 0u];
            const jboolean performed = env->CallBooleanMethod(decor, perform, kind);
            const bool failed = android_jni_failed(env);
            if ((failed || performed == JNI_FALSE) && kind >= 16) {
                env->CallBooleanMethod(decor, perform, jint{3});
            }
        }
    }
    android_jni_failed(env);
    env->PopLocalFrame(nullptr);
}

float mobile_query_text_scale_android() noexcept {
    auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    if (!env) return 1.0f;
    if (env->PushLocalFrame(12) < 0) {
        android_jni_failed(env);
        return 1.0f;
    }
    auto activity = static_cast<jobject>(SDL_GetAndroidActivity());
    jobject resources = android_object_property(env, activity, "getResources", "()Landroid/content/res/Resources;");
    jobject config = android_jni_failed(env) ? nullptr
        : android_object_property(env, resources, "getConfiguration", "()Landroid/content/res/Configuration;");
    float scale = 1.0f;
    if (!android_jni_failed(env) && config) {
        jclass cls = env->GetObjectClass(config);
        jfieldID field = cls ? env->GetFieldID(cls, "fontScale", "F") : nullptr;
        if (field) scale = env->GetFloatField(config, field);
    }
    if (android_jni_failed(env) || !std::isfinite(scale) || scale <= 0.0f) scale = 1.0f;
    env->PopLocalFrame(nullptr);
    return scale;
}

bool mobile_query_reduced_motion_android() noexcept {
    auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    if (!env) return false;
    if (env->PushLocalFrame(12) < 0) {
        android_jni_failed(env);
        return false;
    }
    jclass animator = env->FindClass("android/animation/ValueAnimator");
    jmethodID enabled = animator ? env->GetStaticMethodID(animator, "areAnimatorsEnabled", "()Z") : nullptr;
    bool reduced = enabled && env->CallStaticBooleanMethod(animator, enabled) == JNI_FALSE;
    if (android_jni_failed(env) || !enabled) {
        auto activity = static_cast<jobject>(SDL_GetAndroidActivity());
        jobject resolver = android_object_property(env, activity, "getContentResolver", "()Landroid/content/ContentResolver;");
        if (!android_jni_failed(env) && resolver) {
            jclass settings = env->FindClass("android/provider/Settings$Global");
            jmethodID get_float = settings ? env->GetStaticMethodID(
                settings, "getFloat", "(Landroid/content/ContentResolver;Ljava/lang/String;F)F") : nullptr;
            if (get_float) {
                jstring key = env->NewStringUTF("animator_duration_scale");
                if (key) reduced = env->CallStaticFloatMethod(settings, get_float, resolver, key, jfloat{1}) == 0.0f;
            }
        }
    }
    if (android_jni_failed(env)) reduced = false;
    env->PopLocalFrame(nullptr);
    return reduced;
}

bool mobile_query_locale_android(char* out, size_t cap) noexcept {
    if (!out || cap < 2u) return false;
    out[0] = '\0';
    auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    if (!env) return false;
    if (env->PushLocalFrame(12) < 0) {
        android_jni_failed(env);
        return false;
    }
    jstring tag = nullptr;
    if (jclass bridge = env->FindClass("org/etch/EtchBridge")) {
        if (jmethodID query = env->GetStaticMethodID(bridge, "queryLocale", "()Ljava/lang/String;")) {
            tag = static_cast<jstring>(env->CallStaticObjectMethod(bridge, query));
        }
    }
    if (android_jni_failed(env)) tag = nullptr;
    if (!tag) {
        if (jclass locale_cls = env->FindClass("java/util/Locale")) {
            jmethodID get_def = env->GetStaticMethodID(locale_cls, "getDefault", "()Ljava/util/Locale;");
            jmethodID to_tag = env->GetMethodID(locale_cls, "toLanguageTag", "()Ljava/lang/String;");
            if (get_def && to_tag) {
                if (jobject def_loc = env->CallStaticObjectMethod(locale_cls, get_def)) {
                    if (!android_jni_failed(env)) {
                        tag = static_cast<jstring>(env->CallObjectMethod(def_loc, to_tag));
                    }
                }
            }
        }
        if (android_jni_failed(env)) tag = nullptr;
    }
    bool copied = false;
    if (tag) {
        if (const char* utf = env->GetStringUTFChars(tag, nullptr)) {
            size_t j = 0u;
            while (utf[j] != '\0' && utf[j] != '.' && utf[j] != '@' && j + 1u < cap) {
                out[j] = (utf[j] == '_') ? '-' : utf[j];
                ++j;
            }
            out[j] = '\0';
            copied = (j > 0u);
            env->ReleaseStringUTFChars(tag, utf);
        }
    }
    android_jni_failed(env);
    env->PopLocalFrame(nullptr);
    return copied;
}

} // namespace etch

extern "C" JNIEXPORT void JNICALL Java_org_etch_EtchBridge_nativeSetKeyboardInsets(
    JNIEnv*, jclass, jfloat top, jfloat right, jfloat bottom, jfloat left)
{
    auto* update = static_cast<etch::AndroidKeyboardInsets*>(std::malloc(sizeof(etch::AndroidKeyboardInsets)));
    if (!update) return;
    update->pixels = {top, right, bottom, left};
    if (!SDL_RunOnMainThread(etch::android_apply_keyboard_insets, update, false)) std::free(update);
}

extern "C" JNIEXPORT void JNICALL Java_org_etch_EtchBridge_nativeNotifyLowMemory(JNIEnv*, jclass) {
    SDL_RunOnMainThread(etch::android_notify_low_memory, nullptr, false);
}
#endif
