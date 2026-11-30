#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace blendcraft {

struct SdnaField {
    std::string rawName;       // e.g. "*mvert", "co[3]", "obmat[4][4]"
    std::string cleanName;     // e.g. "mvert", "co", "obmat"
    std::string typeName;      // e.g. "float", "MVert", "ID"
    uint16_t typeIndex = 0;
    bool isPointer = false;
    bool isFuncPointer = false;
    int pointerDepth = 0;
    int arrayTotalElements = 1;
    size_t offset = 0;
    size_t byteSize = 0;
};

struct SdnaStruct {
    std::string name;
    uint16_t typeIndex = 0;
    size_t byteSize = 0;
    std::vector<SdnaField> fields;
    std::unordered_map<std::string, size_t> fieldIndexByName;

    const SdnaField* findField(const std::string& fieldName) const {
        auto it = fieldIndexByName.find(fieldName);
        if (it == fieldIndexByName.end()) return nullptr;
        return &fields[it->second];
    }
};

class SdnaSchema {
public:
    bool parse(const uint8_t* data, size_t size, int pointerSize, bool bigEndian);

    const SdnaStruct* getStructByIndex(uint32_t sdnaIndex) const;
    const SdnaStruct* getStructByName(const std::string& name) const;
    size_t getTypeSize(uint16_t typeIndex) const;

    size_t structCount() const { return structs_.size(); }
    size_t typeCount() const { return types_.size(); }

private:
    std::vector<std::string> names_;
    std::vector<std::string> types_;
    std::vector<uint16_t> typeLengths_;
    std::vector<SdnaStruct> structs_;
    std::unordered_map<std::string, uint32_t> structIndexByName_;
};

} // namespace blendcraft
