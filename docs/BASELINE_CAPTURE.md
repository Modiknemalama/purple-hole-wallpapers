# Visual Baseline Capture — GARGANTUA-Δ9

Status: screenshot captured; reproducibility metadata and renderer log are still required.
Date prepared: 2026-11-29.

## Purpose

Before writing the new renderer, record a reproducible output from the last known working `linux-wallpaperengine` build. This is the visual acceptance baseline for the Vulkan port.

A native 1920×1080 screenshot was captured from the linux-wallpaperengine X11 window on 2026-11-29. The image is currently attached to the development conversation; it has not yet been committed to this repository. Exact launch arguments, engine commit, stable-run duration, FPS evidence and renderer log are still missing, so this is a captured visual baseline but not yet a fully reproducible run record.

## Known target environment

- Linux Mint, Cinnamon, X11.
- AMD Radeon RX 5600 XT, RADV / NAVI10.
- Output previously used: `HDMI-A-0`.
- Display mode previously used: 1920×1080.
- Target frame cap: 60 FPS.
- Scene render scale configured in SceneScript: `OUTPUT_SCALE = 0.55`.
- Expected raymarch target at 1920×1080: 1056×594.
- No audio is part of this project or baseline.

These are the last known environment values from project history. Confirm them on the capture machine rather than assuming they have not changed.

## Capture procedure

1. Start a Cinnamon X11 session.
2. Close or minimize other windows and ensure the wallpaper is visible.
3. Confirm the output and mode:

   ```bash
   echo "SESSION=$XDG_SESSION_TYPE"
   xrandr --query
   ```

4. Start the last known working `linux-wallpaperengine` build using the exact command or launcher that produced the current scene. Do not change shader values, camera values, resolution options or performance options for this capture.
5. Save the complete launch command and relevant launcher/config files alongside the capture.
6. Let the scene run for at least 10 seconds after launch so transient initialization effects settle.
7. Capture the renderer's own X11 window at native display resolution (not the root window / whole desktop). The successful capture in this session used ImageMagick `import` with the renderer window ID discovered by `xwininfo`: 

   ```bash
   xwininfo
   # Select the image area; confirmed window: "lwe-desktop HDMI-A-0 6557", ID 0x4a0002e, 1920×1080
   import -window 0x4a0002e "$HOME/GARGANTUA-baseline/gargantua-baseline.png"
   identify "$HOME/GARGANTUA-baseline/gargantua-baseline.png"
   ```

   The resulting uploaded image was independently inspected as 1920×1080 RGBA. The X11 window ID is session-specific; rediscover it with `xwininfo` on future runs. Do not use `import -window root` for this project baseline because that includes the desktop composition rather than the renderer window.

   If ImageMagick is unavailable:

   ```bash
   mkdir -p "$HOME/GARGANTUA-baseline"
   import -window root "$HOME/GARGANTUA-baseline/gargantua-baseline.png"
   ```

   If `import` is unavailable, use the desktop screenshot tool, ensuring it captures the full display without scaling or cropping.

8. Save the renderer log from the same run. If the launcher does not already save one, rerun with stdout/stderr redirected to a file, keeping the launch arguments unchanged.
9. Record the following metadata:
   - actual output name and mode;
   - screenshot pixel dimensions;
   - exact launch command;
   - commit hash of `linux-wallpaperengine`;
   - whether the image was captured after a stable 10-second run;
   - FPS cap and observed FPS if available;
   - actual raymarch target size if the log exposes it.

## Important resolution distinction

The upstream CLI source confirms that `--resolution` is parsed as the effect-resolution setting (the legacy alias is `--effect-resolution`); it is **not** the desktop output/window size. Do not add `--resolution 1920x1080` to mean “capture at 1920×1080”. The physical output mode is selected through XRandR / the output window.

The scene script separately sets `uRes` to output dimensions × 0.55. The old engine has its own effect-target sizing rules, and `pixel_exact` can affect whether an effect target is resized. Therefore, retain the exact `--resolution` value from the last known working launch command (or leave it absent if it was absent). Do not change it during baseline capture. The actual allocated raymarch target dimensions must be established from the debug log or source instrumentation.

At a 1920×1080 output, the intended new renderer target is 1056×594. The baseline capture should preserve the old engine's current behavior, even if its actual target differs. Record that difference instead of silently changing the old launch settings.

## Deliverables to attach to the project/chat

- `gargantua-baseline.png` — unscaled full-resolution screenshot.
- `baseline-run.txt` — exact command and environment metadata.
- `baseline.log` — complete log, or a filtered copy plus the unfiltered original.
- Optional: `baseline-target-info.txt` — render-target dimensions and timing measurements.

Do not commit a screenshot as the official baseline until its resolution, source build and launch configuration are known.

## Visual comparison checklist

Compare the new renderer against the baseline in this order:

1. Overall framing and black-hole position/size.
2. Accretion-disk silhouette, brightness and violet/cyan balance.
3. Gravitational lensing and ring structure.
4. Starfield distribution and streak appearance.
5. Glow, chromatic aberration, grain, vignette and glitch details.
6. Cursor parallax response.
7. Click pulse shape and 1.6-second decay.

Use the same output dimensions and a matched animation phase when possible. For moving scenes, a single screenshot is not enough to prove temporal equivalence; capture a short sequence at a known phase as a later refinement.

## Current status

- [x] Visual reference image received in chat (1919×1041).
- [x] Expected new raymarch target calculated (1056×594 at 1920×1080 and scale 0.55).
- [x] Old-engine window screenshot captured at 1920×1080 (ImageMagick `import -window`, not root-window capture).
- [ ] Exact launch command and engine commit recorded.
- [x] Meaning of old-engine `--resolution` option verified: effect-resolution override, not display mode.
- [ ] Old engine's actual raymarch target dimensions verified.
- [ ] Exact launch command, engine commit, stable-run duration, FPS and renderer log recorded.
- [ ] Baseline image added to repository (currently available as a conversation attachment only).

Stage 0 remains open until the launch/run metadata and log are recorded and the image is added to the repository. The screenshot itself is captured and dimension-verified.

## Source package and engine revision

The prior working scene implementation is maintained in [Modiknemalama/Gargantua-Delta9 PR #1](https://github.com/Modiknemalama/Gargantua-Delta9/pull/1), head branch `fix/vulkan-hdr-camera-x11`, head commit `34bac7b1662ef22ba31f9f7e76cb706983fb34d7`. The PR states that its engine patches were prepared against upstream `AzPepoze/linux-wallpaperengine` commit `dbc43d6447609a8845817fe0d5fb5bc473bee625`. This is the source revision to use when reproducing the old renderer, rather than blindly building the current upstream tip.

The PR launch script's configured behavior is: X11; primary connected output (or first connected output fallback); output-derived effect resolution at 55% with even dimensions; `--fps 60`; `--pointer x11`; `--scaling fill`; `--screen-root <output>`; `--layer bottom`; `--transition none`; local `assets`; `--no-web-devtools`. This documents the PR's intended launch configuration, not proof that this exact script/argument set produced the captured screenshot. The exact command used for the captured run still needs confirmation.

The PR's scene-side source is useful for reconstructing the old scene behavior: a 1920×1080 orthogonal canvas; a 0.55 effect resolution scale; two passes (raymarch then post); smoothed X11 pointer-driven camera; phase drift; a 1.6-second click pulse; composition offset and -14° roll. The PR also includes a camera pitch clamp and patches for RGBA16F named offscreen render targets and recursive X11 window-name lookup.

**Audio exclusion for the new project:** PR #1 still contains an ambient WAV layer and audio-related build dependencies. These are historical source material only and must not be carried into `purple-hole-wallpapers`; the new renderer remains permanently audio-free.
