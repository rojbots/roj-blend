<p align="center">
  <img src="https://raw.githubusercontent.com/rojbots/roj-blend/main/docs/media/banner.jpg" alt="ROJ Blend v1.1.0" width="100%" />
</p>

## ROJ Blend v1.1.0

**ROJ Blend v1.1.0** is a major feature and quality upgrade for Android (`app.roj.blend`), signed with the **exact same certificate** as `v1.0.0` so existing users can install it **directly on top of v1.0.0** without uninstalling or losing settings, library models, or saved projects.

---

### What's New in v1.1.0

- **In-Place Upgrade & In-App Updater:** Built-in GitHub Releases checker with SHA-256 & signing certificate verification before launching Android Package Installer.
- **Multi-Format 3D Support:** Native C/C++ loaders for **`.blend`** (enhanced with Blender 4.4+/5.0 Slotted Actions), **`.glb`**, **`.gltf`**, **`.fbx`**, **`.obj` + `.mtl`**, and **`.stl`**.
- **External Texture ZIP Import:** Attach external texture packs (`*.zip`) during import with Zip-Slip protection and automatic PBR map matching (`Albedo`, `Normal`, `Roughness`, `Metallic`, `AO`, `Emissive`, `Alpha`).
- **Major Visual Quality Fix:** Preserves 100% original LOD0 geometry, computes area-weighted smooth normals + UV tangents for Tangent-Space Normal Mapping, adds `Auto / 1K / 2K / 4K / Original` texture tiers, and lets you disable LOD.
- **Wide Zoom & Smart Camera:** Zoom from `0.05m` extreme close-ups up to `400m` with dynamic Near/Far clipping, Double-Tap to Focus, Zoom `+`/`-`, Turntable/Trackball orbit, and dedicated `Orbit / Move / Height / Rotate / Scale` modes.
- **Hierarchy Explorer & Part Studio:** Collapsible part groups, live search, visibility filters, Isolate, group toggles, RGB/HEX Color Editor, and live **UV Texture Painting** (Brush, Eraser, Undo/Redo, Reset).
- **Animation & Environment Studios:** Timeline scrubbing, Loop toggle, Simple/Advanced bone posing, and 7 Environment lighting presets with Exposure & Light Direction controls.
- **Project Persistence & Asset Library:** Save/restore `.rojscene` scenes with Auto-Save and manage a persistent Local Asset Library.
- **5 New Progressive Samples:** Low-Poly Island → Rigged Fox → Sport Coupe Car → Detailed Anime Heroine → Modern City District.
- **Simple/Advanced Settings & 10 Languages:** 4GB–10GB target cache budget (safely bounded by Android RAM) and full localization for English, العربية (RTL), Español, Français, Deutsch, Português, Русский, 简体中文, 日本語, and Türkçe.

---

### Upgrade & Installation

- **Upgrading from `v1.0.0`:** Simply download and install **`ROJ-Blend-v1.1.0.apk`** directly over your existing installation—all settings and data remain intact.
- **Signing Certificate SHA-256:** `3f49bae6ba7d7f864fcba8a864d0912574b179814d3041b43d1538aa17031c02` (identical to `v1.0.0`).
- **Requirements:** Android 8.0+ (`arm64-v8a` & `armeabi-v7a`).
