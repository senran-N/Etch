# Etch Architecture

| Area | Design boundary |
|---|---|
| Etch | Native GPU UI kernel for Windows, macOS, Linux, Android, and iOS. Own rendering, layout, text, input, accessibility, motion, and foundational controls. |
| Inlay | Own declarative TSX, hot reload, rich documents, TeX, diagrams, and portals. Consume `<etch/etch_c.h>` from the sibling repository. |
| Host | Own application-specific composite authoring and application state. |
| UI model | Keep the UI kernel immediate-mode. Browser layout and retained widget inheritance stay outside the kernel. |
| Visual design | Use perceptual luminance steps, translucent borders, subtle elevation, linear-space blending, and auto-hiding overlay scrollbars. |
| Motion | Carry pointer velocity into spring releases, preserve layout continuity through FLIP, and honor OS reduced-motion preferences. |
| Media | Play animated GIF/WebP via frame deadlines, render `VideoSurface` / opt-in native decoders (`ETCH_ENABLE_NATIVE_VIDEO=ON`) with synchronized SDL PCM audio, and suspend work on hidden or reduced-motion surfaces. |
| Accessibility | Bridge the shared semantic tree (backed by an O(1) snapshot node-ID index) to Windows UI Automation, macOS NSAccessibility, Linux AT-SPI2, Android `AccessibilityNodeProvider`, iOS `UIAccessibility`, or AccessKit C 0.24. |

[Engineering contract and executable gates](AGENTS.md)
