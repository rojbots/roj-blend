#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace blendcraft {

struct DecompressResult {
    bool ok = false;
    std::string compressionType; // "raw", "gzip", "zstd"
    std::string error;
    std::vector<uint8_t> data;
};

class BlendDecompressor {
public:
    static constexpr size_t kMaxDecompressedBytes = 512ULL * 1024ULL * 1024ULL; // 512 MB safety cap

    static DecompressResult decompressBuffer(const uint8_t* input, size_t inputSize);
    static DecompressResult decompressFile(const std::string& filePath);
};

} // namespace blendcraft
