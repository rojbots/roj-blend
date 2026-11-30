#include "SdnaSchema.h"

#include <cstring>

namespace blendcraft {

static uint16_t readU16(const uint8_t* p, bool bigEndian) {
    if (bigEndian) return static_cast<uint16_t>((p[0] << 8) | p[1]);
    return static_cast<uint16_t>(p[0] | (p[1] << 8));
}

static uint32_t readU32(const uint8_t* p, bool bigEndian) {
    if (bigEndian) {
        return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
    }
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

static void align4(size_t& pos) {
    pos = (pos + 3u) & ~3u;
}

static void parseFieldDeclarator(const std::string& raw, SdnaField& f) {
    f.rawName = raw;
    f.isPointer = false;
    f.isFuncPointer = false;
    f.pointerDepth = 0;
    f.arrayTotalElements = 1;

    if (raw.find('(') != std::string::npos) {
        f.isFuncPointer = true;
        f.isPointer = true;
        f.pointerDepth = 1;
        f.cleanName = raw;
        return;
    }

    size_t i = 0;
    while (i < raw.size() && raw[i] == '*') {
        f.isPointer = true;
        f.pointerDepth++;
        i++;
    }

    size_t bracketPos = raw.find('[', i);
    if (bracketPos == std::string::npos) {
        f.cleanName = raw.substr(i);
    } else {
        f.cleanName = raw.substr(i, bracketPos - i);
        size_t pos = bracketPos;
        while (pos < raw.size() && raw[pos] == '[') {
            size_t endBracket = raw.find(']', pos + 1);
            if (endBracket == std::string::npos) break;
            std::string numStr = raw.substr(pos + 1, endBracket - pos - 1);
            int dim = 1;
            try { dim = std::stoi(numStr); } catch (...) { dim = 1; }
            if (dim > 0) f.arrayTotalElements *= dim;
            pos = endBracket + 1;
        }
    }
}

bool SdnaSchema::parse(const uint8_t* data, size_t size, int pointerSize, bool bigEndian) {
    names_.clear();
    types_.clear();
    typeLengths_.clear();
    structs_.clear();
    structIndexByName_.clear();

    if (!data || size < 16 || std::memcmp(data, "SDNA", 4) != 0) {
        return false;
    }

    size_t pos = 4;

    // 1. NAME section
    if (pos + 8 > size || std::memcmp(data + pos, "NAME", 4) != 0) return false;
    pos += 4;
    uint32_t numNames = readU32(data + pos, bigEndian);
    pos += 4;
    names_.reserve(numNames);
    for (uint32_t i = 0; i < numNames; ++i) {
        if (pos >= size) return false;
        const char* s = reinterpret_cast<const char*>(data + pos);
        size_t len = strnlen(s, size - pos);
        names_.emplace_back(s, len);
        pos += len + 1;
    }
    align4(pos);

    // 2. TYPE section
    if (pos + 8 > size || std::memcmp(data + pos, "TYPE", 4) != 0) return false;
    pos += 4;
    uint32_t numTypes = readU32(data + pos, bigEndian);
    pos += 4;
    types_.reserve(numTypes);
    for (uint32_t i = 0; i < numTypes; ++i) {
        if (pos >= size) return false;
        const char* s = reinterpret_cast<const char*>(data + pos);
        size_t len = strnlen(s, size - pos);
        types_.emplace_back(s, len);
        pos += len + 1;
    }
    align4(pos);

    // 3. TLEN section
    if (pos + 4 > size || std::memcmp(data + pos, "TLEN", 4) != 0) return false;
    pos += 4;
    if (pos + numTypes * 2 > size) return false;
    typeLengths_.resize(numTypes);
    for (uint32_t i = 0; i < numTypes; ++i) {
        typeLengths_[i] = readU16(data + pos, bigEndian);
        pos += 2;
    }
    align4(pos);

    // 4. STRC section
    if (pos + 8 > size || std::memcmp(data + pos, "STRC", 4) != 0) return false;
    pos += 4;
    uint32_t numStructs = readU32(data + pos, bigEndian);
    pos += 4;
    structs_.reserve(numStructs);

    for (uint32_t i = 0; i < numStructs; ++i) {
        if (pos + 4 > size) return false;
        uint16_t typeIdx = readU16(data + pos, bigEndian);
        uint16_t numFields = readU16(data + pos + 2, bigEndian);
        pos += 4;

        SdnaStruct st;
        st.typeIndex = typeIdx;
        st.name = (typeIdx < types_.size()) ? types_[typeIdx] : "";
        st.byteSize = (typeIdx < typeLengths_.size()) ? typeLengths_[typeIdx] : 0;
        st.fields.reserve(numFields);

        size_t offset = 0;
        for (uint16_t f = 0; f < numFields; ++f) {
            if (pos + 4 > size) return false;
            uint16_t fTypeIdx = readU16(data + pos, bigEndian);
            uint16_t fNameIdx = readU16(data + pos + 2, bigEndian);
            pos += 4;

            SdnaField field;
            field.typeIndex = fTypeIdx;
            field.typeName = (fTypeIdx < types_.size()) ? types_[fTypeIdx] : "";
            std::string rawName = (fNameIdx < names_.size()) ? names_[fNameIdx] : "";
            parseFieldDeclarator(rawName, field);

            size_t elemSize = field.isPointer ? static_cast<size_t>(pointerSize)
                                              : getTypeSize(fTypeIdx);
            field.offset = offset;
            field.byteSize = elemSize * static_cast<size_t>(field.arrayTotalElements);
            offset += field.byteSize;

            st.fieldIndexByName[field.cleanName] = st.fields.size();
            st.fields.push_back(std::move(field));
        }

        structIndexByName_[st.name] = static_cast<uint32_t>(structs_.size());
        structs_.push_back(std::move(st));
    }

    return !structs_.empty();
}

const SdnaStruct* SdnaSchema::getStructByIndex(uint32_t sdnaIndex) const {
    if (sdnaIndex >= structs_.size()) return nullptr;
    return &structs_[sdnaIndex];
}

const SdnaStruct* SdnaSchema::getStructByName(const std::string& name) const {
    auto it = structIndexByName_.find(name);
    if (it == structIndexByName_.end()) return nullptr;
    return &structs_[it->second];
}

size_t SdnaSchema::getTypeSize(uint16_t typeIndex) const {
    if (typeIndex >= typeLengths_.size()) return 0;
    return typeLengths_[typeIndex];
}

} // namespace blendcraft
