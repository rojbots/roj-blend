# Changelog

All notable changes to **ROJ Blend** (`app.roj.blend`) are documented here.

## [1.1.0] — 2026-11-30
### Added
- **In-Place Upgrade Continuity & In-App Updater:** Locked persistent release signing key matching `v1.0.0` SHA-256 (`3f49bae6ba7d7f864fcba8a864d0912574b179814d3041b43d1538aa17031c02`) in GitHub Actions Secrets, and added GitHub Releases in-app update checker with SHA-256 & signing certificate verification.
- **Multi-Format 3D Support:** Native C/C++ loaders for `.glb`, `.gltf` (`cgltf`), `.fbx` (`ufbx`), `.obj` + `.mtl`, and `.stl` alongside enhanced `.blend` (including Blender 4.4+/5.0 Slotted `ActionChannelBag` support).
- **External Textures & Safe ZIP Import:** Prompt to attach external texture ZIP archives during import with Zip-Slip / zip-bomb protection and automatic PBR map binding (`Base Color`, `Normal`, `Roughness`, `Metallic`, `AO`, `Emissive`, `Alpha`).
- **Part Studio & Live UV Texture Painting:** Non-destructive RGB/HEX Color Editor, PBR material controls, and live UV Texture Painting (Brush, Eraser, Size, Opacity, Hardness, Undo/Redo, Reset) onto editable texture copies.
- **Hierarchy Explorer:** Collapsible part groups (`Head`, `Hair`, `Clothing`, `Accessories`, `Body`, `Wheels`, `Exterior`, `Buildings`, `Terrain`, `Nature`), live search, visibility filters, Isolate, and group hide/show.
- **Wide-Range Zoom & Smart Orbit:** Expanded zoom range (`0.05m – 400m`) with dynamic Near/Far clipping, Double-Tap to Focus, Zoom `+`/`-` buttons, Turntable/Trackball orbit, and dedicated `Orbit / Move XZ / Height Y / Rotate / Scale` modes.
- **Animation Studio Upgrades:** Timeline scrubbing, Loop toggle, Simple (Main Limbs) vs Advanced (Full Skeleton) bone pose modes, and bone search.
- **Environment Studio:** 7 presets (`Studio`, `Outdoor`, `Sunset`, `Night`, `Soft Light`, `Dramatic`, `Neutral`) plus Intensity, Azimuth, Elevation, Exposure, and Grid toggle.
- **Project Persistence & Asset Library:** `.rojscene` save/restore with Auto-Save and persistent Local Asset Library independent of active scenes.
- **5 New Progressive Sample Models:** Low-Poly Island, Rigged Fox, Sport Coupe Car, Detailed Anime Heroine (UV paintable), and Modern City District.
- **Simple/Advanced Settings & 10 Languages:** Simple & Advanced modes, 4GB–10GB target memory budget safely bounded by Android RAM, and full localization for EN, AR (RTL), ES, FR, DE, PT, RU, ZH, JA, TR.

### Fixed
- **Model Rendering Quality:** Replaced flat per-face normals with area-weighted smooth normals + UV tangents for Tangent-Space Normal Mapping; preserved 100% original LOD0 geometry; added `Original / 4K / 2K / 1K / Auto` texture tiers with bilinear downsampling and Disable LOD toggle.

## [1.0.0] — 2026-11-30
- Initial public release of **ROJ Blend** with native C++17 SDNA `.blend` parser (Zstd/GZip/Raw), OpenGL ES 3.0 PBR renderer, multi-model scene composition, touch controls, Armature playback, and adaptive quality.
