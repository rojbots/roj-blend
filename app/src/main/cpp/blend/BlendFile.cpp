#include "BlendFile.h"

#include <cstring>

namespace blendcraft {

int16_t BlendFile::rawI16(const uint8_t* p) const {
    uint16_t v = bigEndian_ ? (uint16_t(p[0]) << 8 | p[1]) : (uint16_t(p[0]) | uint16_t(p[1]) << 8);
    return static_cast<int16_t>(v);
}

int32_t BlendFile::rawI32(const uint8_t* p) const {
    return static_cast<int32_t>(rawU32(p));
}

uint32_t BlendFile::rawU32(const uint8_t* p) const {
    if (bigEndian_) {
        return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
    }
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

uint64_t BlendFile::rawU64(const uint8_t* p) const {
    uint64_t v = 0;
    if (bigEndian_) {
        for (int i = 0; i < 8; ++i) v = (v << 8) | p[i];
    } else {
        for (int i = 7; i >= 0; --i) v = (v << 8) | p[i];
    }
    return v;
}

float BlendFile::rawF32(const uint8_t* p) const {
    uint32_t u = rawU32(p);
    float f = 0.0f;
    std::memcpy(&f, &u, sizeof(float));
    return f;
}

uint64_t BlendFile::rawPtr(const uint8_t* p) const {
    return (pointerSize_ == 8) ? rawU64(p) : static_cast<uint64_t>(rawU32(p));
}

bool BlendFile::loadFromBuffer(std::vector<uint8_t>&& rawData, const std::string& compressionType) {
    buffer_ = std::move(rawData);
    compressionType_ = compressionType;
    blocks_.clear();
    addrToBlockIndex_.clear();
    error_.clear();

    if (buffer_.size() < 12 || std::memcmp(buffer_.data(), "BLENDER", 7) != 0) {
        error_ = "Invalid BLENDER header";
        return false;
    }

    size_t pos = 0;
    // Detect Blender 5.0+ extended header ("BLENDER17-01v0500") vs classic 12-byte header ("BLENDER-v304")
    if (buffer_[7] == '_' || buffer_[7] == '-') {
        pointerSize_ = (buffer_[7] == '-') ? 8 : 4;
        bigEndian_ = (buffer_[8] == 'V');
        version_ = std::string(reinterpret_cast<const char*>(buffer_.data() + 9), 3);
        largeBHead_ = false;
        pos = 12;
    } else if (buffer_.size() >= 17 && buffer_[7] >= '0' && buffer_[7] <= '9') {
        // Extended header: BLENDER + 2-digit header size + '-' + 2-digit format ver + 'v' + 4-digit version
        int hdrSize = (buffer_[7] - '0') * 10 + (buffer_[8] - '0');
        pointerSize_ = (buffer_[9] == '-') ? 8 : 4;
        bigEndian_ = (buffer_[12] == 'V');
        version_ = std::string(reinterpret_cast<const char*>(buffer_.data() + 13), 4);
        largeBHead_ = (hdrSize >= 17);
        pos = static_cast<size_t>(hdrSize);
    } else {
        error_ = "Unsupported .blend header encoding";
        return false;
    }

    const BlendBlock* dnaBlock = nullptr;
    size_t dnaBlockIdx = SIZE_MAX;

    while (pos < buffer_.size()) {
        BlendBlock b;
        if (largeBHead_) {
            // Blender 5.0 LargeBHead8: code(4), sdna_nr(4), old(8), len(8), nr(8) = 32 bytes
            if (pos + 32 > buffer_.size()) break;
            std::memcpy(b.code, buffer_.data() + pos, 4);
            b.sdnaIndex = rawU32(buffer_.data() + pos + 4);
            b.oldAddr = rawU64(buffer_.data() + pos + 8);
            b.size = rawU64(buffer_.data() + pos + 16);
            b.count = rawU64(buffer_.data() + pos + 24);
            pos += 32;
        } else {
            // Classic BHead: code(4), size(4), old(4/8), sdna_nr(4), nr(4)
            size_t headerLen = 16 + static_cast<size_t>(pointerSize_);
            if (pos + headerLen > buffer_.size()) break;
            std::memcpy(b.code, buffer_.data() + pos, 4);
            b.size = rawU32(buffer_.data() + pos + 4);
            b.oldAddr = rawPtr(buffer_.data() + pos + 8);
            b.sdnaIndex = rawU32(buffer_.data() + pos + 8 + pointerSize_);
            b.count = rawU32(buffer_.data() + pos + 12 + pointerSize_);
            pos += headerLen;
        }

        b.dataOffset = pos;
        if (pos + b.size > buffer_.size()) {
            break;
        }
        pos += static_cast<size_t>(b.size);

        if (std::memcmp(b.code, "ENDB", 4) == 0) {
            break;
        }

        size_t idx = blocks_.size();
        if (std::memcmp(b.code, "DNA1", 4) == 0) {
            dnaBlockIdx = idx;
        }
        if (b.oldAddr != 0) {
            addrToBlockIndex_[b.oldAddr] = idx;
        }
        blocks_.push_back(b);
    }

    if (dnaBlockIdx == SIZE_MAX) {
        error_ = "Missing DNA1 schema block in .blend file";
        return false;
    }

    dnaBlock = &blocks_[dnaBlockIdx];
    if (!sdna_.parse(blockData(*dnaBlock), static_cast<size_t>(dnaBlock->size), pointerSize_, bigEndian_)) {
        error_ = "Failed to parse DNA1 SDNA schema";
        return false;
    }
    return true;
}

const BlendBlock* BlendFile::findBlockByOldAddr(uint64_t oldAddr) const {
    if (oldAddr == 0) return nullptr;
    auto it = addrToBlockIndex_.find(oldAddr);
    if (it == addrToBlockIndex_.end()) return nullptr;
    return &blocks_[it->second];
}

bool BlendFile::readInt32(const uint8_t* base, size_t sz, const SdnaStruct* st,
                          const std::string& name, int32_t& out) const {
    if (!base || !st) return false;
    const SdnaField* f = st->findField(name);
    if (!f || f->offset + f->byteSize > sz) return false;
    if (f->byteSize == 4) { out = rawI32(base + f->offset); return true; }
    if (f->byteSize == 2) { out = rawI16(base + f->offset); return true; }
    if (f->byteSize == 1) { out = static_cast<int8_t>(base[f->offset]); return true; }
    return false;
}

bool BlendFile::readInt16(const uint8_t* base, size_t sz, const SdnaStruct* st,
                          const std::string& name, int16_t& out) const {
    int32_t tmp = 0;
    if (!readInt32(base, sz, st, name, tmp)) return false;
    out = static_cast<int16_t>(tmp);
    return true;
}

bool BlendFile::readFloat(const uint8_t* base, size_t sz, const SdnaStruct* st,
                          const std::string& name, float& out) const {
    if (!base || !st) return false;
    const SdnaField* f = st->findField(name);
    if (!f || f->offset + 4 > sz) return false;
    out = rawF32(base + f->offset);
    return true;
}

bool BlendFile::readFloats(const uint8_t* base, size_t sz, const SdnaStruct* st,
                           const std::string& name, float* out, int count) const {
    if (!base || !st || !out) return false;
    const SdnaField* f = st->findField(name);
    if (!f || f->offset + static_cast<size_t>(count) * 4 > sz) return false;
    for (int i = 0; i < count; ++i) {
        out[i] = rawF32(base + f->offset + static_cast<size_t>(i) * 4);
    }
    return true;
}

bool BlendFile::readPointer(const uint8_t* base, size_t sz, const SdnaStruct* st,
                            const std::string& name, uint64_t& out) const {
    if (!base || !st) return false;
    const SdnaField* f = st->findField(name);
    if (!f || !f->isPointer || f->offset + static_cast<size_t>(pointerSize_) > sz) return false;
    out = rawPtr(base + f->offset);
    return true;
}

bool BlendFile::readString(const uint8_t* base, size_t sz, const SdnaStruct* st,
                           const std::string& name, std::string& out) const {
    if (!base || !st) return false;
    const SdnaField* f = st->findField(name);
    if (!f || f->offset + f->byteSize > sz) return false;
    const char* s = reinterpret_cast<const char*>(base + f->offset);
    size_t len = strnlen(s, f->byteSize);
    out.assign(s, len);
    return true;
}

bool BlendFile::readSubStruct(const uint8_t* base, size_t sz, const SdnaStruct* st,
                              const std::string& name, const uint8_t*& outBase,
                              const SdnaStruct*& outStruct) const {
    if (!base || !st) return false;
    const SdnaField* f = st->findField(name);
    if (!f || f->isPointer || f->offset + f->byteSize > sz) return false;
    const SdnaStruct* sub = sdna_.getStructByName(f->typeName);
    if (!sub) return false;
    outBase = base + f->offset;
    outStruct = sub;
    return true;
}

} // namespace blendcraft
