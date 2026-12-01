#include "app/graphics/vulkan/vulkan_scene_render_targets.h"

#include <array>
#include <cstdint>
#include <iostream>

namespace {

struct ExtentCase {
    VkExtent2D output;
    VkExtent2D expected;
    const char* label;
};

}  // namespace

int main() {
    constexpr std::array<ExtentCase, 6> cases{{
        {{1920U, 1080U}, {1056U, 594U}, "1920x1080"},
        {{1919U, 1079U}, {1056U, 594U}, "odd desktop extent"},
        {{1280U, 720U}, {704U, 396U}, "1280x720"},
        {{3U, 3U}, {2U, 2U}, "small odd extent"},
        {{2U, 2U}, {2U, 2U}, "minimum even extent"},
        {{1U, 1U}, {1U, 1U}, "single-pixel extent"}
    }};

    for (const ExtentCase& test : cases) {
        const VkExtent2D actual =
            gargantua::graphics::VulkanSceneRenderTargets::sceneExtentForOutput(
                test.output);
        if (actual.width != test.expected.width ||
            actual.height != test.expected.height) {
            std::cerr << "[FAIL] " << test.label << ": expected "
                      << test.expected.width << 'x' << test.expected.height
                      << ", got " << actual.width << 'x' << actual.height << '\n';
            return 1;
        }
        if ((test.output.width > 1U && (actual.width & 1U) != 0U) ||
            (test.output.height > 1U && (actual.height & 1U) != 0U)) {
            std::cerr << "[FAIL] " << test.label
                      << ": scaled extent is not even-sized\n";
            return 1;
        }
    }

    std::cout << "Scene Render 55% even-extent tests: "
              << cases.size() << " passed.\n";
    return 0;
}
