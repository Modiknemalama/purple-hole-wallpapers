#include "app/graphics/vulkan/lut_binary.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <utility>

namespace gargantua::graphics {
namespace {

constexpr std::size_t kDeflectionHeaderSize = 72;
constexpr std::size_t kDiskMaterialHeaderSize = 88;
constexpr std::uint32_t kFormatVersion = 1;

bool fail(std::string& error, const std::string& message) {
    error = message;
    return false;
}

std::uint32_t readU32(std::span<const std::byte> bytes, std::size_t offset) {
    std::uint32_t value = 0;
    for (unsigned int index = 0; index < 4; ++index) {
        value |= static_cast<std::uint32_t>(
                     std::to_integer<unsigned char>(bytes[offset + index]))
                 << (index * 8U);
    }
    return value;
}

std::uint64_t readU64(std::span<const std::byte> bytes, std::size_t offset) {
    std::uint64_t value = 0;
    for (unsigned int index = 0; index < 8; ++index) {
        value |= static_cast<std::uint64_t>(
                     std::to_integer<unsigned char>(bytes[offset + index]))
                 << (index * 8U);
    }
    return value;
}

float readF32(std::span<const std::byte> bytes, std::size_t offset) {
    return std::bit_cast<float>(readU32(bytes, offset));
}

double readF64(std::span<const std::byte> bytes, std::size_t offset) {
    return std::bit_cast<double>(readU64(bytes, offset));
}

bool hasMagic(std::span<const std::byte> bytes, const char* magic) {
    return std::memcmp(bytes.data(), magic, 8) == 0;
}

bool exactPayloadSize(std::span<const std::byte> bytes,
                      std::size_t header_size,
                      std::uint32_t count,
                      std::size_t channels,
                      const char* label,
                      std::string& error) {
    const std::size_t max_size = std::numeric_limits<std::size_t>::max();
    if (static_cast<std::size_t>(count) >
        (max_size - header_size) / (channels * sizeof(float))) {
        return fail(error, std::string(label) + ": payload size overflows size_t");
    }

    const std::size_t expected =
        header_size + static_cast<std::size_t>(count) * channels * sizeof(float);
    if (bytes.size() != expected) {
        return fail(error, std::string(label) + ": expected exactly " +
                               std::to_string(expected) + " bytes, got " +
                               std::to_string(bytes.size()));
    }
    return true;
}

bool readFile(const std::filesystem::path& path,
              std::vector<std::byte>& bytes,
              std::string& error) {
    std::error_code file_error;
    const std::uintmax_t file_size = std::filesystem::file_size(path, file_error);
    if (file_error) {
        return fail(error, "Unable to determine LUT file size for '" +
                               path.string() + "': " + file_error.message());
    }
    if (file_size > std::numeric_limits<std::size_t>::max() ||
        file_size > static_cast<std::uintmax_t>(
                        std::numeric_limits<std::streamsize>::max())) {
        return fail(error, "LUT file is too large to read: '" + path.string() + "'");
    }

    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return fail(error, "Unable to open LUT file '" + path.string() + "'");
    }

    std::vector<std::byte> candidate(static_cast<std::size_t>(file_size));
    if (!candidate.empty()) {
        input.read(reinterpret_cast<char*>(candidate.data()),
                   static_cast<std::streamsize>(candidate.size()));
        if (input.gcount() != static_cast<std::streamsize>(candidate.size())) {
            return fail(error, "LUT file changed or was truncated while reading: '" +
                                   path.string() + "'");
        }
    }

    if (input.peek() != std::char_traits<char>::eof()) {
        return fail(error, "LUT file changed while reading (unexpected extra bytes): '" +
                               path.string() + "'");
    }

    bytes = std::move(candidate);
    return true;
}

bool closeEnough(double actual, double expected) {
    const double tolerance = std::max(1.0e-12, std::abs(expected) * 1.0e-9);
    return std::abs(actual - expected) <= tolerance;
}

}  // namespace

bool decodeDeflectionLut(std::span<const std::byte> bytes,
                         DeflectionLutData& output,
                         std::string& error) {
    if (bytes.size() < kDeflectionHeaderSize) {
        return fail(error, "GARG1DLT: truncated header");
    }
    if (!hasMagic(bytes, "GARG1DLT")) {
        return fail(error, "GARG1DLT: invalid magic");
    }

    DeflectionLutData candidate;
    candidate.version = readU32(bytes, 8);
    candidate.count = readU32(bytes, 12);
    candidate.mass = readF64(bytes, 16);
    candidate.observer_radius = readF64(bytes, 24);
    candidate.b_critical = readF64(bytes, 32);
    candidate.b_max = readF64(bytes, 40);
    candidate.epsilon = readF64(bytes, 48);
    candidate.b_split = readF64(bytes, 56);
    candidate.low_fraction = readF64(bytes, 64);

    if (candidate.version != kFormatVersion) {
        return fail(error, "GARG1DLT: unsupported version " +
                               std::to_string(candidate.version));
    }
    if (candidate.count < 16) {
        return fail(error, "GARG1DLT: count must be at least 16");
    }

    const std::array<double, 7> metadata = {
        candidate.mass, candidate.observer_radius, candidate.b_critical,
        candidate.b_max, candidate.epsilon, candidate.b_split,
        candidate.low_fraction
    };
    if (!std::all_of(metadata.begin(), metadata.end(),
                     [](double value) { return std::isfinite(value); })) {
        return fail(error, "GARG1DLT: non-finite header value");
    }
    if (candidate.mass <= 0.0 ||
        candidate.observer_radius <= 2.0 * candidate.mass) {
        return fail(error, "GARG1DLT: invalid mass/observer radius");
    }
    if (!(candidate.epsilon > 0.0 && candidate.epsilon < 1.0)) {
        return fail(error, "GARG1DLT: epsilon must be in (0, 1)");
    }

    const double expected_critical =
        3.0 * std::sqrt(3.0) * candidate.mass;
    if (!closeEnough(candidate.b_critical, expected_critical)) {
        return fail(error, "GARG1DLT: b_critical does not match mass");
    }

    const double lapse_squared =
        1.0 - 2.0 * candidate.mass / candidate.observer_radius;
    const double tangent_limit =
        candidate.observer_radius / std::sqrt(lapse_squared);
    const double b_min = candidate.b_critical * (1.0 + candidate.epsilon);
    if (!std::isfinite(tangent_limit) ||
        !(b_min < candidate.b_split &&
          candidate.b_split < candidate.b_max &&
          candidate.b_max < tangent_limit)) {
        return fail(error, "GARG1DLT: invalid impact-parameter domain");
    }
    if (!(candidate.low_fraction > 0.0 && candidate.low_fraction < 1.0)) {
        return fail(error, "GARG1DLT: low_fraction must be in (0, 1)");
    }

    if (!exactPayloadSize(bytes, kDeflectionHeaderSize, candidate.count, 1,
                          "GARG1DLT", error)) {
        return false;
    }

    candidate.samples.reserve(candidate.count);
    for (std::uint32_t index = 0; index < candidate.count; ++index) {
        const std::size_t offset =
            kDeflectionHeaderSize + static_cast<std::size_t>(index) * sizeof(float);
        const float sample = readF32(bytes, offset);
        if (!std::isfinite(sample) || sample < 0.0F) {
            return fail(error, "GARG1DLT: samples must be finite and nonnegative");
        }
        candidate.samples.push_back(sample);
    }

    output = std::move(candidate);
    error.clear();
    return true;
}

bool decodeDiskMaterialLut(std::span<const std::byte> bytes,
                           DiskMaterialLutData& output,
                           std::string& error) {
    if (bytes.size() < kDiskMaterialHeaderSize) {
        return fail(error, "GARG1DMT: truncated header");
    }
    if (!hasMagic(bytes, "GARG1DMT")) {
        return fail(error, "GARG1DMT: invalid magic");
    }

    DiskMaterialLutData candidate;
    candidate.version = readU32(bytes, 8);
    candidate.count = readU32(bytes, 12);
    candidate.angle_samples = readU32(bytes, 16);
    candidate.phase_samples = readU32(bytes, 20);
    candidate.seed = readF64(bytes, 24);
    candidate.color_mix = readF64(bytes, 32);
    candidate.inner_radius = readF64(bytes, 40);
    candidate.outer_radius = readF64(bytes, 48);
    candidate.height_base = readF64(bytes, 56);
    candidate.height_slope = readF64(bytes, 64);
    candidate.alpha_scale = readF64(bytes, 72);
    candidate.max_alpha = readF64(bytes, 80);

    if (candidate.version != kFormatVersion) {
        return fail(error, "GARG1DMT: unsupported version " +
                               std::to_string(candidate.version));
    }
    if (candidate.count < 16) {
        return fail(error, "GARG1DMT: count must be at least 16");
    }
    if (candidate.angle_samples < 8 || candidate.phase_samples < 4) {
        return fail(error, "GARG1DMT: insufficient averaging samples");
    }

    const std::array<double, 8> metadata = {
        candidate.seed, candidate.color_mix, candidate.inner_radius,
        candidate.outer_radius, candidate.height_base, candidate.height_slope,
        candidate.alpha_scale, candidate.max_alpha
    };
    if (!std::all_of(metadata.begin(), metadata.end(),
                     [](double value) { return std::isfinite(value); })) {
        return fail(error, "GARG1DMT: non-finite header value");
    }
    if (!(candidate.inner_radius > 0.0 &&
          candidate.inner_radius < candidate.outer_radius)) {
        return fail(error, "GARG1DMT: require 0 < rin < rout");
    }
    if (candidate.height_base <= 0.0 || candidate.height_slope < 0.0) {
        return fail(error, "GARG1DMT: invalid scale-height parameters");
    }
    if (candidate.alpha_scale <= 0.0 ||
        !(candidate.max_alpha > 0.0 && candidate.max_alpha < 1.0)) {
        return fail(error, "GARG1DMT: invalid alpha parameters");
    }

    if (!exactPayloadSize(bytes, kDiskMaterialHeaderSize, candidate.count, 4,
                          "GARG1DMT", error)) {
        return false;
    }

    candidate.entries.reserve(candidate.count);
    for (std::uint32_t index = 0; index < candidate.count; ++index) {
        std::array<float, 4> entry{};
        for (std::size_t channel = 0; channel < entry.size(); ++channel) {
            const std::size_t sample_index =
                static_cast<std::size_t>(index) * entry.size() + channel;
            const std::size_t offset =
                kDiskMaterialHeaderSize + sample_index * sizeof(float);
            const float value = readF32(bytes, offset);
            if (!std::isfinite(value) || value < 0.0F) {
                return fail(error, "GARG1DMT: payload channels must be finite and nonnegative");
            }
            entry[channel] = value;
        }
        candidate.entries.push_back(entry);
    }

    output = std::move(candidate);
    error.clear();
    return true;
}

bool loadDeflectionLut(const std::filesystem::path& path,
                       DeflectionLutData& output,
                       std::string& error) {
    std::vector<std::byte> bytes;
    if (!readFile(path, bytes, error)) {
        return false;
    }
    return decodeDeflectionLut(bytes, output, error);
}

bool loadDiskMaterialLut(const std::filesystem::path& path,
                         DiskMaterialLutData& output,
                         std::string& error) {
    std::vector<std::byte> bytes;
    if (!readFile(path, bytes, error)) {
        return false;
    }
    return decodeDiskMaterialLut(bytes, output, error);
}

}  // namespace gargantua::graphics
