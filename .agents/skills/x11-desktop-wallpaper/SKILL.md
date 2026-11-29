---
name: x11-desktop-wallpaper
description: Adapt and debug the existing upstream X11 desktop backend for the GARGANTUA-Δ9 fork.
---

# X11 desktop wallpaper skill

## Project baseline

- Reuse upstream `src/app/platform/x11_desktop/` and its integration with the existing Sokol app/event loop.
- Preserve the upstream output selection, window lifecycle and pointer source unless a verified defect requires a change.
- XInput2 raw button events are optional and should reuse the existing pointer/input infrastructure.
- Do not create a parallel Xlib windowing subsystem.
- The target configuration is Cinnamon X11; do not add Wayland work while specializing this fork.

## Desktop window

Inspect the existing upstream window creation and EWMH path first. Change only the required behavior. The intended desktop semantics are:

- _NET_WM_WINDOW_TYPE_DESKTOP;
- _NET_WM_STATE_BELOW;
- _NET_WM_STATE_STICKY;
- _NET_WM_STATE_SKIP_TASKBAR;
- _NET_WM_STATE_SKIP_PAGER.

Use the existing upstream RandR/output geometry implementation. Verify explicit output selection and stacking on Cinnamon; EWMH is a window-manager protocol, not a guarantee of identical behavior in every desktop environment.

## Cursor

Prefer the existing upstream X11 pointer source. Verify coordinate space and output offsets before changing it. Keep platform coordinate acquisition separate from scene smoothing.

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
- Preserve upstream platform shutdown ordering. Do not introduce standalone Vulkan surface/device teardown in this module.
- Handle WM_DELETE_WINDOW and X connection loss.

## References

- Xlib: https://www.x.org/docs/X11/xlib.pdf
- EWMH: https://specifications.freedesktop.org/wm/latest-single/
- XInput2: https://www.x.org/docs/Xi/proto.pdf
- XISelectEvents: https://man.archlinux.org/man/extra/libxi/XISelectEvents.3.en
- XRandR: https://gitlab.freedesktop.org/xorg/lib/libxrandr
