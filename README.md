<div align="center">

# ROJ Blend

**Native Android 3D Viewer & Interactive Scene Studio for Blender (`.blend`) & Multi-Format 3D Assets**

[![Release](https://img.shields.io/badge/Release-v1.1.0-F97316?style=for-the-badge)](https://github.com/rojbots/roj-blend/releases/tag/v1.1.0)
[![Platform](https://img.shields.io/badge/Android-8.0%2B%20(ARM64%20%7C%20ARMv7)-0EA5E9?style=for-the-badge)](https://github.com/rojbots/roj-blend/releases/latest)
[![License](https://img.shields.io/badge/License-MIT-22C55E?style=for-the-badge)](LICENSE)

<br />

<img src="docs/media/banner.jpg" alt="ROJ Blend — Native 3D Studio for Android" width="100%" />

</div>

---

## Overview

**ROJ Blend** (`app.roj.blend`) is a native Android 3D viewer and interactive scene studio built with a **C++17 NDK core** and **Jetpack Compose (Material 3)**. It reads native **Blender (`.blend`)** files directly on the device via a clean-room SDNA binary parser—alongside **GLB, glTF 2.0, FBX, OBJ+MTL, and STL**—with touch-first scene composition, non-destructive part editing, live UV texture painting, skeletal animation, and adaptive mobile rendering.

**[Download ROJ Blend v1.1.0 APK](https://github.com/rojbots/roj-blend/releases/tag/v1.1.0)** · Installs directly over `v1.0.0` without uninstalling or losing user data.

---

## Showcase

<p align="center">
  <img src="docs/media/mobile-viewport.jpg" alt="ROJ Blend Mobile 3D Viewport" width="49%" />
  <img src="docs/media/rigging-materials.jpg" alt="ROJ Blend Armature Rigging & PBR Materials" width="49%" />
</p>

---

## Key Features (v1.1.0)

### 1. Native `.blend` & Multi-Format Compatibility
- **Native `.blend` (Primary):** Clean-room C++17 SDNA (`DNA1`) parser supporting Blender 2.8x–5.x, Zstandard (`zstd`), GZip, and raw files, modern `CustomData` & legacy mesh layouts, `Principled BSDF` PBR sockets, packed & external images, Armature hierarchies, vertex weights, and classic + Blender 4.4+/5.0 Slotted Actions (`ActionChannelBag`).
- **Multi-Format Support:** Native C/C++ loaders for **`.glb`**, **`.gltf`** (`cgltf`), **`.fbx`** (`ufbx`), **`.obj` + `.mtl`**, and **`.stl`** (Binary & ASCII).
- **External Textures & Safe ZIP Import:** Prompts to attach an external texture ZIP archive (e.g., `Textures_*.zip`) during import with Zip-Slip & zip-bomb protection and automatic PBR map matching (`Base Color`, `Normal`, `Roughness`, `Metallic`, `AO`, `Emissive`, `Alpha`).

### 2. High-Fidelity Quality & Mobile PBR Engine
- **100% Original LOD0 Geometry:** Never decimates LOD0 during import; computes area-weighted smooth vertex normals and UV tangents for crisp **Tangent-Space Normal Mapping**.
- **Texture Quality Tiers:** `Auto`, `1K`, `2K`, `4K`, and `Original` with bilinear downsampling and mipmaps.
- **OpenGL ES 3.0 PBR + PCF Shadows:** Cook-Torrance GGX shading, 3x3 PCF soft shadows, GPU skeletal skinning (up to 64 bones), alpha transparency pass, ACES Filmic tone mapping, dynamic resolution FBO, frustum culling, and runtime Vulkan 1.1+ capability probe.

### 3. Touch-First Camera, Zoom & Scene Studio
- **Wide-Range Zoom (`0.05m – 400m`):** Dynamic Near/Far clip planes prevent near-plane clipping during extreme close-ups of faces, eyes, or clothing details, plus dedicated `+` / `-` zoom buttons and Double-Tap to Focus.
- **Smart Orbit & Transform Modes:** Turntable / Trackball orbit, Scene / Selected / Custom pivot, configurable inertia, and conflict-free modes (`Orbit`, `Move XZ`, `Height Y`, `Rotate`, `Scale`).
- **Multi-Model Composition & `.rojscene` Persistence:** Combine multiple models in one scene, duplicate/hide/delete independently, save & restore `.rojscene` projects with Auto-Save, and manage an independent **Local Asset Library**.

### 4. Hierarchy Explorer, Part Studio & UV Texture Painting
- **Collapsible Hierarchy Tree:** Groups parts automatically (`Head`, `Hair`, `Clothing`, `Accessories`, `Body`, `Wheels`, `Exterior`, `Buildings`, `Terrain`, `Nature`) with instant search, visibility filters, Isolate, and group hide/show.
- **Part Studio:** Dedicated editor for any selected part with RGB/HEX Color Picker, PBR material controls, and live **UV Texture Painting** (Brush, Eraser, Size, Opacity, Hardness, Undo/Redo, Reset) operating non-destructively on an editable texture copy.

### 5. Animation Studio, Environment Studio & 10 Languages
- **Animation Studio:** Animation clip switcher, Play/Pause/Restart, Loop toggle, Timeline scrubber, speed control, Simple (Main Limbs) vs Advanced (Full Skeleton) bone pose controls, and Reset Pose.
- **Environment Studio:** 7 instant presets (`Studio`, `Outdoor`, `Sunset`, `Night`, `Soft Light`, `Dramatic`, `Neutral`) plus Light Intensity, Azimuth, Elevation, Exposure, and Floor Grid toggle.
- **Settings & 10 Languages:** Simple & Advanced settings modes, **4GB–10GB target memory budget** safely bounded by Android physical RAM, built-in **GitHub Releases In-App Updater** (with SHA-256 & signing certificate verification), and full localization for **English, العربية (RTL), Español, Français, Deutsch, Português, Русский, 简体中文, 日本語, Türkçe**.

---

## Sample Gallery (5 Progressive Models Included)

| # | Sample File | Tier | Highlights | License |
| :-: | :--- | :--- | :--- | :--- |
| 1 | `01_lowpoly_island.blend` | Simple | Tropical island, lighthouse, palm tree & translucent sea (332 Δ) | MIT (Original ROJ) |
| 2 | `02_rigged_fox.blend` | Medium | 7-bone rigged fox, packed texture, `Fox_Trot` & `Fox_Alert` clips (3,188 Δ) | MIT (Original ROJ) |
| 3 | `03_sport_coupe_car.blend` | High | Sport coupe with metallic paint, tinted glass, 22 toggleable parts (1,032 Δ) | MIT (Original ROJ) |
| 4 | `04_anime_heroine.blend` | Detailed | 10-bone rigged anime character, clothing hierarchy & UV paintable (3,640 Δ) | MIT (Original ROJ) |
| 5 | `05_modern_city_block.blend` | Ultra | 40-part modern city district with glass towers, plaza & fountain (5,264 Δ) | MIT (Original ROJ) |

---

## Build from Source

Requires **JDK 17**, **Android SDK 34**, **Android NDK 26.3.11579264**, and **CMake 3.22.1**:

```bash
git clone https://github.com/rojbots/roj-blend.git
cd roj-blend
gradle assembleRelease
```

---

## Documentation

- [Format Compatibility Matrix](docs/FORMAT_COMPATIBILITY.md)
- [Changelog](docs/CHANGELOG.md)
- [Test Results](docs/TEST_RESULTS.md)
- [Third-Party Notices & Licenses](NOTICE)
