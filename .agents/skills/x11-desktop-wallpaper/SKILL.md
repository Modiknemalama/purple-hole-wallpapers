---
name: x11-desktop-wallpaper
description: Adapt and debug the existing upstream X11 desktop backend for the GARGANTUA-Δ9 fork.
---

# X11 desktop wallpaper skill

## Project baseline

- The target runtime owns a native Xlib window and event loop; it does not depend on Sokol App.
- Extract/adapt independent Xlib/XRandR/EWMH/pointer utilities from upstream `src/app/platform/x11_desktop/` where useful.
- XInput2 raw button events are optional; do not add a generic input framework.
- The target configuration is Cinnamon X11; do not add Wayland work while specializing this fork.

## Desktop window

Study the upstream X11 desktop helper for reusable algorithms, but own the window creation/lifecycle in native Xlib. The intended desktop semantics are:

- _NET_WM_WINDOW_TYPE_DESKTOP;
- _NET_WM_STATE_BELOW;
- _NET_WM_STATE_STICKY;
- _NET_WM_STATE_SKIP_TASKBAR;
- _NET_WM_STATE_SKIP_PAGER.

Use XRandR output geometry and explicit output name. Default to the primary output. Verify stacking on Cinnamon; EWMH is a protocol, not a guarantee of identical behavior in every desktop environment.

## Cursor

Use XQueryPointer against the root window. Transform root coordinates into selected-output local coordinates and normalize to [-1,1] in SceneState. Keep platform acquisition separate from scene smoothing.

## Click pulse

The wallpaper window may not receive ordinary button events because desktop icons or other windows can be above it. For the original click pulse, first inspect the existing upstream XI2/pointer event support. Only extend it if the existing path cannot deliver the required event:

- negotiate XI2 version;
- select XI_RawButtonPress for XIAllMasterDevices;
- process GenericEvent cookies and free event data;
- do not use XGrabPointer or keyboard grabs;
- if XI2 is unavailable, disable only click pulse and log a warning.

Raw events are delivered to selections on root windows and do not provide normal window-relative coordinates; use them only to trigger pulse state.

## Pause policy

Pause only when _NET_ACTIVE_WINDOW points to a window whose _NET_WM_STATE contains both:

- _NET_WM_STATE_MAXIMIZED_HORZ;
- _NET_WM_STATE_MAXIMIZED_VERT.

Do not equate _NET_WM_STATE_FULLSCREEN with maximized. The distinction is intentional. Poll at a low rate or respond to relevant root/property events; do not query every frame.

When paused, stop GPU submissions and avoid busy-spinning. On resume, reset the frame clock/dt accumulator so phase does not jump.

## Monitor changes and shutdown

- Subscribe to RandR screen/output change notifications.
- On output removal or resize, either recreate window/swapchain safely or exit with a clear error in the first implementation.
- Destroy Vulkan surface/device resources before destroying the X11 window/display. Keep platform and renderer shutdown ordering explicit.
- Handle WM_DELETE_WINDOW and X connection loss.

## References

- Xlib: https://www.x.org/docs/X11/xlib.pdf
- EWMH: https://specifications.freedesktop.org/wm/latest-single/
- XInput2: https://www.x.org/docs/Xi/proto.pdf
- XISelectEvents: https://man.archlinux.org/man/extra/libxi/XISelectEvents.3.en
- XRandR: https://gitlab.freedesktop.org/xorg/lib/libxrandr
