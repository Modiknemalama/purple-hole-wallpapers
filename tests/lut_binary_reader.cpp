#include "app/graphics/vulkan/lut_binary.h"

#include <bit>

#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace {

using gargantua::graphics::DeflectionLutData;
using gargantua::graphics::DiskMaterialLutData;
using gargantua::graphics::decodeDeflectionLut;
using gargantua::graphics::decodeDiskMaterialLut;
using gargantua::graphics::loadDeflectionLut;

class TestSuite {
   public:
    void check(bool condition, const std::string& label) {
        if (condition) {
            ++passed_;
            std::cout << "[OK] " << label << '\n';
        } else {
            ++failed_;
            std::cerr << "[FAIL] " << label << '\n';
        }
    }

    int result() const {
        std::cout << "Native LUT reader tests: " << passed_ << " passed, "
                  << failed_ << " failed.\n";
        return failed_ == 0 ? 0 : 1;
    }

   private:
    unsigned int passed_ = 0;
    unsigned int failed_ = 0;
};

void putU32(std::vector<std::byte>& bytes, std::size_t offset,
            std::uint32_t value) {
    for (unsigned int index = 0; index < 4; ++index) {
        bytes[offset + index] =
            static_cast<std::byte>((value >> (index * 8U)) & 0xffU);
    }
}

void putU64(std::vector<std::byte>& bytes, std::size_t offset,
            std::uint64_t value) {
    for (unsigned int index = 0; index < 8; ++index) {
        bytes[offset + index] =
            static_cast<std::byte>((value >> (index * 8U)) & 0xffU);
    }
}

void putF32(std::vector<std::byte>& bytes, std::size_t offset, float value) {
    putU32(bytes, offset, std::bit_cast<std::uint32_t>(value));
}

void putF64(std::vector<std::byte>& bytes, std::size_t offset, double value) {
    putU64(bytes, offset, std::bit_cast<std::uint64_t>(value));
}

void putMagic(std::vector<std::byte>& bytes, const char* magic) {
    for (std::size_t index = 0; index < 8; ++index) {
        bytes[index] = static_cast<std::byte>(
            static_cast<unsigned char>(magic[index]));
    }
}

std::vector<std::byte> makeDeflectionFile() {
    constexpr std::uint32_t count = 16;
    std::vector<std::byte> bytes(72 + count * sizeof(float));
    const double mass = 0.45;
    const double radius = 24.0;
    const double critical = 3.0 * std::sqrt(3.0) * mass;
    const double tangent = radius / std::sqrt(1.0 - 2.0 * mass / radius);

    putMagic(bytes, "GARG1DLT");
    putU32(bytes, 8, 1);
    putU32(bytes, 12, count);
    putF64(bytes, 16, mass);
    putF64(bytes, 24, radius);
    putF64(bytes, 32, critical);
    putF64(bytes, 40, tangent * (1.0 - 1.0e-4));
    putF64(bytes, 48, 1.0e-4);
    putF64(bytes, 56, 6.75);
    putF64(bytes, 64, 0.55);
    for (std::uint32_t index = 0; index < count; ++index) {
        putF32(bytes, 72 + index * sizeof(float),
               0.05F + static_cast<float>(index) * 0.1F);
    }
    return bytes;
}

std::vector<std::byte> makeDiskMaterialFile() {
    constexpr std::uint32_t count = 16;
    std::vector<std::byte> bytes(88 + count * 4 * sizeof(float));
    putMagic(bytes, "GARG1DMT");
    putU32(bytes, 8, 1);
    putU32(bytes, 12, count);
    putU32(bytes, 16, 8);
    putU32(bytes, 20, 4);
    putF64(bytes, 24, 7.3);
    putF64(bytes, 32, 0.08);
    putF64(bytes, 40, 2.9);
    putF64(bytes, 48, 10.8);
    putF64(bytes, 56, 0.10);
    putF64(bytes, 64, 0.035);
    putF64(bytes, 72, 2.2);
    putF64(bytes, 80, 0.95);
    for (std::uint32_t index = 0; index < count; ++index) {
        const std::size_t offset = 88 + index * 4 * sizeof(float);
        putF32(bytes, offset, 0.2F + static_cast<float>(index) * 0.01F);
        putF32(bytes, offset + 4, 0.5F);
        putF32(bytes, offset + 8, 0.8F);
        putF32(bytes, offset + 12, 1.1F);
    }
    return bytes;
}

void expectDeflectionFailure(TestSuite& tests, const std::string& label,
                             const std::vector<std::byte>& bytes) {
    DeflectionLutData output;
    std::string error;
    tests.check(!decodeDeflectionLut(bytes, output, error) && !error.empty(), label);
}

void expectMaterialFailure(TestSuite& tests, const std::string& label,
                           const std::vector<std::byte>& bytes) {
    DiskMaterialLutData output;
    std::string error;
    tests.check(!decodeDiskMaterialLut(bytes, output, error) && !error.empty(), label);
}

}  // namespace

int main() {
    TestSuite tests;
    const auto deflection = makeDeflectionFile();
    const auto material = makeDiskMaterialFile();

    DeflectionLutData decoded_deflection;
    std::string error;
    tests.check(decodeDeflectionLut(deflection, decoded_deflection, error),
                "decode valid GARG1DLT");
    tests.check(decoded_deflection.version == 1 &&
                    decoded_deflection.count == 16 &&
                    decoded_deflection.samples.size() == 16 &&
                    std::abs(decoded_deflection.mass - 0.45) < 1.0e-12,
                "GARG1DLT metadata and payload");

    DiskMaterialLutData decoded_material;
    tests.check(decodeDiskMaterialLut(material, decoded_material, error),
                "decode valid GARG1DMT");
    tests.check(decoded_material.count == 16 &&
                    decoded_material.entries.size() == 16 &&
                    decoded_material.entries.front()[0] > 0.0F &&
                    decoded_material.entries.front()[3] == 1.1F,
                "GARG1DMT metadata and RGBA payload");

    expectDeflectionFailure(tests, "reject truncated GARG1DLT header",
                            std::vector<std::byte>(deflection.begin(), deflection.begin() + 40));
    auto bad = deflection;
    bad.pop_back();
    expectDeflectionFailure(tests, "reject truncated GARG1DLT payload", bad);
    bad = deflection;
    bad.push_back(std::byte{0});
    expectDeflectionFailure(tests, "reject trailing GARG1DLT bytes", bad);
    bad = deflection;
    putMagic(bad, "BADMAGIC");
    expectDeflectionFailure(tests, "reject GARG1DLT magic mismatch", bad);
    bad = deflection;
    putU32(bad, 8, 2);
    expectDeflectionFailure(tests, "reject unsupported GARG1DLT version", bad);
    bad = deflection;
    putU32(bad, 12, 15);
    expectDeflectionFailure(tests, "reject undersized GARG1DLT sample count", bad);
    bad = deflection;
    putF64(bad, 16, -0.45);
    expectDeflectionFailure(tests, "reject negative GARG1DLT mass", bad);
    bad = deflection;
    putF64(bad, 32, 0.1);
    expectDeflectionFailure(tests, "reject inconsistent GARG1DLT critical impact", bad);
    bad = deflection;
    putF64(bad, 40, 100.0);
    expectDeflectionFailure(tests, "reject GARG1DLT impact above tangent limit", bad);
    bad = deflection;
    putF64(bad, 64, std::numeric_limits<double>::quiet_NaN());
    expectDeflectionFailure(tests, "reject non-finite GARG1DLT metadata", bad);
    bad = deflection;
    putF32(bad, 72, std::numeric_limits<float>::infinity());
    expectDeflectionFailure(tests, "reject infinite GARG1DLT sample", bad);
    bad = deflection;
    putF32(bad, 72, -0.1F);
    expectDeflectionFailure(tests, "reject negative GARG1DLT sample", bad);

    expectMaterialFailure(tests, "reject truncated GARG1DMT header",
                          std::vector<std::byte>(material.begin(), material.begin() + 48));
    bad = material;
    bad.pop_back();
    expectMaterialFailure(tests, "reject truncated GARG1DMT payload", bad);
    bad = material;
    bad.push_back(std::byte{0});
    expectMaterialFailure(tests, "reject trailing GARG1DMT bytes", bad);
    bad = material;
    putMagic(bad, "BADMAGIC");
    expectMaterialFailure(tests, "reject GARG1DMT magic mismatch", bad);
    bad = material;
    putU32(bad, 8, 2);
    expectMaterialFailure(tests, "reject unsupported GARG1DMT version", bad);
    bad = material;
    putU32(bad, 12, 15);
    expectMaterialFailure(tests, "reject undersized GARG1DMT entry count", bad);
    bad = material;
    putU32(bad, 16, 7);
    expectMaterialFailure(tests, "reject insufficient GARG1DMT angle samples", bad);
    bad = material;
    putU32(bad, 20, 3);
    expectMaterialFailure(tests, "reject insufficient GARG1DMT phase samples", bad);
    bad = material;
    putF64(bad, 24, std::numeric_limits<double>::quiet_NaN());
    expectMaterialFailure(tests, "reject non-finite GARG1DMT metadata", bad);
    bad = material;
    putF64(bad, 40, 0.0);
    expectMaterialFailure(tests, "reject invalid GARG1DMT inner radius", bad);
    bad = material;
    putF64(bad, 56, -0.1);
    expectMaterialFailure(tests, "reject invalid GARG1DMT scale height", bad);
    bad = material;
    putF64(bad, 72, 0.0);
    expectMaterialFailure(tests, "reject invalid GARG1DMT alpha scale", bad);
    bad = material;
    putF64(bad, 80, 1.0);
    expectMaterialFailure(tests, "reject invalid GARG1DMT maximum alpha", bad);
    bad = material;
    putF32(bad, 88, std::numeric_limits<float>::quiet_NaN());
    expectMaterialFailure(tests, "reject NaN GARG1DMT extinction", bad);
    bad = material;
    putF32(bad, 92, -0.01F);
    expectMaterialFailure(tests, "reject negative GARG1DMT source channel", bad);

    const auto temporary_path =
        std::filesystem::temp_directory_path() /
        ("garg-lut-reader-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()) + ".g1d");
    {
        std::ofstream file(temporary_path, std::ios::binary);
        file.write(reinterpret_cast<const char*>(deflection.data()),
                   static_cast<std::streamsize>(deflection.size()));
    }
    DeflectionLutData loaded;
    error.clear();
    tests.check(loadDeflectionLut(temporary_path, loaded, error) &&
                    loaded.samples.size() == 16,
                "load validated GARG1DLT from disk");
    std::error_code remove_error;
    std::filesystem::remove(temporary_path, remove_error);

    return tests.result();
}
