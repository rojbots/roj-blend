#include "BlendDecompressor.h"

#include <cstring>
#include <fstream>
#include <zlib.h>
#include <zstd.h>

namespace blendcraft {

static bool isZstdMagic(const uint8_t* data, size_t size) {
    return size >= 4 && data[0] == 0x28 && data[1] == 0xB5 && data[2] == 0x2F && data[3] == 0xFD;
}

static bool isGzipMagic(const uint8_t* data, size_t size) {
    return size >= 2 && data[0] == 0x1F && data[1] == 0x8B;
}

static bool isRawBlendMagic(const uint8_t* data, size_t size) {
    return size >= 7 && std::memcmp(data, "BLENDER", 7) == 0;
}

static DecompressResult decompressZstd(const uint8_t* input, size_t inputSize) {
    DecompressResult res;
    res.compressionType = "zstd";

    ZSTD_DStream* dstream = ZSTD_createDStream();
    if (!dstream) {
        res.error = "Failed to allocate ZSTD_DStream";
        return res;
    }
    ZSTD_initDStream(dstream);

    ZSTD_inBuffer inBuf{input, inputSize, 0};
    const size_t chunkSize = ZSTD_DStreamOutSize();
    std::vector<uint8_t> outChunk(chunkSize);

    // Multi-frame loop (Blender writes seekable multi-frame zstd streams)
    while (inBuf.pos < inBuf.size) {
        ZSTD_outBuffer outBuf{outChunk.data(), outChunk.size(), 0};
        size_t ret = ZSTD_decompressStream(dstream, &outBuf, &inBuf);
        if (ZSTD_isError(ret)) {
            res.error = std::string("Zstd decompression error: ") + ZSTD_getErrorName(ret);
            ZSTD_freeDStream(dstream);
            return res;
        }
        if (outBuf.pos > 0) {
            if (res.data.size() + outBuf.pos > BlendDecompressor::kMaxDecompressedBytes) {
                res.error = "Decompressed .blend exceeds 512 MB safety limit";
                ZSTD_freeDStream(dstream);
                return res;
            }
            res.data.insert(res.data.end(), outChunk.begin(), outChunk.begin() + outBuf.pos);
        }
    }

    ZSTD_freeDStream(dstream);
    if (!isRawBlendMagic(res.data.data(), res.data.size())) {
        res.error = "Decompressed Zstd stream does not contain a valid BLENDER header";
        return res;
    }
    res.ok = true;
    return res;
}

static DecompressResult decompressGzip(const uint8_t* input, size_t inputSize) {
    DecompressResult res;
    res.compressionType = "gzip";

    z_stream strm{};
    strm.next_in = const_cast<Bytef*>(reinterpret_cast<const Bytef*>(input));
    strm.avail_in = static_cast<uInt>(inputSize);

    if (inflateInit2(&strm, 16 + MAX_WBITS) != Z_OK) {
        res.error = "Failed to initialize zlib gzip decompressor";
        return res;
    }

    std::vector<uint8_t> outChunk(128 * 1024);
    int ret = Z_OK;
    while (ret != Z_STREAM_END) {
        strm.next_out = outChunk.data();
        strm.avail_out = static_cast<uInt>(outChunk.size());
        ret = inflate(&strm, Z_NO_FLUSH);
        if (ret != Z_OK && ret != Z_STREAM_END) {
            res.error = "Gzip decompression failed (corrupt .blend stream)";
            inflateEnd(&strm);
            return res;
        }
        size_t have = outChunk.size() - strm.avail_out;
        if (res.data.size() + have > BlendDecompressor::kMaxDecompressedBytes) {
            res.error = "Decompressed .blend exceeds 512 MB safety limit";
            inflateEnd(&strm);
            return res;
        }
        res.data.insert(res.data.end(), outChunk.begin(), outChunk.begin() + have);
    }

    inflateEnd(&strm);
    if (!isRawBlendMagic(res.data.data(), res.data.size())) {
        res.error = "Decompressed Gzip stream does not contain a valid BLENDER header";
        return res;
    }
    res.ok = true;
    return res;
}

DecompressResult BlendDecompressor::decompressBuffer(const uint8_t* input, size_t inputSize) {
    DecompressResult res;
    if (!input || inputSize < 12) {
        res.error = "File too small to be a valid .blend file";
        return res;
    }
    if (isRawBlendMagic(input, inputSize)) {
        res.ok = true;
        res.compressionType = "raw";
        res.data.assign(input, input + inputSize);
        return res;
    }
    if (isZstdMagic(input, inputSize)) {
        return decompressZstd(input, inputSize);
    }
    if (isGzipMagic(input, inputSize)) {
        return decompressGzip(input, inputSize);
    }
    res.error = "Unrecognized file header: not a valid raw, gzip, or zstd .blend file";
    return res;
}

DecompressResult BlendDecompressor::decompressFile(const std::string& filePath) {
    DecompressResult res;
    std::ifstream ifs(filePath, std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) {
        res.error = "Cannot open file: " + filePath;
        return res;
    }
    std::streamsize sz = ifs.tellg();
    if (sz <= 0) {
        res.error = "Empty file: " + filePath;
        return res;
    }
    ifs.seekg(0, std::ios::beg);
    std::vector<uint8_t> raw(static_cast<size_t>(sz));
    if (!ifs.read(reinterpret_cast<char*>(raw.data()), sz)) {
        res.error = "Failed reading file: " + filePath;
        return res;
    }
    return decompressBuffer(raw.data(), raw.size());
}

} // namespace blendcraft
