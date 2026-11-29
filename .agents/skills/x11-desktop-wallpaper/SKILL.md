---
name: x11-desktop-wallpaper
description: Implement the X11 desktop wallpaper window, EWMH properties, RandR output selection, cursor tracking, XI2 raw clicks and maximized-window pause behavior.
---

# X11 desktop wallpaper skill

## Project baseline

- Xlib is the platform API.
- XRandR selects one output per process.
- XInput2 provides optional raw button events.
- No SDL, Sokol App or Wayland in the first version.
- Wallpaper window must not steal focus or grab pointer/keyboard.

## Desktop window

Before mapping, set EWMH properties:

- _NET_WM_WINDOW_TYPE_DESKTOP;
- _NET_WM_STATE_BELOW;
- _NET_WM_STATE_STICKY;
- _NET_WM_STATE_SKIP_TASKBAR;
- _NET_WM_STATE_SKIP_PAGER.

Use RandR output geometry and explicit output name. Default to the primary output. Verify the result on Cinnamon; EWMH is a window-manager protocol, not a guarantee of identical behavior in every desktop environment.

## Cursor

Use XQueryPointer against the root window and transform root coordinates into the selected output's local coordinates. Normalize to [-1,1] in SceneState. Keep platform coordinate acquisition separate from scene smoothing.

## Click pulse

The wallpaper window may not receive ordinary button events because desktop icons or other windows can be above it. For the original click pulse, use XInput2 raw button press events selected on the root window:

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
- Destroy Vulkan surface/device resources before destroying the X11 window/display.
- Handle WM_DELETE_WINDOW and X connection loss.

## References

- Xlib: https://www.x.org/docs/X11/xlib.pdf
- EWMH: https://specifications.freedesktop.org/wm/latest-single/
- XInput2: https://www.x.org/docs/Xi/proto.pdf
- XISelectEvents: https://man.archlinux.org/man/extra/libxi/XISelectEvents.3.en
- XRandR: https://gitlab.freedesktop.org/xorg/lib/libxrandr
