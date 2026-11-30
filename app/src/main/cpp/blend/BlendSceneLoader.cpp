#include "BlendSceneLoader.h"
#include "BlendDecompressor.h"
#include "BlendFile.h"
#include "../perf/LodGenerator.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#include "../third_party/stb/stb_image.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

namespace blendcraft {

namespace {

// Blender CustomDataType constants (DNA_customdata_types.h)
constexpr int CD_MVERT = 0;
constexpr int CD_MDEFORMVERT = 2;
constexpr int CD_PROP_INT32 = 11;
constexpr int CD_PROP_FLOAT3 = 48;
constexpr int CD_PROP_FLOAT2 = 49;
constexpr int CD_MLOOPUV = 16;
constexpr int CD_MPOLY = 25;
constexpr int CD_MLOOP = 26;

// Blender Object types
constexpr int OB_MESH = 1;
constexpr int OB_ARMATURE = 25;

// Convert a point from Blender Z-up right-handed to OpenGL Y-up right-handed: (x, y, z) -> (x, z, -y)
Vec3 b2glPoint(float bx, float by, float bz) {
    return {bx, bz, -by};
}

Mat4 readBlenderMat4(const float raw16[16]) {
    // Blender stores 4x4 matrices column-major in obmat[4][4] (each obmat[col][row])
    Mat4 m;
    for (int i = 0; i < 16; ++i) m.m[i] = raw16[i];
    return m;
}

std::string stripIdPrefix(const std::string& idName) {
    if (idName.size() > 2 &&
        ((idName[0] >= 'A' && idName[0] <= 'Z') && (idName[1] >= 'A' && idName[1] <= 'Z'))) {
        return idName.substr(2);
    }
    return idName;
}

std::string readIdName(const BlendFile& bf, const uint8_t* base, size_t sz, const SdnaStruct* st) {
    const uint8_t* idBase = nullptr;
    const SdnaStruct* idSt = nullptr;
    if (bf.readSubStruct(base, sz, st, "id", idBase, idSt)) {
        std::string n;
        if (bf.readString(idBase, idSt->byteSize, idSt, "name", n)) {
            return stripIdPrefix(n);
        }
    }
    return "";
}

bool readListBaseFirst(const BlendFile& bf, const uint8_t* base, size_t sz, const SdnaStruct* st,
                       const std::string& fieldName, uint64_t& firstPtr) {
    const uint8_t* lbBase = nullptr;
    const SdnaStruct* lbSt = nullptr;
    if (!bf.readSubStruct(base, sz, st, fieldName, lbBase, lbSt)) return false;
    return bf.readPointer(lbBase, lbSt->byteSize, lbSt, "first", firstPtr);
}

// Decode a packed Blender Image (Image -> PackedFile -> data)
int loadPackedImage(const BlendFile& bf, uint64_t imgAddr,
                    std::unordered_map<uint64_t, int>& imgCache,
                    ModelAsset& asset, int maxTexSize) {
    if (imgAddr == 0) return -1;
    auto it = imgCache.find(imgAddr);
    if (it != imgCache.end()) return it->second;

    const BlendBlock* imgBlk = bf.findBlockByOldAddr(imgAddr);
    if (!imgBlk) return -1;
    const SdnaStruct* imgSt = bf.sdna().getStructByIndex(imgBlk->sdnaIndex);
    if (!imgSt) return -1;
    const uint8_t* imgData = bf.blockData(*imgBlk);
    size_t imgSz = static_cast<size_t>(imgBlk->size);

    uint64_t pfAddr = 0;
    if (!bf.readPointer(imgData, imgSz, imgSt, "packedfile", pfAddr) || pfAddr == 0) {
        // Also check packedfiles ListBase (ImagePackedFile)
        uint64_t ipfAddr = 0;
        if (readListBaseFirst(bf, imgData, imgSz, imgSt, "packedfiles", ipfAddr) && ipfAddr != 0) {
            const BlendBlock* ipfBlk = bf.findBlockByOldAddr(ipfAddr);
            if (ipfBlk) {
                const SdnaStruct* ipfSt = bf.sdna().getStructByIndex(ipfBlk->sdnaIndex);
                bf.readPointer(bf.blockData(*ipfBlk), static_cast<size_t>(ipfBlk->size), ipfSt, "packedfile", pfAddr);
            }
        }
    }
    if (pfAddr == 0) return -1;

    const BlendBlock* pfBlk = bf.findBlockByOldAddr(pfAddr);
    if (!pfBlk) return -1;
    const SdnaStruct* pfSt = bf.sdna().getStructByIndex(pfBlk->sdnaIndex);
    if (!pfSt) return -1;

    int32_t packedSize = 0;
    uint64_t packedDataAddr = 0;
    bf.readInt32(bf.blockData(*pfBlk), static_cast<size_t>(pfBlk->size), pfSt, "size", packedSize);
    bf.readPointer(bf.blockData(*pfBlk), static_cast<size_t>(pfBlk->size), pfSt, "data", packedDataAddr);
    const BlendBlock* dataBlk = bf.findBlockByOldAddr(packedDataAddr);
    if (!dataBlk || packedSize <= 0 || static_cast<uint64_t>(packedSize) > dataBlk->size) return -1;

    int w = 0, h = 0, ch = 0;
    stbi_uc* pixels = stbi_load_from_memory(bf.blockData(*dataBlk), packedSize, &w, &h, &ch, 4);
    if (!pixels || w <= 0 || h <= 0) {
        if (pixels) stbi_image_free(pixels);
        return -1;
    }

    TextureData tex;
    tex.name = readIdName(bf, imgData, imgSz, imgSt);
    if (tex.name.empty()) tex.name = "PackedTexture_" + std::to_string(asset.textures.size());

    // Downsample if exceeding maxTexSize (respecting mobile memory budget)
    int targetW = w, targetH = h;
    while (targetW > maxTexSize || targetH > maxTexSize) {
        targetW = std::max(1, targetW / 2);
        targetH = std::max(1, targetH / 2);
    }

    tex.width = targetW;
    tex.height = targetH;
    tex.rgba.resize(static_cast<size_t>(targetW) * targetH * 4);
    if (targetW == w && targetH == h) {
        std::memcpy(tex.rgba.data(), pixels, tex.rgba.size());
    } else {
        for (int y = 0; y < targetH; ++y) {
            int sy = std::min(h - 1, (y * h) / targetH);
            for (int x = 0; x < targetW; ++x) {
                int sx = std::min(w - 1, (x * w) / targetW);
                std::memcpy(&tex.rgba[(y * targetW + x) * 4], &pixels[(sy * w + sx) * 4], 4);
            }
        }
    }
    stbi_image_free(pixels);

    int idx = static_cast<int>(asset.textures.size());
    asset.textures.push_back(std::move(tex));
    imgCache[imgAddr] = idx;
    return idx;
}

// Parse Material + Principled BSDF NodeTree
int loadMaterial(const BlendFile& bf, uint64_t matAddr,
                 std::unordered_map<uint64_t, int>& matCache,
                 std::unordered_map<uint64_t, int>& imgCache,
                 ModelAsset& asset, int maxTexSize) {
    if (matAddr == 0) return 0;
    auto it = matCache.find(matAddr);
    if (it != matCache.end()) return it->second;

    const BlendBlock* matBlk = bf.findBlockByOldAddr(matAddr);
    if (!matBlk) return 0;
    const SdnaStruct* matSt = bf.sdna().getStructByIndex(matBlk->sdnaIndex);
    if (!matSt) return 0;
    const uint8_t* mData = bf.blockData(*matBlk);
    size_t mSz = static_cast<size_t>(matBlk->size);

    MaterialData mat;
    mat.name = readIdName(bf, mData, mSz, matSt);
    if (mat.name.empty()) mat.name = "Material_" + std::to_string(asset.materials.size());

    float r = 0.8f, g = 0.8f, b = 0.8f, a = 1.0f;
    bf.readFloat(mData, mSz, matSt, "r", r);
    bf.readFloat(mData, mSz, matSt, "g", g);
    bf.readFloat(mData, mSz, matSt, "b", b);
    if (!bf.readFloat(mData, mSz, matSt, "a", a)) {
        bf.readFloat(mData, mSz, matSt, "alpha", a);
    }
    mat.baseColor = {r, g, b, a};
    mat.alpha = a;
    bf.readFloat(mData, mSz, matSt, "roughness", mat.roughness);
    bf.readFloat(mData, mSz, matSt, "metallic", mat.metallic);

    // Traverse Shader NodeTree for Principled BSDF and linked Image Texture
    uint64_t ntAddr = 0;
    if (bf.readPointer(mData, mSz, matSt, "nodetree", ntAddr) && ntAddr != 0) {
        const BlendBlock* ntBlk = bf.findBlockByOldAddr(ntAddr);
        if (ntBlk) {
            const SdnaStruct* ntSt = bf.sdna().getStructByIndex(ntBlk->sdnaIndex);
            uint64_t nodeAddr = 0;
            uint64_t linkAddr = 0;
            readListBaseFirst(bf, bf.blockData(*ntBlk), static_cast<size_t>(ntBlk->size), ntSt, "nodes", nodeAddr);
            readListBaseFirst(bf, bf.blockData(*ntBlk), static_cast<size_t>(ntBlk->size), ntSt, "links", linkAddr);

            // Map socket pointer -> source node pointer via bNodeLink
            std::unordered_map<uint64_t, uint64_t> toSockToFromNode;
            int guard = 0;
            while (linkAddr != 0 && guard++ < 512) {
                const BlendBlock* lBlk = bf.findBlockByOldAddr(linkAddr);
                if (!lBlk) break;
                const SdnaStruct* lSt = bf.sdna().getStructByIndex(lBlk->sdnaIndex);
                uint64_t fromNode = 0, toSock = 0, nextLink = 0;
                bf.readPointer(bf.blockData(*lBlk), static_cast<size_t>(lBlk->size), lSt, "fromnode", fromNode);
                bf.readPointer(bf.blockData(*lBlk), static_cast<size_t>(lBlk->size), lSt, "tosock", toSock);
                bf.readPointer(bf.blockData(*lBlk), static_cast<size_t>(lBlk->size), lSt, "next", nextLink);
                if (toSock != 0 && fromNode != 0) toSockToFromNode[toSock] = fromNode;
                linkAddr = nextLink;
            }

            // Walk bNode list
            guard = 0;
            while (nodeAddr != 0 && guard++ < 512) {
                const BlendBlock* nBlk = bf.findBlockByOldAddr(nodeAddr);
                if (!nBlk) break;
                const SdnaStruct* nSt = bf.sdna().getStructByIndex(nBlk->sdnaIndex);
                const uint8_t* nData = bf.blockData(*nBlk);
                size_t nSz = static_cast<size_t>(nBlk->size);

                std::string idname;
                int16_t nodeType = 0;
                bf.readString(nData, nSz, nSt, "idname", idname);
                bf.readInt16(nData, nSz, nSt, "type", nodeType);

                if (idname == "ShaderNodeBsdfPrincipled" || nodeType == 193) {
                    uint64_t sockAddr = 0;
                    readListBaseFirst(bf, nData, nSz, nSt, "inputs", sockAddr);
                    int sGuard = 0;
                    while (sockAddr != 0 && sGuard++ < 64) {
                        const BlendBlock* sBlk = bf.findBlockByOldAddr(sockAddr);
                        if (!sBlk) break;
                        const SdnaStruct* sSt = bf.sdna().getStructByIndex(sBlk->sdnaIndex);
                        const uint8_t* sData = bf.blockData(*sBlk);
                        size_t sSz = static_cast<size_t>(sBlk->size);

                        std::string sockName;
                        uint64_t defValAddr = 0, nextSock = 0;
                        bf.readString(sData, sSz, sSt, "name", sockName);
                        bf.readPointer(sData, sSz, sSt, "default_value", defValAddr);
                        bf.readPointer(sData, sSz, sSt, "next", nextSock);

                        if (sockName == "Base Color") {
                            // Check linked Image Texture first
                            auto linkIt = toSockToFromNode.find(sockAddr);
                            if (linkIt != toSockToFromNode.end()) {
                                const BlendBlock* texNodeBlk = bf.findBlockByOldAddr(linkIt->second);
                                if (texNodeBlk) {
                                    const SdnaStruct* tnSt = bf.sdna().getStructByIndex(texNodeBlk->sdnaIndex);
                                    uint64_t imgPtr = 0;
                                    if (bf.readPointer(bf.blockData(*texNodeBlk), static_cast<size_t>(texNodeBlk->size), tnSt, "id", imgPtr)) {
                                        mat.albedoTextureIndex = loadPackedImage(bf, imgPtr, imgCache, asset, maxTexSize);
                                    }
                                }
                            }
                            if (defValAddr != 0) {
                                const BlendBlock* vBlk = bf.findBlockByOldAddr(defValAddr);
                                if (vBlk && vBlk->size >= 16) {
                                    const SdnaStruct* vSt = bf.sdna().getStructByIndex(vBlk->sdnaIndex);
                                    float rgba[4] = {0.8f, 0.8f, 0.8f, 1.0f};
                                    if (bf.readFloats(bf.blockData(*vBlk), static_cast<size_t>(vBlk->size), vSt, "value", rgba, 4)) {
                                        mat.baseColor = {rgba[0], rgba[1], rgba[2], rgba[3]};
                                    }
                                }
                            }
                        } else if (sockName == "Metallic" && defValAddr != 0) {
                            const BlendBlock* vBlk = bf.findBlockByOldAddr(defValAddr);
                            if (vBlk && vBlk->size >= 4) {
                                const SdnaStruct* vSt = bf.sdna().getStructByIndex(vBlk->sdnaIndex);
                                bf.readFloat(bf.blockData(*vBlk), static_cast<size_t>(vBlk->size), vSt, "value", mat.metallic);
                            }
                        } else if (sockName == "Roughness" && defValAddr != 0) {
                            const BlendBlock* vBlk = bf.findBlockByOldAddr(defValAddr);
                            if (vBlk && vBlk->size >= 4) {
                                const SdnaStruct* vSt = bf.sdna().getStructByIndex(vBlk->sdnaIndex);
                                bf.readFloat(bf.blockData(*vBlk), static_cast<size_t>(vBlk->size), vSt, "value", mat.roughness);
                            }
                        } else if (sockName == "Alpha" && defValAddr != 0) {
                            const BlendBlock* vBlk = bf.findBlockByOldAddr(defValAddr);
                            if (vBlk && vBlk->size >= 4) {
                                const SdnaStruct* vSt = bf.sdna().getStructByIndex(vBlk->sdnaIndex);
                                bf.readFloat(bf.blockData(*vBlk), static_cast<size_t>(vBlk->size), vSt, "value", mat.alpha);
                            }
                        }
                        sockAddr = nextSock;
                    }
                }

                uint64_t nextNode = 0;
                bf.readPointer(nData, nSz, nSt, "next", nextNode);
                nodeAddr = nextNode;
            }
        }
    }

    mat.transparent = (mat.alpha < 0.99f);
    int idx = static_cast<int>(asset.materials.size());
    asset.materials.push_back(std::move(mat));
    matCache[matAddr] = idx;
    return idx;
}

// Helper to find a CustomData layer pointer by type (and optional name)
const BlendBlock* findCustomDataLayer(const BlendFile& bf, const uint8_t* meshData, size_t meshSz,
                                      const SdnaStruct* meshSt, const std::string& cdFieldName,
                                      int targetType, const std::string& optionalName = "") {
    const uint8_t* cdBase = nullptr;
    const SdnaStruct* cdSt = nullptr;
    if (!bf.readSubStruct(meshData, meshSz, meshSt, cdFieldName, cdBase, cdSt)) return nullptr;

    int32_t totlayer = 0;
    uint64_t layersAddr = 0;
    bf.readInt32(cdBase, cdSt->byteSize, cdSt, "totlayer", totlayer);
    bf.readPointer(cdBase, cdSt->byteSize, cdSt, "layers", layersAddr);
    if (totlayer <= 0 || layersAddr == 0) return nullptr;

    const BlendBlock* layersBlk = bf.findBlockByOldAddr(layersAddr);
    if (!layersBlk) return nullptr;
    const SdnaStruct* layerSt = bf.sdna().getStructByIndex(layersBlk->sdnaIndex);
    if (!layerSt || layerSt->byteSize == 0) return nullptr;

    const uint8_t* base = bf.blockData(*layersBlk);
    int32_t maxLayers = std::min<int32_t>(totlayer, static_cast<int32_t>(layersBlk->size / layerSt->byteSize));

    const BlendBlock* fallback = nullptr;
    for (int32_t i = 0; i < maxLayers; ++i) {
        const uint8_t* lPtr = base + static_cast<size_t>(i) * layerSt->byteSize;
        int32_t type = -1;
        uint64_t dataAddr = 0;
        std::string layerName;
        bf.readInt32(lPtr, layerSt->byteSize, layerSt, "type", type);
        bf.readPointer(lPtr, layerSt->byteSize, layerSt, "data", dataAddr);
        bf.readString(lPtr, layerSt->byteSize, layerSt, "name", layerName);

        if (type == targetType && dataAddr != 0) {
            const BlendBlock* dBlk = bf.findBlockByOldAddr(dataAddr);
            if (!dBlk) continue;
            if (optionalName.empty() || layerName == optionalName) {
                return dBlk;
            }
            if (!fallback) fallback = dBlk;
        }
    }
    return fallback;
}

// Recursively traverse Armature Bone hierarchy
void parseBoneRecursive(const BlendFile& bf, uint64_t boneAddr, int parentIdx,
                        const Mat4& b2gl, const Mat4& armWorldB,
                        SkeletonData& skel) {
    int guard = 0;
    while (boneAddr != 0 && guard++ < 256) {
        const BlendBlock* bBlk = bf.findBlockByOldAddr(boneAddr);
        if (!bBlk) break;
        const SdnaStruct* bSt = bf.sdna().getStructByIndex(bBlk->sdnaIndex);
        if (!bSt) break;
        const uint8_t* bData = bf.blockData(*bBlk);
        size_t bSz = static_cast<size_t>(bBlk->size);

        BoneData bone;
        bone.parentIndex = parentIdx;
        bf.readString(bData, bSz, bSt, "name", bone.name);

        float armHead[3] = {0, 0, 0}, armTail[3] = {0, 0, 1};
        bf.readFloats(bData, bSz, bSt, "arm_head", armHead, 3);
        bf.readFloats(bData, bSz, bSt, "arm_tail", armTail, 3);

        Vec3 headB = armWorldB.transformPoint({armHead[0], armHead[1], armHead[2]});
        Vec3 tailB = armWorldB.transformPoint({armTail[0], armTail[1], armTail[2]});
        bone.head = b2glPoint(headB.x, headB.y, headB.z);
        bone.tail = b2glPoint(tailB.x, tailB.y, tailB.z);

        float armMatRaw[16];
        Mat4 armMatB = Mat4::identity();
        if (bf.readFloats(bData, bSz, bSt, "arm_mat", armMatRaw, 16)) {
            armMatB = armWorldB * readBlenderMat4(armMatRaw);
        } else {
            armMatB = armWorldB * Mat4::translation({armHead[0], armHead[1], armHead[2]});
        }

        // Convert bone matrix into GL Y-up space: M_gl = B2GL * M_b * B2GL^-1
        Mat4 b2glInv = b2gl.inverse();
        bone.restArmMatrix = b2gl * armMatB * b2glInv;
        bone.invBindMatrix = bone.restArmMatrix.inverse();
        if (parentIdx >= 0) {
            bone.restLocalMatrix = skel.bones[parentIdx].invBindMatrix * bone.restArmMatrix;
        } else {
            bone.restLocalMatrix = bone.restArmMatrix;
        }

        int myIdx = static_cast<int>(skel.bones.size());
        skel.bones.push_back(bone);

        uint64_t childAddr = 0;
        if (readListBaseFirst(bf, bData, bSz, bSt, "childbase", childAddr) && childAddr != 0) {
            parseBoneRecursive(bf, childAddr, myIdx, b2gl, armWorldB, skel);
        }

        uint64_t nextAddr = 0;
        bf.readPointer(bData, bSz, bSt, "next", nextAddr);
        boneAddr = nextAddr;
    }
}

// Parse Actions & FCurves (supports pose.bones["Name"].location / rotation_euler / rotation_quaternion / scale)
void parseActions(const BlendFile& bf, SkeletonData& skel) {
    if (skel.bones.empty()) return;
    std::unordered_map<std::string, int> boneNameToIdx;
    for (size_t i = 0; i < skel.bones.size(); ++i) {
        boneNameToIdx[skel.bones[i].name] = static_cast<int>(i);
    }

    for (const auto& blk : bf.blocks()) {
        if (std::memcmp(blk.code, "AC", 2) != 0) continue;
        const SdnaStruct* acSt = bf.sdna().getStructByIndex(blk.sdnaIndex);
        if (!acSt) continue;
        const uint8_t* acData = bf.blockData(blk);
        size_t acSz = static_cast<size_t>(blk.size);

        AnimationClip clip;
        clip.name = readIdName(bf, acData, acSz, acSt);
        if (clip.name.empty()) clip.name = "Action_" + std::to_string(skel.clips.size() + 1);
        clip.fps = 24.0f;

        float minFrame = 1e9f, maxFrame = -1e9f;

        uint64_t fcuAddr = 0;
        readListBaseFirst(bf, acData, acSz, acSt, "curves", fcuAddr);
        int guard = 0;
        while (fcuAddr != 0 && guard++ < 2048) {
            const BlendBlock* fBlk = bf.findBlockByOldAddr(fcuAddr);
            if (!fBlk) break;
            const SdnaStruct* fSt = bf.sdna().getStructByIndex(fBlk->sdnaIndex);
            const uint8_t* fData = bf.blockData(*fBlk);
            size_t fSz = static_cast<size_t>(fBlk->size);

            uint64_t rnaPathAddr = 0, beztAddr = 0, nextFcu = 0;
            int32_t arrayIdx = 0;
            int32_t totvert = 0;
            bf.readPointer(fData, fSz, fSt, "rna_path", rnaPathAddr);
            bf.readPointer(fData, fSz, fSt, "bezt", beztAddr);
            bf.readInt32(fData, fSz, fSt, "array_index", arrayIdx);
            bf.readInt32(fData, fSz, fSt, "totvert", totvert);
            bf.readPointer(fData, fSz, fSt, "next", nextFcu);

            if (rnaPathAddr != 0 && beztAddr != 0 && totvert > 0) {
                const BlendBlock* pBlk = bf.findBlockByOldAddr(rnaPathAddr);
                const BlendBlock* bzBlk = bf.findBlockByOldAddr(beztAddr);
                if (pBlk && bzBlk) {
                    std::string rnaPath(reinterpret_cast<const char*>(bf.blockData(*pBlk)),
                                        strnlen(reinterpret_cast<const char*>(bf.blockData(*pBlk)), static_cast<size_t>(pBlk->size)));
                    // Parse pose.bones["BoneName"].property
                    size_t q1 = rnaPath.find("pose.bones[\"");
                    if (q1 != std::string::npos) {
                        size_t nameStart = q1 + 12;
                        size_t q2 = rnaPath.find("\"]", nameStart);
                        if (q2 != std::string::npos) {
                            std::string boneName = rnaPath.substr(nameStart, q2 - nameStart);
                            std::string propStr = rnaPath.substr(q2 + 2);
                            auto bIt = boneNameToIdx.find(boneName);
                            if (bIt != boneNameToIdx.end()) {
                                BoneChannel ch;
                                ch.boneIndex = bIt->second;
                                bool validProp = true;
                                if (propStr == ".location") {
                                    ch.property = (arrayIdx == 0) ? BoneChannel::Property::LocX
                                                : (arrayIdx == 1) ? BoneChannel::Property::LocY
                                                : BoneChannel::Property::LocZ;
                                } else if (propStr == ".rotation_euler") {
                                    ch.property = (arrayIdx == 0) ? BoneChannel::Property::RotEulerX
                                                : (arrayIdx == 1) ? BoneChannel::Property::RotEulerY
                                                : BoneChannel::Property::RotEulerZ;
                                } else if (propStr == ".rotation_quaternion") {
                                    ch.property = (arrayIdx == 0) ? BoneChannel::Property::RotQuatW
                                                : (arrayIdx == 1) ? BoneChannel::Property::RotQuatX
                                                : (arrayIdx == 2) ? BoneChannel::Property::RotQuatY
                                                : BoneChannel::Property::RotQuatZ;
                                } else if (propStr == ".scale") {
                                    ch.property = (arrayIdx == 0) ? BoneChannel::Property::ScaleX
                                                : (arrayIdx == 1) ? BoneChannel::Property::ScaleY
                                                : BoneChannel::Property::ScaleZ;
                                } else {
                                    validProp = false;
                                }

                                if (validProp) {
                                    const SdnaStruct* bzSt = bf.sdna().getStructByIndex(bzBlk->sdnaIndex);
                                    size_t stride = (bzSt && bzSt->byteSize > 0) ? bzSt->byteSize : 72;
                                    const uint8_t* bzBase = bf.blockData(*bzBlk);
                                    int32_t count = std::min<int32_t>(totvert, static_cast<int32_t>(bzBlk->size / stride));
                                    ch.keyframes.reserve(count);
                                    for (int32_t k = 0; k < count; ++k) {
                                        float vec[9] = {};
                                        if (bzSt && bf.readFloats(bzBase + k * stride, stride, bzSt, "vec", vec, 9)) {
                                            // vec[3] = control point X (frame), vec[4] = control point Y (value)
                                            ch.keyframes.push_back({vec[3], vec[4]});
                                            minFrame = std::min(minFrame, vec[3]);
                                            maxFrame = std::max(maxFrame, vec[3]);
                                        }
                                    }
                                    if (!ch.keyframes.empty()) {
                                        clip.channels.push_back(std::move(ch));
                                    }
                                }
                            }
                        }
                    }
                }
            }
            fcuAddr = nextFcu;
        }

        if (!clip.channels.empty()) {
            clip.frameStart = (minFrame < 1e8f) ? minFrame : 0.0f;
            clip.frameEnd = (maxFrame > -1e8f && maxFrame > clip.frameStart) ? maxFrame : (clip.frameStart + 60.0f);
            skel.clips.push_back(std::move(clip));
        }
    }
}

} // namespace

LoadModelResult BlendSceneLoader::loadFromFile(const std::string& filePath, int maxTextureSize) {
    LoadModelResult res;
    auto dec = BlendDecompressor::decompressFile(filePath);
    if (!dec.ok) {
        res.error = dec.error;
        return res;
    }

    std::string displayName = filePath;
    size_t slash = displayName.find_last_of("/\\");
    if (slash != std::string::npos) displayName = displayName.substr(slash + 1);
    size_t dot = displayName.rfind(".blend");
    if (dot != std::string::npos) displayName = displayName.substr(0, dot);

    BlendFile bf;
    if (!bf.loadFromBuffer(std::move(dec.data), dec.compressionType)) {
        res.error = bf.lastError();
        return res;
    }

    res.asset.name = displayName;
    res.asset.sourcePath = filePath;
    res.asset.blenderVersion = bf.version();
    res.asset.compressionType = bf.compressionType();

    // Default material at index 0
    MaterialData defaultMat;
    defaultMat.name = "Default Clay";
    defaultMat.baseColor = {0.75f, 0.76f, 0.78f, 1.0f};
    defaultMat.roughness = 0.55f;
    res.asset.materials.push_back(defaultMat);

    std::unordered_map<uint64_t, int> matCache;
    std::unordered_map<uint64_t, int> imgCache;
    Mat4 b2gl = Mat4::blenderToOpenGL();

    // Pass 1: Extract Armature(s) first so mesh vertex groups can map to bones
    for (const auto& blk : bf.blocks()) {
        if (std::memcmp(blk.code, "OB", 2) != 0) continue;
        const SdnaStruct* obSt = bf.sdna().getStructByIndex(blk.sdnaIndex);
        if (!obSt) continue;
        const uint8_t* obData = bf.blockData(blk);
        size_t obSz = static_cast<size_t>(blk.size);

        int16_t obType = 0;
        bf.readInt16(obData, obSz, obSt, "type", obType);
        if (obType != OB_ARMATURE) continue;

        uint64_t dataAddr = 0;
        bf.readPointer(obData, obSz, obSt, "data", dataAddr);
        const BlendBlock* arBlk = bf.findBlockByOldAddr(dataAddr);
        if (!arBlk) continue;
        const SdnaStruct* arSt = bf.sdna().getStructByIndex(arBlk->sdnaIndex);
        if (!arSt) continue;

        float obmatRaw[16];
        Mat4 armWorldB = Mat4::identity();
        if (bf.readFloats(obData, obSz, obSt, "obmat", obmatRaw, 16)) {
            Mat4 m = readBlenderMat4(obmatRaw);
            // Check non-zero matrix
            if (std::fabs(m.m[0]) + std::fabs(m.m[5]) + std::fabs(m.m[10]) > 1e-4f) {
                armWorldB = m;
            }
        }

        res.asset.skeleton.armatureName = readIdName(bf, obData, obSz, obSt);
        res.asset.skeleton.armatureTransform = b2gl * armWorldB * b2gl.inverse();

        uint64_t boneAddr = 0;
        if (readListBaseFirst(bf, bf.blockData(*arBlk), static_cast<size_t>(arBlk->size), arSt, "bonebase", boneAddr)) {
            parseBoneRecursive(bf, boneAddr, -1, b2gl, armWorldB, res.asset.skeleton);
        }
        break; // Primary armature
    }

    // Parse animation actions for the armature
    if (!res.asset.skeleton.bones.empty()) {
        res.asset.skeleton.skinMatrices.assign(res.asset.skeleton.bones.size(), Mat4::identity());
        parseActions(bf, res.asset.skeleton);
    }

    std::unordered_map<std::string, int> boneNameToIdx;
    for (size_t i = 0; i < res.asset.skeleton.bones.size(); ++i) {
        boneNameToIdx[res.asset.skeleton.bones[i].name] = static_cast<int>(i);
    }

    // Pass 2: Extract all Mesh Objects
    for (const auto& blk : bf.blocks()) {
        if (std::memcmp(blk.code, "OB", 2) != 0) continue;
        const SdnaStruct* obSt = bf.sdna().getStructByIndex(blk.sdnaIndex);
        if (!obSt) continue;
        const uint8_t* obData = bf.blockData(blk);
        size_t obSz = static_cast<size_t>(blk.size);

        int16_t obType = 0;
        bf.readInt16(obData, obSz, obSt, "type", obType);
        if (obType != OB_MESH) continue;

        std::string objName = readIdName(bf, obData, obSz, obSt);
        if (objName.empty()) objName = "MeshObject_" + std::to_string(res.asset.parts.size() + 1);

        // Build object transform in Blender space
        Mat4 objMatB = Mat4::identity();
        float obmatRaw[16];
        bool hasObmat = false;
        if (bf.readFloats(obData, obSz, obSt, "obmat", obmatRaw, 16)) {
            Mat4 m = readBlenderMat4(obmatRaw);
            if (std::fabs(m.m[0]) + std::fabs(m.m[5]) + std::fabs(m.m[10]) > 1e-4f) {
                objMatB = m;
                hasObmat = true;
            }
        }
        if (!hasObmat) {
            float loc[3] = {0, 0, 0}, rot[3] = {0, 0, 0}, scl[3] = {1, 1, 1};
            bf.readFloats(obData, obSz, obSt, "loc", loc, 3);
            bf.readFloats(obData, obSz, obSt, "rot", rot, 3);
            bf.readFloats(obData, obSz, obSt, "scale", scl, 3);
            objMatB = Mat4::composeTRS({loc[0], loc[1], loc[2]}, Quat::fromEulerXYZ(rot[0], rot[1], rot[2]), {scl[0], scl[1], scl[2]});
        }

        uint64_t meshAddr = 0;
        if (!bf.readPointer(obData, obSz, obSt, "data", meshAddr) || meshAddr == 0) continue;
        const BlendBlock* meBlk = bf.findBlockByOldAddr(meshAddr);
        if (!meBlk) continue;
        const SdnaStruct* meSt = bf.sdna().getStructByIndex(meBlk->sdnaIndex);
        if (!meSt) continue;
        const uint8_t* meData = bf.blockData(*meBlk);
        size_t meSz = static_cast<size_t>(meBlk->size);

        // Read material slots on Mesh (and fallback to Object)
        std::vector<int> meshMaterialIndices;
        int16_t totcol = 0;
        uint64_t matArrAddr = 0;
        bf.readInt16(meData, meSz, meSt, "totcol", totcol);
        bf.readPointer(meData, meSz, meSt, "mat", matArrAddr);
        if (totcol > 0 && matArrAddr != 0) {
            const BlendBlock* maArrBlk = bf.findBlockByOldAddr(matArrAddr);
            if (maArrBlk) {
                int pSz = bf.pointerSize();
                int count = std::min<int>(totcol, static_cast<int>(maArrBlk->size / pSz));
                for (int i = 0; i < count; ++i) {
                    uint64_t mPtr = bf.rawPtr(bf.blockData(*maArrBlk) + i * pSz);
                    meshMaterialIndices.push_back(loadMaterial(bf, mPtr, matCache, imgCache, res.asset, maxTextureSize));
                }
            }
        }
        if (meshMaterialIndices.empty()) meshMaterialIndices.push_back(0);

        // Read vertex group names (for skinning -> bone index mapping)
        std::vector<int> vgroupToBone;
        uint64_t defGroupAddr = 0;
        if (!readListBaseFirst(bf, meData, meSz, meSt, "vertex_group_names", defGroupAddr) || defGroupAddr == 0) {
            readListBaseFirst(bf, obData, obSz, obSt, "defbase", defGroupAddr);
        }
        int vgGuard = 0;
        while (defGroupAddr != 0 && vgGuard++ < 512) {
            const BlendBlock* dgBlk = bf.findBlockByOldAddr(defGroupAddr);
            if (!dgBlk) break;
            const SdnaStruct* dgSt = bf.sdna().getStructByIndex(dgBlk->sdnaIndex);
            std::string gName;
            uint64_t nextDg = 0;
            bf.readString(bf.blockData(*dgBlk), static_cast<size_t>(dgBlk->size), dgSt, "name", gName);
            bf.readPointer(bf.blockData(*dgBlk), static_cast<size_t>(dgBlk->size), dgSt, "next", nextDg);
            auto bIt = boneNameToIdx.find(gName);
            vgroupToBone.push_back(bIt != boneNameToIdx.end() ? bIt->second : -1);
            defGroupAddr = nextDg;
        }

        // Read Vertices (Supports BOTH Blender 3.4-5.x CustomData "position" AND Legacy MVert!)
        int32_t totvert = 0;
        bf.readInt32(meData, meSz, meSt, "totvert", totvert);
        if (totvert <= 0) continue;

        std::vector<Vec3> positions(totvert);
        bool gotPositions = false;

        // Modern Blender 3.4+ / 4.x / 5.x: vdata CD_PROP_FLOAT3 "position"
        if (const BlendBlock* posBlk = findCustomDataLayer(bf, meData, meSz, meSt, "vdata", CD_PROP_FLOAT3, "position")) {
            if (posBlk->size >= static_cast<uint64_t>(totvert) * 12) {
                const uint8_t* pBase = bf.blockData(*posBlk);
                for (int32_t i = 0; i < totvert; ++i) {
                    Vec3 pB{bf.rawF32(pBase + i * 12), bf.rawF32(pBase + i * 12 + 4), bf.rawF32(pBase + i * 12 + 8)};
                    Vec3 wB = objMatB.transformPoint(pB);
                    positions[i] = b2glPoint(wB.x, wB.y, wB.z);
                }
                gotPositions = true;
            }
        }
        // Legacy Blender 2.8 - 3.3: mvert / CD_MVERT
        if (!gotPositions) {
            uint64_t mvertAddr = 0;
            const BlendBlock* mvBlk = nullptr;
            if (bf.readPointer(meData, meSz, meSt, "mvert", mvertAddr) && mvertAddr != 0) {
                mvBlk = bf.findBlockByOldAddr(mvertAddr);
            }
            if (!mvBlk) mvBlk = findCustomDataLayer(bf, meData, meSz, meSt, "vdata", CD_MVERT);
            if (mvBlk) {
                const SdnaStruct* mvSt = bf.sdna().getStructByIndex(mvBlk->sdnaIndex);
                size_t stride = (mvSt && mvSt->byteSize > 0) ? mvSt->byteSize : 20;
                const uint8_t* mvBase = bf.blockData(*mvBlk);
                int32_t avail = std::min<int32_t>(totvert, static_cast<int32_t>(mvBlk->size / stride));
                for (int32_t i = 0; i < avail; ++i) {
                    float co[3] = {0, 0, 0};
                    if (mvSt && bf.readFloats(mvBase + i * stride, stride, mvSt, "co", co, 3)) {
                        Vec3 wB = objMatB.transformPoint({co[0], co[1], co[2]});
                        positions[i] = b2glPoint(wB.x, wB.y, wB.z);
                    }
                }
                gotPositions = true;
            }
        }
        if (!gotPositions) continue;

        // Read Vertex Skin Weights (MDeformVert)
        struct SkinInfo { uint16_t idx[4] = {0,0,0,0}; float w[4] = {0,0,0,0}; };
        std::vector<SkinInfo> vertexSkins(totvert);
        bool meshHasSkin = false;
        if (!vgroupToBone.empty()) {
            uint64_t dvertAddr = 0;
            const BlendBlock* dvBlk = nullptr;
            if (bf.readPointer(meData, meSz, meSt, "dvert", dvertAddr) && dvertAddr != 0) {
                dvBlk = bf.findBlockByOldAddr(dvertAddr);
            }
            if (!dvBlk) dvBlk = findCustomDataLayer(bf, meData, meSz, meSt, "vdata", CD_MDEFORMVERT);
            if (dvBlk) {
                const SdnaStruct* dvSt = bf.sdna().getStructByIndex(dvBlk->sdnaIndex);
                size_t dvStride = (dvSt && dvSt->byteSize > 0) ? dvSt->byteSize : 16;
                const uint8_t* dvBase = bf.blockData(*dvBlk);
                int32_t avail = std::min<int32_t>(totvert, static_cast<int32_t>(dvBlk->size / dvStride));
                for (int32_t v = 0; v < avail; ++v) {
                    const uint8_t* dvPtr = dvBase + v * dvStride;
                    uint64_t dwAddr = 0;
                    int32_t totweight = 0;
                    bf.readPointer(dvPtr, dvStride, dvSt, "dw", dwAddr);
                    bf.readInt32(dvPtr, dvStride, dvSt, "totweight", totweight);
                    if (dwAddr == 0 || totweight <= 0) continue;
                    const BlendBlock* dwBlk = bf.findBlockByOldAddr(dwAddr);
                    if (!dwBlk) continue;
                    const SdnaStruct* dwSt = bf.sdna().getStructByIndex(dwBlk->sdnaIndex);
                    size_t dwStride = (dwSt && dwSt->byteSize > 0) ? dwSt->byteSize : 8;
                    const uint8_t* dwBase = bf.blockData(*dwBlk);

                    std::vector<std::pair<float, uint16_t>> pairs;
                    int32_t wc = std::min<int32_t>(totweight, static_cast<int32_t>(dwBlk->size / dwStride));
                    for (int32_t j = 0; j < wc; ++j) {
                        int32_t defNr = -1;
                        float weight = 0.0f;
                        bf.readInt32(dwBase + j * dwStride, dwStride, dwSt, "def_nr", defNr);
                        bf.readFloat(dwBase + j * dwStride, dwStride, dwSt, "weight", weight);
                        if (defNr >= 0 && defNr < static_cast<int32_t>(vgroupToBone.size()) &&
                            vgroupToBone[defNr] >= 0 && weight > 1e-4f) {
                            pairs.push_back({weight, static_cast<uint16_t>(vgroupToBone[defNr])});
                        }
                    }
                    if (!pairs.empty()) {
                        std::sort(pairs.begin(), pairs.end(), [](auto& a, auto& b) { return a.first > b.first; });
                        float sum = 0.0f;
                        int take = std::min<int>(4, static_cast<int>(pairs.size()));
                        for (int k = 0; k < take; ++k) sum += pairs[k].first;
                        if (sum > 1e-5f) {
                            for (int k = 0; k < take; ++k) {
                                vertexSkins[v].idx[k] = pairs[k].second;
                                vertexSkins[v].w[k] = pairs[k].first / sum;
                            }
                            meshHasSkin = true;
                        }
                    }
                }
            }
        }

        // Read Loops (corner_verts) and Polygons/Faces (Modern 3.4-5.x & Legacy 2.8-3.3)
        int32_t totloop = 0, totpoly = 0;
        bf.readInt32(meData, meSz, meSt, "totloop", totloop);
        if (!bf.readInt32(meData, meSz, meSt, "totpoly", totpoly)) {
            bf.readInt32(meData, meSz, meSt, "faces_num", totpoly);
        }
        if (totloop <= 0 || totpoly <= 0) continue;

        std::vector<int32_t> loopVerts(totloop, 0);
        bool gotLoops = false;
        if (const BlendBlock* cvBlk = findCustomDataLayer(bf, meData, meSz, meSt, "ldata", CD_PROP_INT32, ".corner_vert")) {
            if (cvBlk->size >= static_cast<uint64_t>(totloop) * 4) {
                const uint8_t* p = bf.blockData(*cvBlk);
                for (int32_t i = 0; i < totloop; ++i) loopVerts[i] = bf.rawI32(p + i * 4);
                gotLoops = true;
            }
        }
        if (!gotLoops) {
            uint64_t mloopAddr = 0;
            const BlendBlock* mlBlk = nullptr;
            if (bf.readPointer(meData, meSz, meSt, "mloop", mloopAddr) && mloopAddr != 0) {
                mlBlk = bf.findBlockByOldAddr(mloopAddr);
            }
            if (!mlBlk) mlBlk = findCustomDataLayer(bf, meData, meSz, meSt, "ldata", CD_MLOOP);
            if (mlBlk) {
                const SdnaStruct* mlSt = bf.sdna().getStructByIndex(mlBlk->sdnaIndex);
                size_t stride = (mlSt && mlSt->byteSize > 0) ? mlSt->byteSize : 8;
                const uint8_t* base = bf.blockData(*mlBlk);
                int32_t avail = std::min<int32_t>(totloop, static_cast<int32_t>(mlBlk->size / stride));
                for (int32_t i = 0; i < avail; ++i) {
                    bf.readInt32(base + i * stride, stride, mlSt, "v", loopVerts[i]);
                }
                gotLoops = true;
            }
        }
        if (!gotLoops) continue;

        // Read UVs (optional)
        std::vector<Vec2> loopUVs(totloop, {0.0f, 0.0f});
        if (const BlendBlock* uvBlk = findCustomDataLayer(bf, meData, meSz, meSt, "ldata", CD_PROP_FLOAT2)) {
            if (uvBlk->size >= static_cast<uint64_t>(totloop) * 8) {
                const uint8_t* p = bf.blockData(*uvBlk);
                for (int32_t i = 0; i < totloop; ++i) {
                    loopUVs[i] = {bf.rawF32(p + i * 8), 1.0f - bf.rawF32(p + i * 8 + 4)};
                }
            }
        } else if (const BlendBlock* uvBlk2 = findCustomDataLayer(bf, meData, meSz, meSt, "ldata", CD_MLOOPUV)) {
            const SdnaStruct* uvSt = bf.sdna().getStructByIndex(uvBlk2->sdnaIndex);
            size_t stride = (uvSt && uvSt->byteSize > 0) ? uvSt->byteSize : 12;
            const uint8_t* p = bf.blockData(*uvBlk2);
            int32_t avail = std::min<int32_t>(totloop, static_cast<int32_t>(uvBlk2->size / stride));
            for (int32_t i = 0; i < avail; ++i) {
                float uv[2] = {0, 0};
                if (uvSt && bf.readFloats(p + i * stride, stride, uvSt, "uv", uv, 2)) {
                    loopUVs[i] = {uv[0], 1.0f - uv[1]};
                }
            }
        }

        // Read Polygons (face loopstart, totloop, mat_nr)
        struct PolyInfo { int32_t start = 0; int32_t count = 0; int32_t matNr = 0; };
        std::vector<PolyInfo> polys(totpoly);
        bool gotPolys = false;

        // Modern Blender 3.6+/4.x/5.x: poly_offset_indices / face_offset_indices
        uint64_t offsetAddr = 0;
        if ((bf.readPointer(meData, meSz, meSt, "poly_offset_indices", offsetAddr) ||
             bf.readPointer(meData, meSz, meSt, "face_offset_indices", offsetAddr)) && offsetAddr != 0) {
            const BlendBlock* offBlk = bf.findBlockByOldAddr(offsetAddr);
            if (offBlk && offBlk->size >= static_cast<uint64_t>(totpoly + 1) * 4) {
                const uint8_t* p = bf.blockData(*offBlk);
                for (int32_t i = 0; i < totpoly; ++i) {
                    int32_t s0 = bf.rawI32(p + i * 4);
                    int32_t s1 = bf.rawI32(p + (i + 1) * 4);
                    polys[i] = {s0, s1 - s0, 0};
                }
                if (const BlendBlock* matIdxBlk = findCustomDataLayer(bf, meData, meSz, meSt, "pdata", CD_PROP_INT32, "material_index")) {
                    if (matIdxBlk->size >= static_cast<uint64_t>(totpoly) * 4) {
                        const uint8_t* mp = bf.blockData(*matIdxBlk);
                        for (int32_t i = 0; i < totpoly; ++i) polys[i].matNr = bf.rawI32(mp + i * 4);
                    }
                }
                gotPolys = true;
            }
        }
        // Legacy Blender 2.8 - 3.5: mpoly / CD_MPOLY
        if (!gotPolys) {
            uint64_t mpolyAddr = 0;
            const BlendBlock* mpBlk = nullptr;
            if (bf.readPointer(meData, meSz, meSt, "mpoly", mpolyAddr) && mpolyAddr != 0) {
                mpBlk = bf.findBlockByOldAddr(mpolyAddr);
            }
            if (!mpBlk) mpBlk = findCustomDataLayer(bf, meData, meSz, meSt, "pdata", CD_MPOLY);
            if (mpBlk) {
                const SdnaStruct* mpSt = bf.sdna().getStructByIndex(mpBlk->sdnaIndex);
                size_t stride = (mpSt && mpSt->byteSize > 0) ? mpSt->byteSize : 12;
                const uint8_t* base = bf.blockData(*mpBlk);
                int32_t avail = std::min<int32_t>(totpoly, static_cast<int32_t>(mpBlk->size / stride));
                for (int32_t i = 0; i < avail; ++i) {
                    int32_t ls = 0, tl = 0;
                    int16_t mn = 0;
                    bf.readInt32(base + i * stride, stride, mpSt, "loopstart", ls);
                    bf.readInt32(base + i * stride, stride, mpSt, "totloop", tl);
                    bf.readInt16(base + i * stride, stride, mpSt, "mat_nr", mn);
                    polys[i] = {ls, tl, mn};
                }
                gotPolys = true;
            }
        }
        if (!gotPolys) continue;

        // Group faces by material slot into MeshParts
        std::unordered_map<int, MeshPart> partsByMatSlot;
        for (const auto& poly : polys) {
            if (poly.count < 3 || poly.start < 0 || poly.start + poly.count > totloop) continue;
            int slot = std::clamp<int>(poly.matNr, 0, static_cast<int>(meshMaterialIndices.size()) - 1);
            int globalMatIdx = meshMaterialIndices[slot];

            auto& part = partsByMatSlot[slot];
            if (part.objectName.empty()) {
                part.objectName = objName;
                part.materialIndex = globalMatIdx;
                part.isSkinned = meshHasSkin;
                if (meshMaterialIndices.size() > 1 && globalMatIdx < static_cast<int>(res.asset.materials.size())) {
                    part.name = objName + " · " + res.asset.materials[globalMatIdx].name;
                } else {
                    part.name = objName;
                }
            }

            // Compute face normal for flat/smooth accumulation
            int32_t v0Idx = loopVerts[poly.start];
            int32_t v1Idx = loopVerts[poly.start + 1];
            int32_t v2Idx = loopVerts[poly.start + 2];
            if (v0Idx < 0 || v0Idx >= totvert || v1Idx < 0 || v1Idx >= totvert || v2Idx < 0 || v2Idx >= totvert) continue;

            Vec3 faceN = (positions[v1Idx] - positions[v0Idx]).cross(positions[v2Idx] - positions[v0Idx]).normalized();

            uint32_t baseVert = static_cast<uint32_t>(part.vertices.size());
            for (int32_t k = 0; k < poly.count; ++k) {
                int32_t lIdx = poly.start + k;
                int32_t vIdx = loopVerts[lIdx];
                if (vIdx < 0 || vIdx >= totvert) vIdx = 0;

                Vertex vtx;
                vtx.position = positions[vIdx];
                vtx.normal = faceN;
                vtx.uv = loopUVs[lIdx];
                if (meshHasSkin) {
                    for (int b = 0; b < 4; ++b) {
                        vtx.boneIndices[b] = vertexSkins[vIdx].idx[b];
                        vtx.boneWeights[b] = vertexSkins[vIdx].w[b];
                    }
                }
                part.localBounds.expand(vtx.position);
                part.vertices.push_back(vtx);
            }

            // Fan triangulation for triangles, quads, and arbitrary n-gons
            for (int32_t k = 1; k + 1 < poly.count; ++k) {
                part.indices.push_back(baseVert);
                part.indices.push_back(baseVert + static_cast<uint32_t>(k));
                part.indices.push_back(baseVert + static_cast<uint32_t>(k + 1));
            }
        }

        // Finalize parts & build LODs
        for (auto& kv : partsByMatSlot) {
            MeshPart& p = kv.second;
            if (p.indices.empty()) continue;
            LodGenerator::generateLods(p);
            res.asset.localBounds.expand(p.localBounds.minPt);
            res.asset.localBounds.expand(p.localBounds.maxPt);
            res.asset.totalVertices += p.vertices.size();
            res.asset.totalTriangles += p.indices.size() / 3;
            res.asset.parts.push_back(std::move(p));
        }
    }

    if (res.asset.parts.empty()) {
        res.error = "No renderable mesh objects found in .blend file (procedural Geometry Nodes or curve-only scenes require mesh conversion in Blender)";
        return res;
    }

    res.ok = true;
    return res;
}

LoadModelResult BlendSceneLoader::loadFromBuffer(const uint8_t* data, size_t size,
                                                 const std::string& displayName,
                                                 int maxTextureSize) {
    // Write to temporary memory path via BlendDecompressor directly
    LoadModelResult res;
    auto dec = BlendDecompressor::decompressBuffer(data, size);
    if (!dec.ok) {
        res.error = dec.error;
        return res;
    }
    // Reuse same file loader via temp file or refactor — simplest zero-dup: keep buffer loader clean
    // (In Android we copy SAF content:// URI to app cache file and call loadFromFile for streaming safety!)
    res.error = "Use loadFromFile with cached path for memory safety";
    (void)displayName;
    (void)maxTextureSize;
    return res;
}

} // namespace blendcraft
