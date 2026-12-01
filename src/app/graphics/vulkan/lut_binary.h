#ifndef GARGANTUA_VULKAN_LUT_BINARY_H
#define GARGANTUA_VULKAN_LUT_BINARY_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace gargantua::graphics {

struct DeflectionLutData {
    std::uint32_t version = 0;
    std::uint32_t count = 0;
    double mass = 0.0;
    double observer_radius = 0.0;
    double b_critical = 0.0;
    double b_max = 0.0;
    double epsilon = 0.0;
    double b_split = 0.0;
    double low_fraction = 0.0;
    std::vector<float> samples;
};

struct DiskMaterialLutData {
    std::uint32_t version = 0;
    std::uint32_t count = 0;
    std::uint32_t angle_samples = 0;
    std::uint32_t phase_samples = 0;
    double seed = 0.0;
    double color_mix = 0.0;
    double inner_radius = 0.0;
    double outer_radius = 0.0;
    double height_base = 0.0;
    double height_slope = 0.0;
    double alpha_scale = 0.0;
    double max_alpha = 0.0;
    // RGBA = effective Gaussian extinction K(r), then mean source S0.rgb(r).
    std::vector<std::array<float, 4>> entries;
};

// Decode little-endian v1 files completely before exposing their payload.
// The output object is unchanged on failure. These functions do not allocate
// or create Vulkan resources; callers upload only validated samples.
bool decodeDeflectionLut(std::span<const std::byte> bytes,
                         DeflectionLutData& output,
                         std::string& error);
bool decodeDiskMaterialLut(std::span<const std::byte> bytes,
                           DiskMaterialLutData& output,
                           std::string& error);

bool loadDeflectionLut(const std::filesystem::path& path,
                       DeflectionLutData& output,
                       std::string& error);
bool loadDiskMaterialLut(const std::filesystem::path& path,
                         DiskMaterialLutData& output,
                         std::string& error);

}  // namespace gargantua::graphics

#endif  // GARGANTUA_VULKAN_LUT_BINARY_H
