cmake_minimum_required(VERSION 3.22.1)
project(blendcraft LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Compile minimal Zstandard decompressor directly from bundled zstd 1.5.6 sources
set(ZSTD_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/zstd)
file(GLOB ZSTD_COMMON_SRCS "${ZSTD_DIR}/common/*.c")
file(GLOB ZSTD_DECOMP_SRCS "${ZSTD_DIR}/decompress/*.c")

add_library(zstd_decompress STATIC
    ${ZSTD_COMMON_SRCS}
    ${ZSTD_DECOMP_SRCS}
)
target_include_directories(zstd_decompress PUBLIC ${ZSTD_DIR} ${ZSTD_DIR}/common)
target_compile_definitions(zstd_decompress PRIVATE ZSTD_DISABLE_ASM=1)

add_library(blendcraft SHARED
    blend/BlendDecompressor.cpp
    blend/SdnaSchema.cpp
    blend/BlendFile.cpp
    blend/BlendSceneLoader.cpp
    scene/AnimationSystem.cpp
    scene/SceneManager.cpp
    perf/LodGenerator.cpp
    perf/AdaptiveQuality.cpp
    render/VulkanProbe.cpp
    render/RenderEngine.cpp
    jni/BlendCraftJni.cpp
)

target_include_directories(blendcraft PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${ZSTD_DIR}
)

target_link_libraries(blendcraft
    zstd_decompress
    z
    GLESv3
    EGL
    android
    log
    dl
)
