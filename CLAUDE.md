# Etch Architecture

| Area | Design boundary |
|---|---|
| Etch | Native GPU UI kernel for Windows, macOS, Linux, Android, and iOS. Own rendering, layout, text, input, accessibility, motion, and foundational controls. |
| Inlay | Own declarative TSX, hot reload, rich documents, TeX, diagrams, and portals. Consume `<etch/etch_c.h>` from the sibling repository. |
| Host | Own application-specific composite authoring and application state. |
| UI model | Keep the UI kernel immediate-mode. Browser layout and retained widget inheritance stay outside the kernel. |
| Visual design | Use perceptual luminance steps, translucent borders, subtle elevation, linear-space blending, and auto-hiding overlay scrollbars. |
| Motion | Carry pointer velocity into spring releases, preserve layout continuity through FLIP, and honor OS reduced-motion preferences. |
| Accessibility | Bridge the shared semantic tree to UI Automation, NSAccessibility, and AT-SPI2 or AccessKit. |

[Engineering contract and executable gates](AGENTS.md)
