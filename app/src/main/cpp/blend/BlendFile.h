#pragma once

#include "SdnaSchema.h"
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace blendcraft {

struct BlendBlock {
    char code[5] = {0, 0, 0, 0, 0};
    uint64_t size = 0;
    uint64_t oldAddr = 0;
    uint32_t sdnaIndex = 0;
    uint64_t count = 0;
    size_t dataOffset = 0;
};

class BlendFile {
public:
    bool loadFromBuffer(std::vector<uint8_t>&& rawData, const std::string& compressionType);

    const std::string& version() const { return version_; }
    const std::string& compressionType() const { return compressionType_; }
    const std::string& lastError() const { return error_; }
    int pointerSize() const { return pointerSize_; }
    bool bigEndian() const { return bigEndian_; }

    const SdnaSchema& sdna() const { return sdna_; }
    const std::vector<BlendBlock>& blocks() const { return blocks_; }
    const uint8_t* blockData(const BlendBlock& b) const { return buffer_.data() + b.dataOffset; }
    const BlendBlock* findBlockByOldAddr(uint64_t oldAddr) const;

    // Typed field readers using SDNA schema (version-agnostic!)
    bool readInt32(const uint8_t* structBase, size_t structSize, const SdnaStruct* st,
                   const std::string& fieldName, int32_t& out) const;
    bool readInt16(const uint8_t* structBase, size_t structSize, const SdnaStruct* st,
                   const std::string& fieldName, int16_t& out) const;
    bool readFloat(const uint8_t* structBase, size_t structSize, const SdnaStruct* st,
                   const std::string& fieldName, float& out) const;
    bool readFloats(const uint8_t* structBase, size_t structSize, const SdnaStruct* st,
                    const std::string& fieldName, float* out, int count) const;
    bool readPointer(const uint8_t* structBase, size_t structSize, const SdnaStruct* st,
                     const std::string& fieldName, uint64_t& out) const;
    bool readString(const uint8_t* structBase, size_t structSize, const SdnaStruct* st,
                    const std::string& fieldName, std::string& out) const;
    bool readSubStruct(const uint8_t* structBase, size_t structSize, const SdnaStruct* st,
                       const std::string& fieldName, const uint8_t*& outBase,
                       const SdnaStruct*& outStruct) const;

    // Primitive readers with endian handling
    int16_t rawI16(const uint8_t* p) const;
    int32_t rawI32(const uint8_t* p) const;
    uint32_t rawU32(const uint8_t* p) const;
    uint64_t rawU64(const uint8_t* p) const;
    float rawF32(const uint8_t* p) const;
    uint64_t rawPtr(const uint8_t* p) const;

private:
    std::vector<uint8_t> buffer_;
    std::string version_;
    std::string compressionType_;
    std::string error_;
    int pointerSize_ = 8;
    bool bigEndian_ = false;
    bool largeBHead_ = false; // Blender 5.0+ large header format

    SdnaSchema sdna_;
    std::vector<BlendBlock> blocks_;
    std::unordered_map<uint64_t, size_t> addrToBlockIndex_;
};

} // namespace blendcraft
