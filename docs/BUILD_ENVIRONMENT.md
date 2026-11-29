# Build environment — Linux Mint X11

This document prepares the developer workstation for the native Vulkan fork. It is a dependency plan, not evidence that packages have already been installed.

## Target workstation

- Linux Mint, Cinnamon, X11.
- AMD Radeon RX 5600 XT / RADV (NAVI10).
- Vulkan API target: 1.2.
- Xlib window and event loop; XRandR output selection; XInput2 only for the click event path if required.
- Existing upstream build system: xmake, retained initially.

## System packages

On Ubuntu-based Linux Mint releases, the expected initial package set is:

```bash
sudo apt update
sudo apt install --no-install-recommends \
  build-essential git pkg-config \
  libvulkan-dev libvulkan1 vulkan-tools mesa-vulkan-drivers \
  libx11-dev libxrandr-dev libxi-dev \
  glslang-tools spirv-tools \
  vulkan-validationlayers \
  x11-utils x11-xserver-utils
```

Package availability/names can vary by Mint base release. If a package is unavailable, inspect the configured Ubuntu/Mint repositories before substituting another package.

Install xmake using the official instructions: https://xmake.io/#/guide/installation

Do not install SDL, GLFW, Sokol, Slang, Qt WebEngine, FFmpeg, miniaudio, Wayland development packages or VMA for the target runtime.

## Verify the workstation

```bash
echo "SESSION=$XDG_SESSION_TYPE"
xrandr --query
vulkaninfo --summary
glslangValidator --version
spirv-val --version
xmake --version
```

Expected:
- SESSION is x11.
- The intended display output is connected and its active mode is known.
- Vulkan enumerates the RADV device and reports Vulkan 1.2 support.
- glslangValidator and spirv-val are available as build/validation tools.
- xmake is installed.

Do not infer success from installed packages alone. Save command output with the first build report.

## Optional diagnostics

Install only when needed:
- RenderDoc for frame capture: https://renderdoc.org/
- Radeon GPU Analyzer for shader analysis: https://gpuopen.com/rga/
- gdb for native debugging.
- clang-format for formatting if the repository adopts a checked-in style file.

## Runtime vs build dependencies

Build-only:
- C++ compiler and linker;
- xmake;
- glslangValidator;
- spirv-val;
- Vulkan validation layers (debug/testing only).

Expected runtime:
- Vulkan loader and compatible driver;
- X11/XRandR/XInput2 shared libraries actually linked by the final target;
- the application and its local scene assets.

The final list must be generated from the built executable's dynamic dependencies (for example ldd) and tested on a clean target environment. Do not copy the full development package list into runtime installation instructions.

## First local environment report

After installation, append:
- Linux Mint release and kernel;
- X11 session confirmation;
- GPU and Vulkan driver from vulkaninfo;
- output name/mode from xrandr;
- compiler and xmake versions;
- missing optional packages or validation-layer availability.

No renderer build can be claimed until source code and xmake target are present and a real build has been run.
