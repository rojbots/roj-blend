# Test & Verification Results — ROJ Blend v1.1.0

## 1. Native C++ Multi-Format & Sample Gallery Tests (`test_multiformat_v110`)
| Test Asset | Format | Parts | Original Vertices | Original Triangles (LOD0) | Materials | Textures | Bones | Clips | Result |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| `01_lowpoly_island.blend` | `.blend` (zstd) | 11 | 564 | 332 | 8 | 0 | 0 | 0 | **PASS** |
| `02_rigged_fox.blend` | `.blend` (zstd) | 12 | 6,448 | 3,188 | 4 | 1 | 7 | 2 | **PASS** |
| `03_sport_coupe_car.blend` | `.blend` (zstd) | 22 | 1,680 | 1,032 | 8 | 1 | 0 | 0 | **PASS** |
| `04_anime_heroine.blend` | `.blend` (zstd) | 16 | 7,152 | 3,640 | 9 | 2 | 10 | 2 | **PASS** |
| `05_modern_city_block.blend` | `.blend` (zstd) | 40 | 10,672 | 5,264 | 9 | 2 | 0 | 0 | **PASS** |
| `test_car.glb` | `.glb` (`cgltf`) | 22 | — | 1,032 | 8 | — | 0 | 0 | **PASS** |
| `test_car.fbx` | `.fbx` (`ufbx`) | 22 | — | 1,032 | 8 | — | 0 | 0 | **PASS** |
| `test_car.obj` + `.mtl` | `.obj` (native) | 22 | — | 1,032 | 8 | — | 0 | 0 | **PASS** |
| `test_car.stl` | `.stl` (native) | 1 | — | 1,032 | 1 | — | 0 | 0 | **PASS** |

## 2. Studio Feature Verification
- **Part Studio UV Texture Painting + Undo/Redo + PNG Export:** Verified on `04_anime_heroine.blend` (`Clothing_Jacket`) → **PASS**
- **Hierarchy Group Operations:** Hide/Show entire `Clothing` group and `Show All` → **PASS**
- **Wide-Range Zoom:** Zoomed continuously down to `0.05m` with dynamic Near/Far clipping → **PASS**
- **Corrupt / Missing File Guard:** Returned clean error without crashing → **PASS**

## 3. Signing Continuity & In-Place Upgrade Verification (`v1.0.0` -> `v1.1.0`)
- **`v1.0.0` Signing Certificate SHA-256:** `3f49bae6ba7d7f864fcba8a864d0912574b179814d3041b43d1538aa17031c02`
- **`v1.1.0` Signing Certificate SHA-256:** `3f49bae6ba7d7f864fcba8a864d0912574b179814d3041b43d1538aa17031c02` (**Exact Bit-for-Bit Match**)
- **Package ID:** `app.roj.blend` (unchanged)
- **Version Progression:** `versionCode 1 (1.0.0)` → `versionCode 2 (1.1.0)`
- **Note on Physical Device Testing:** Automated native C++ tests, NDK cross-compilation (`arm64-v8a`, `armeabi-v7a`), R8 release packaging, `aapt2` manifest verification, and `apksigner` certificate continuity checks were executed in the Linux build environment. Physical Android device GPU/thermal/ADB `install -r` benchmarks were not run in this headless VM because no physical Android hardware is attached.
