#include "LodGenerator.h"

#include <cmath>
#include <unordered_map>

namespace blendcraft {

namespace {

std::vector<uint32_t> decimateByGridClustering(const MeshPart& part, int gridResolution) {
    const size_t triCount = part.indices.size() / 3;
    if (triCount < 150 || !part.localBounds.valid()) {
        return part.indices;
    }

    Vec3 size = part.localBounds.maxPt - part.localBounds.minPt;
    float maxDim = std::max({size.x, size.y, size.z, 1e-4f});
    float invCell = static_cast<float>(gridResolution) / maxDim;

    std::unordered_map<uint64_t, uint32_t> cellToRepresentative;
    cellToRepresentative.reserve(part.vertices.size() / 2);

    std::vector<uint32_t> remap(part.vertices.size());
    for (size_t i = 0; i < part.vertices.size(); ++i) {
        const Vec3& p = part.vertices[i].position;
        int gx = static_cast<int>(std::floor((p.x - part.localBounds.minPt.x) * invCell));
        int gy = static_cast<int>(std::floor((p.y - part.localBounds.minPt.y) * invCell));
        int gz = static_cast<int>(std::floor((p.z - part.localBounds.minPt.z) * invCell));
        uint64_t key = (static_cast<uint64_t>(gx & 0x1FFFFF) << 42) |
                       (static_cast<uint64_t>(gy & 0x1FFFFF) << 21) |
                       static_cast<uint64_t>(gz & 0x1FFFFF);
        auto it = cellToRepresentative.find(key);
        if (it == cellToRepresentative.end()) {
            cellToRepresentative[key] = static_cast<uint32_t>(i);
            remap[i] = static_cast<uint32_t>(i);
        } else {
            remap[i] = it->second;
        }
    }

    std::vector<uint32_t> out;
    out.reserve(part.indices.size() / 2);
    for (size_t i = 0; i + 2 < part.indices.size(); i += 3) {
        uint32_t a = remap[part.indices[i]];
        uint32_t b = remap[part.indices[i + 1]];
        uint32_t c = remap[part.indices[i + 2]];
        if (a != b && b != c && c != a) {
            out.push_back(a);
            out.push_back(b);
            out.push_back(c);
        }
    }

    // Fallback if clustering collapsed too aggressively
    if (out.size() < 36) return part.indices;
    return out;
}

} // namespace

void LodGenerator::generateLods(MeshPart& part) {
    if (part.indices.size() / 3 < 200) {
        part.lod1Indices = part.indices;
        part.lod2Indices = part.indices;
        return;
    }
    part.lod1Indices = decimateByGridClustering(part, 28);
    part.lod2Indices = decimateByGridClustering(part, 14);
}

} // namespace blendcraft
