# Etch Mobile Platform Guide (Android & Apple iOS/iPadOS)

Etch supports **Android (API 24+, Vulkan 1.0+)** and **Apple iOS / iPadOS (iOS 15+, Metal 2.1+)** alongside Windows, macOS, and Linux using the same Orthodox C++20 and pure C99 (`<etch/etch_c.h>`) APIs.

## Architecture Highlights

- **Vulkan 1.0 Mobile Shader Compliance**: `etch_slug` binds at most **3 fragment storage buffers** (`<= 4` `maxPerStageDescriptorStorageBuffers` floor), splitting static glyph and dynamic vector fills at batch bind time with zero extra PSOs.
- **Background & Memory Safety**: `etch_sdl_event_watch` synchronously handles `SDL_EVENT_WILL_ENTER_BACKGROUND`, `SDL_EVENT_DID_ENTER_BACKGROUND`, `SDL_EVENT_WILL_ENTER_FOREGROUND`, `SDL_EVENT_DID_ENTER_FOREGROUND`, `SDL_EVENT_TERMINATING`, and `SDL_EVENT_LOW_MEMORY`:
  - Halts GPU command submissions while backgrounded (preventing iOS Metal background kills and Android destroyed-surface crashes).
  - Suspends Android swapchain claims while preserving `WindowUiState` (scroll offsets, focus, selections).
  - Automatically runs `etch::trim_memory(ctx, true)` and invokes host `LowMemoryFn` / `AppLifecycleFn`.
- **Native Touch Ergonomics**:
  - Automatic `SDL_HINT_TOUCH_MOUSE_EVENTS=0` deduplication on mobile platforms and ghost-hover clearing after `SDL_EVENT_FINGER_UP`.
  - Touch-slop (`8dp`) drag scrolling with child press cancellation, 1:1 tracking, release-velocity kinetic fling, damped rubber-band overscroll (`etch::scroll_overscroll` / `etch_scroll_overscroll`), 2-finger pinch synthesis on interactive canvases, and 450ms long-press recognition (`etch::long_press_triggered`).
  - Safe-area tracking (`SDL_GetWindowSafeArea`), soft keyboard insets (`window_keyboard_insets`), automatic keyboard avoidance scrolling, extended soft keyboard input types (`TextInputKind`, `TextCapitalization`), draggable touch text selection handles with floating Cut/Copy/Paste bar, and Android Back (`SDLK_AC_BACK`) dismissal stack.
- **Native Fonts, Haptics & Accessibility**:
  - **Android**: `/system/fonts` & `/product/fonts` + API 29+ `ASystemFontIterator`, JNI haptics, `Configuration.fontScale`, `ValueAnimator.areAnimatorsEnabled()`, and `android/src/main/java/org/etch/EtchBridge.java` (`WindowInsets.Type.ime()`, `ComponentCallbacks2`, TalkBack `AccessibilityNodeProvider`).
  - **Apple iOS/iPadOS**: CoreText `CTFontCreateUIFontForLanguage` + cascade list discovery, CoreText glyph rasterization, `UIImpactFeedbackGenerator`/`UISelectionFeedbackGenerator`, Dynamic Type (`preferredContentSizeCategory`), `UIAccessibilityIsReduceMotionEnabled`, `UIKeyboardWillChangeFrameNotification` observer, and VoiceOver `UIAccessibilityElement` bridge (`src/etch_a11y_ios.cpp`).

## Recommended Main Loop (SDL3 Main Callbacks)

Use `SDL_MAIN_USE_CALLBACKS` (`SDL_AppInit`, `SDL_AppEvent`, `SDL_AppIterate`, `SDL_AppQuit`) so UIKit owns the iOS run loop and Android `SDLActivity` runs cleanly without blocking the UI thread. Call `etch::create_mobile_window(...)`, skip rendering when `etch::app_lifecycle_state(ctx) != AppLifecycleState::Foreground`, and gate redraws with `etch::needs_window_redraw(ctx, win)` for 0% idle GPU work.

## Cross-Compiling Etch

### Android (NDK r29+, arm64-v8a / x86_64)

```sh
cmake -S . -B build-android-arm64 -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=android-24 \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="/path/to/android-arm64-sdl3-and-harfbuzz" \
  -DETCH_BUILD_EXAMPLES=OFF -DETCH_BUILD_TESTS=OFF -DETCH_COMPILE_SHADERS=OFF
cmake --build build-android-arm64 --parallel
```

Compile `android/src/main/java/org/etch/EtchBridge.java` into your Android app and call `EtchBridge.attachKeyboardInsets(activity)`, `EtchBridge.registerMemoryCallbacks(application)`, and `EtchBridge.installAccessibilityDelegate(sdlView)` from your `SDLActivity` subclass.

### Apple iOS / iPadOS (Xcode / CMake)

```sh
SDK_PATH="$(xcrun --sdk iphonesimulator --show-sdk-path)"
cmake -S . -B build-ios-sim -G Ninja \
  -DCMAKE_SYSTEM_NAME=iOS \
  -DCMAKE_OSX_SYSROOT="$SDK_PATH" \
  -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="/path/to/ios-sim-sdl3-and-harfbuzz" \
  -DETCH_BUILD_EXAMPLES=OFF -DETCH_BUILD_TESTS=OFF -DETCH_COMPILE_SHADERS=OFF
cmake --build build-ios-sim --parallel
```

For a complete runnable Android Gradle + Apple iOS host application pairing Etch with declarative TSX, see the companion `Inlay/platforms/android` and `Inlay/platforms/ios` templates.
