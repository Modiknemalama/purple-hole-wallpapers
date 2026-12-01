#ifndef GARGANTUA_SCENE_RENDER_UBO_H
#define GARGANTUA_SCENE_RENDER_UBO_H

#include <array>
#include <cstddef>
#include <type_traits>

namespace gargantua::graphics {

// std140 ABI for set=0, binding=0 in the initial analytic Scene Render path.
// Every member is a vec4-equivalent; no implicit vec3/bool padding is used.
// Keep this layout synchronized with scene_render_ubo.glsl.
struct alignas(16) SceneRenderUniforms {
    // xyz = camera position; w = effective Schwarzschild mass.
    std::array<float, 4> camera_position_mass{};

    // x = bCritical, y = bSplit, z = bMax, w = epsilon.
    std::array<float, 4> lens_domain{};

    // x = lowFraction, y = diskInnerRadius, z = diskOuterRadius,
    // w = observerRadius.
    std::array<float, 4> lut_domain{};

    // x/y = Scene Render extent, z = phase, w = lens strength.
    std::array<float, 4> viewport_phase{};

    // x/y = screen offset, z = camera roll, w = ray focal scale.
    std::array<float, 4> screen_transform{};
};

static_assert(std::is_standard_layout_v<SceneRenderUniforms>);
static_assert(alignof(SceneRenderUniforms) == 16);
static_assert(sizeof(SceneRenderUniforms) == 80);
static_assert(offsetof(SceneRenderUniforms, camera_position_mass) == 0);
static_assert(offsetof(SceneRenderUniforms, lens_domain) == 16);
static_assert(offsetof(SceneRenderUniforms, lut_domain) == 32);
static_assert(offsetof(SceneRenderUniforms, viewport_phase) == 48);
static_assert(offsetof(SceneRenderUniforms, screen_transform) == 64);

}  // namespace gargantua::graphics

#endif  // GARGANTUA_SCENE_RENDER_UBO_H
