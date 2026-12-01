#include "app/graphics/vulkan/vulkan_scene_render_targets.h"

#include <array>
#include <cstdint>
#include <iostream>

namespace {

struct ExtentCase {
    VkExtent2D output;
    std::uint32_t scale;
    VkExtent2D expected;
    const char* label;
};

}  // namespace

int main() {
    constexpr std::array<ExtentCase, 11> cases{{
        {{1920U, 1080U}, 55U, {1056U, 594U}, "1920x1080 at 55%"},
        {{1920U, 1080U}, 65U, {1248U, 702U}, "1920x1080 at 65%"},
        {{1920U, 1080U}, 70U, {1344U, 756U}, "1920x1080 at 70%"},
        {{1920U, 1080U}, 75U, {1440U, 810U}, "1920x1080 at 75%"},
        {{1920U, 1080U}, 80U, {1536U, 864U}, "1920x1080 at 80%"},
        {{1920U, 1080U}, 100U, {1920U, 1080U}, "1920x1080 at 100%"},
        {{1919U, 1079U}, 55U, {1056U, 594U}, "odd desktop extent"},
        {{1280U, 720U}, 55U, {704U, 396U}, "1280x720"},
        {{3U, 3U}, 55U, {2U, 2U}, "small odd extent"},
        {{2U, 2U}, 55U, {2U, 2U}, "minimum even extent"},
        {{1U, 1U}, 55U, {1U, 1U}, "single-pixel extent"}
    }};

    for (const ExtentCase& test : cases) {
        const VkExtent2D actual =
            gargantua::graphics::VulkanSceneRenderTargets::sceneExtentForOutput(
                test.output, test.scale);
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

    const VkExtent2D invalid =
        gargantua::graphics::VulkanSceneRenderTargets::sceneExtentForOutput(
            VkExtent2D{1920U, 1080U}, 0U);
    if (invalid.width != 0U || invalid.height != 0U) {
        std::cerr << "[FAIL] zero-percent scale must return an empty extent\n";
        return 1;
    }

    std::cout << "Scene Render multi-scale even-extent tests: "
              << cases.size() << " passed.\n";
    return 0;
}
