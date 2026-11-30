# Format Compatibility Matrix — ROJ Blend v1.1.0

| Format | Priority | Parser / Engine | Meshes & Smooth Normals | PBR Materials | Embedded Textures | External Textures / ZIP | Armature & Skinning | Animation Clips | Known Limitations |
| :--- | :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| **`.blend`** | Primary | Clean-room C++17 SDNA (`DNA1`) + `zstd` 1.5.6 + `zlib` | Yes | Yes (`Principled BSDF`) | Yes (`PackedFile`) | Yes (Relink + ZIP) | Yes | Yes (Classic + 4.4+/5.0 Slotted) | Unapplied Modifiers, Curves, and procedural Geometry Nodes require `Apply Modifiers / Convert to Mesh` in Blender. Cycles/EEVEE procedural shader graphs are mapped to mobile PBR. |
| **`.glb`** | High | `cgltf` (MIT) | Yes | Yes (Metallic-Roughness + Normal/AO/Emissive) | Yes | Yes (ZIP auto-bind) | Yes | Yes | KHR_draco_mesh_compression is not yet decoded in v1.1.0. |
| **`.gltf`** | High | `cgltf` (MIT) | Yes | Yes | Yes (Data URI) | Yes (`.bin` + ZIP) | Yes | Yes | External `.bin` buffers must reside beside the `.gltf` or in the attached ZIP. |
| **`.fbx`** | High | `ufbx` (MIT / Unlicense) | Yes (Binary & ASCII) | Yes (PBR & Phong) | Yes | Yes (Relink + ZIP) | Yes (Bone Hierarchy) | Partial (Bind Pose + Manual Bone Pose) | Complex FBX constraint rigs and NURBS surfaces require mesh bake. |
| **`.obj` + `.mtl`** | High | Native C++17 | Yes | Yes (`.mtl` PBR & Diffuse) | N/A | Yes (`.mtl` + ZIP) | No (Format limit) | No (Format limit) | Standard OBJ format does not store skeletons or animations. |
| **`.stl`** | Core | Native C++17 | Yes (Binary & ASCII) | Default Clay / Editable | N/A | N/A | No (Format limit) | No (Format limit) | STL stores geometry triangles only; materials can be customized inside ROJ Blend. |
