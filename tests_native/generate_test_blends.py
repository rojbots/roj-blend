import bpy
import math
import os
import sys

out_dir = sys.argv[-1]
os.makedirs(out_dir, exist_ok=True)


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def make_material(name, rgba, roughness=0.55, metallic=0.0, alpha=1.0, pack_checker=False):
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    mat.diffuse_color = (rgba[0], rgba[1], rgba[2], alpha)
    mat.roughness = roughness
    mat.metallic = metallic
    nt = mat.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    if bsdf:
        bsdf.inputs["Base Color"].default_value = (rgba[0], rgba[1], rgba[2], 1.0)
        bsdf.inputs["Roughness"].default_value = roughness
        bsdf.inputs["Metallic"].default_value = metallic
        bsdf.inputs["Alpha"].default_value = alpha
        if pack_checker:
            img = bpy.data.images.new(name + "_Tex", width=64, height=64)
            pixels = [0.0] * (64 * 64 * 4)
            for y in range(64):
                for x in range(64):
                    c = 1.0 if ((x // 8 + y // 8) % 2 == 0) else 0.72
                    idx = (y * 64 + x) * 4
                    pixels[idx] = rgba[0] * c
                    pixels[idx + 1] = rgba[1] * c
                    pixels[idx + 2] = rgba[2] * c
                    pixels[idx + 3] = 1.0
            img.pixels = pixels
            img.file_format = 'PNG'
            img.pack()
            tex_node = nt.nodes.new("ShaderNodeTexImage")
            tex_node.image = img
            nt.links.new(tex_node.outputs["Color"], bsdf.inputs["Base Color"])
    return mat


def assign_mat(obj, mat):
    if len(obj.data.materials) == 0:
        obj.data.materials.append(mat)
    else:
        obj.data.materials[0] = mat


def add_box(name, loc, scale, mat):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=loc)
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = scale
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    assign_mat(obj, mat)
    return obj


def add_cylinder(name, loc, radius, depth, mat, verts=16):
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=radius, depth=depth, location=loc)
    obj = bpy.context.active_object
    obj.name = name
    assign_mat(obj, mat)
    return obj


def add_cone(name, loc, r1, r2, depth, mat, verts=16):
    bpy.ops.mesh.primitive_cone_add(vertices=verts, radius1=r1, radius2=r2, depth=depth, location=loc)
    obj = bpy.context.active_object
    obj.name = name
    assign_mat(obj, mat)
    return obj


def add_sphere(name, loc, radius, mat, segs=16, rings=10):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=segs, ring_count=rings, radius=radius, location=loc)
    obj = bpy.context.active_object
    obj.name = name
    assign_mat(obj, mat)
    return obj


def bind_vertices_to_bone(obj, bone_name):
    vg = obj.vertex_groups.new(name=bone_name)
    all_verts = [v.index for v in obj.data.vertices]
    vg.add(all_verts, 1.0, 'REPLACE')


# ============================================================
# 1. forest_scene.blend (Zstd compressed, multi-object, packed PNG texture + transparent water)
# ============================================================
clear_scene()
mat_grass = make_material("Forest_Grass", (0.18, 0.48, 0.16), roughness=0.85, pack_checker=True)
mat_bark = make_material("Pine_Bark", (0.36, 0.22, 0.12), roughness=0.90)
mat_leaves = make_material("Pine_Foliage", (0.10, 0.36, 0.14), roughness=0.75)
mat_rock = make_material("Granite_Rock", (0.45, 0.47, 0.49), roughness=0.82)
mat_water = make_material("Forest_Stream", (0.12, 0.55, 0.78), roughness=0.12, metallic=0.1, alpha=0.62)

# Terrain ground
bpy.ops.mesh.primitive_grid_add(x_subdivisions=18, y_subdivisions=18, size=14.0, location=(0, 0, 0))
ground = bpy.context.active_object
ground.name = "Forest_Ground"
for v in ground.data.vertices:
    dist = math.hypot(v.co.x, v.co.y)
    v.co.z = 0.22 * math.sin(v.co.x * 0.6) * math.cos(v.co.y * 0.6) + (0.35 if dist > 5.0 else 0.0)
assign_mat(ground, mat_grass)

# Stream water plane (semi-transparent)
add_box("Stream_Water", (0.0, -2.5, 0.05), (12.0, 2.2, 0.08), mat_water)

# Pine trees around perimeter
tree_coords = [(-4.2, 3.5), (-3.0, -4.0), (4.0, 3.2), (4.5, -3.5), (-5.2, 0.2), (5.0, 0.4)]
for idx, (tx, ty) in enumerate(tree_coords):
    add_cylinder(f"Tree_Trunk_{idx+1}", (tx, ty, 1.1), 0.22, 2.2, mat_bark, verts=12)
    add_cone(f"Tree_CrownLow_{idx+1}", (tx, ty, 2.4), 1.25, 0.15, 1.8, mat_leaves, verts=14)
    add_cone(f"Tree_CrownTop_{idx+1}", (tx, ty, 3.4), 0.85, 0.05, 1.5, mat_leaves, verts=14)

# Rocks
for idx, (rx, ry, rs) in enumerate([(-2.2, 1.8, 0.55), (2.5, -1.6, 0.7), (1.8, 3.0, 0.45)]):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=rs, location=(rx, ry, rs * 0.55))
    r = bpy.context.active_object
    r.name = f"Forest_Rock_{idx+1}"
    r.scale = (1.2, 0.9, 0.7)
    bpy.ops.object.transform_apply(scale=True)
    assign_mat(r, mat_rock)

bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "forest_scene.blend"), compress=True)


# ============================================================
# 2. lion_rigged.blend (Zstd compressed, Rigged Armature + 2 Animation Clips!)
# ============================================================
clear_scene()
mat_fur = make_material("Lion_Fur", (0.82, 0.62, 0.28), roughness=0.72)
mat_mane = make_material("Lion_Mane", (0.42, 0.22, 0.08), roughness=0.88)
mat_nose = make_material("Lion_Nose", (0.12, 0.09, 0.08), roughness=0.35)

# Create Armature
bpy.ops.object.armature_add(enter_editmode=True, location=(0, 0, 0))
arm_obj = bpy.context.active_object
arm_obj.name = "Lion_Armature"
arm = arm_obj.data
arm.name = "Lion_Skeleton"
eb = arm.edit_bones
eb.remove(eb[0])

def add_bone(name, head, tail, parent=None):
    b = eb.new(name)
    b.head = head
    b.tail = tail
    if parent:
        b.parent = parent
    return b

b_root = add_bone("Root", (0, 0, 0.9), (0, 0.4, 0.9))
b_head = add_bone("Head", (0, 0.7, 1.05), (0, 1.25, 1.15), b_root)
b_fl = add_bone("FrontLeg_L", (-0.32, 0.45, 0.85), (-0.32, 0.45, 0.05), b_root)
b_fr = add_bone("FrontLeg_R", (0.32, 0.45, 0.85), (0.32, 0.45, 0.05), b_root)
b_bl = add_bone("BackLeg_L", (-0.32, -0.55, 0.85), (-0.32, -0.55, 0.05), b_root)
b_br = add_bone("BackLeg_R", (0.32, -0.55, 0.85), (0.32, -0.55, 0.05), b_root)
b_tail = add_bone("Tail", (0, -0.75, 0.95), (0, -1.55, 0.75), b_root)
bpy.ops.object.mode_set(mode='OBJECT')

# Mesh parts bound to bones
body = add_box("Lion_Body", (0, -0.05, 0.95), (0.78, 1.45, 0.65), mat_fur)
bind_vertices_to_bone(body, "Root")
mane = add_sphere("Lion_Mane", (0, 0.68, 1.05), 0.52, mat_mane, segs=18, rings=12)
bind_vertices_to_bone(mane, "Head")
head = add_sphere("Lion_Head", (0, 0.95, 1.08), 0.34, mat_fur, segs=16, rings=10)
bind_vertices_to_bone(head, "Head")
snout = add_box("Lion_Snout", (0, 1.24, 1.00), (0.24, 0.24, 0.20), mat_nose)
bind_vertices_to_bone(snout, "Head")
fl = add_cylinder("Lion_FrontLeg_L", (-0.32, 0.45, 0.45), 0.14, 0.9, mat_fur, verts=12)
bind_vertices_to_bone(fl, "FrontLeg_L")
fr = add_cylinder("Lion_FrontLeg_R", (0.32, 0.45, 0.45), 0.14, 0.9, mat_fur, verts=12)
bind_vertices_to_bone(fr, "FrontLeg_R")
bl = add_cylinder("Lion_BackLeg_L", (-0.32, -0.55, 0.45), 0.15, 0.9, mat_fur, verts=12)
bind_vertices_to_bone(bl, "BackLeg_L")
br = add_cylinder("Lion_BackLeg_R", (0.32, -0.55, 0.45), 0.15, 0.9, mat_fur, verts=12)
bind_vertices_to_bone(br, "BackLeg_R")
tail = add_box("Lion_Tail", (0, -1.15, 0.85), (0.10, 0.85, 0.10), mat_mane)
bind_vertices_to_bone(tail, "Tail")

# Create Walk Action
walk_action = bpy.data.actions.new(name="Lion_Walk")
arm_obj.animation_data_create()
arm_obj.animation_data.action = walk_action
for pb in arm_obj.pose.bones:
    pb.rotation_mode = 'XYZ'

for f, ang in [(1, 0.0), (15, 0.42), (30, 0.0), (45, -0.42), (60, 0.0)]:
    arm_obj.pose.bones["FrontLeg_L"].rotation_euler = (ang, 0, 0)
    arm_obj.pose.bones["FrontLeg_L"].keyframe_insert(data_path="rotation_euler", frame=f)
    arm_obj.pose.bones["FrontLeg_R"].rotation_euler = (-ang, 0, 0)
    arm_obj.pose.bones["FrontLeg_R"].keyframe_insert(data_path="rotation_euler", frame=f)
    arm_obj.pose.bones["BackLeg_L"].rotation_euler = (-ang, 0, 0)
    arm_obj.pose.bones["BackLeg_L"].keyframe_insert(data_path="rotation_euler", frame=f)
    arm_obj.pose.bones["BackLeg_R"].rotation_euler = (ang, 0, 0)
    arm_obj.pose.bones["BackLeg_R"].keyframe_insert(data_path="rotation_euler", frame=f)
    arm_obj.pose.bones["Tail"].rotation_euler = (0, 0, ang * 0.6)
    arm_obj.pose.bones["Tail"].keyframe_insert(data_path="rotation_euler", frame=f)

# Create Roar Action
roar_action = bpy.data.actions.new(name="Lion_Roar")
roar_action.use_fake_user = True
arm_obj.animation_data.action = roar_action
for f, ang in [(1, 0.0), (18, -0.45), (36, -0.35), (54, 0.0)]:
    arm_obj.pose.bones["Head"].rotation_euler = (ang, 0, 0)
    arm_obj.pose.bones["Head"].keyframe_insert(data_path="rotation_euler", frame=f)
    arm_obj.pose.bones["Root"].rotation_euler = (ang * 0.25, 0, 0)
    arm_obj.pose.bones["Root"].keyframe_insert(data_path="rotation_euler", frame=f)

arm_obj.animation_data.action = walk_action
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "lion_rigged.blend"), compress=True)


# ============================================================
# 3. giraffe_rigged.blend (Uncompressed raw .blend, Rigged Armature + Graze Action)
# ============================================================
clear_scene()
mat_giraffe = make_material("Giraffe_Spots", (0.90, 0.72, 0.24), roughness=0.68, pack_checker=True)
mat_hoof = make_material("Giraffe_Hoof", (0.25, 0.16, 0.10), roughness=0.55)

bpy.ops.object.armature_add(enter_editmode=True, location=(0, 0, 0))
arm_obj = bpy.context.active_object
arm_obj.name = "Giraffe_Armature"
eb = arm_obj.data.edit_bones
eb.remove(eb[0])
g_root = add_bone("Body", (0, 0, 1.55), (0, 0.5, 1.55))
g_neck = add_bone("Neck", (0, 0.55, 1.75), (0, 0.85, 3.45), g_root)
g_head = add_bone("Head", (0, 0.85, 3.45), (0, 1.35, 3.55), g_neck)
g_leg_f = add_bone("FrontLegs", (0, 0.45, 1.45), (0, 0.45, 0.05), g_root)
g_leg_b = add_bone("BackLegs", (0, -0.55, 1.45), (0, -0.55, 0.05), g_root)
bpy.ops.object.mode_set(mode='OBJECT')

gb = add_box("Giraffe_Body", (0, 0, 1.6), (0.68, 1.35, 0.62), mat_giraffe)
bind_vertices_to_bone(gb, "Body")
gn = add_cylinder("Giraffe_Neck", (0, 0.68, 2.6), 0.18, 1.85, mat_giraffe, verts=14)
bind_vertices_to_bone(gn, "Neck")
gh = add_box("Giraffe_Head", (0, 1.02, 3.52), (0.28, 0.55, 0.26), mat_giraffe)
bind_vertices_to_bone(gh, "Head")
for name, x, y, bname in [("Leg_FL", -0.24, 0.45, "FrontLegs"), ("Leg_FR", 0.24, 0.45, "FrontLegs"),
                          ("Leg_BL", -0.24, -0.55, "BackLegs"), ("Leg_BR", 0.24, -0.55, "BackLegs")]:
    leg = add_cylinder(f"Giraffe_{name}", (x, y, 0.78), 0.10, 1.56, mat_hoof, verts=10)
    bind_vertices_to_bone(leg, bname)

graze = bpy.data.actions.new(name="Giraffe_Graze")
arm_obj.animation_data_create()
arm_obj.animation_data.action = graze
for pb in arm_obj.pose.bones:
    pb.rotation_mode = 'XYZ'
for f, ang in [(1, 0.0), (25, 0.55), (50, 0.0)]:
    arm_obj.pose.bones["Neck"].rotation_euler = (ang, 0, 0)
    arm_obj.pose.bones["Neck"].keyframe_insert(data_path="rotation_euler", frame=f)
    arm_obj.pose.bones["Head"].rotation_euler = (-ang * 0.4, 0, 0)
    arm_obj.pose.bones["Head"].keyframe_insert(data_path="rotation_euler", frame=f)

bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "giraffe_rigged.blend"), compress=False)


# ============================================================
# 4. explorer_character.blend (Rigged Character with Toggleable Coat & Hat Clothing Parts!)
# ============================================================
clear_scene()
mat_skin = make_material("Character_Skin", (0.88, 0.70, 0.56), roughness=0.60)
mat_shirt = make_material("Character_Shirt", (0.20, 0.42, 0.68), roughness=0.72)
mat_coat = make_material("Explorer_Coat", (0.58, 0.34, 0.16), roughness=0.80)
mat_hat = make_material("Explorer_Hat", (0.34, 0.24, 0.14), roughness=0.78)
mat_pants = make_material("Character_Pants", (0.22, 0.24, 0.28), roughness=0.75)

bpy.ops.object.armature_add(enter_editmode=True, location=(0, 0, 0))
arm_obj = bpy.context.active_object
arm_obj.name = "Explorer_Armature"
eb = arm_obj.data.edit_bones
eb.remove(eb[0])
c_pelvis = add_bone("Pelvis", (0, 0, 0.95), (0, 0, 1.35))
c_head = add_bone("Head", (0, 0, 1.48), (0, 0, 1.85), c_pelvis)
c_arm_l = add_bone("Arm_L", (-0.36, 0, 1.38), (-0.78, 0, 1.05), c_pelvis)
c_arm_r = add_bone("Arm_R", (0.36, 0, 1.38), (0.78, 0, 1.05), c_pelvis)
c_leg_l = add_bone("Leg_L", (-0.16, 0, 0.92), (-0.16, 0, 0.05), c_pelvis)
c_leg_r = add_bone("Leg_R", (0.16, 0, 0.92), (0.16, 0, 0.05), c_pelvis)
bpy.ops.object.mode_set(mode='OBJECT')

torso = add_box("Torso_Shirt", (0, 0, 1.22), (0.52, 0.28, 0.56), mat_shirt)
bind_vertices_to_bone(torso, "Pelvis")
coat = add_box("Clothing_Coat", (0, -0.02, 1.18), (0.60, 0.35, 0.64), mat_coat)
bind_vertices_to_bone(coat, "Pelvis")
chead = add_sphere("Head", (0, 0, 1.66), 0.20, mat_skin, segs=18, rings=12)
bind_vertices_to_bone(chead, "Head")
hat_brim = add_cylinder("Clothing_Hat_Brim", (0, 0, 1.82), 0.34, 0.04, mat_hat, verts=18)
bind_vertices_to_bone(hat_brim, "Head")
hat_top = add_cylinder("Clothing_Hat_Crown", (0, 0, 1.92), 0.20, 0.18, mat_hat, verts=16)
bind_vertices_to_bone(hat_top, "Head")
arm_l = add_cylinder("Arm_Left", (-0.42, 0, 1.20), 0.09, 0.56, mat_skin, verts=12)
bind_vertices_to_bone(arm_l, "Arm_L")
arm_r = add_cylinder("Arm_Right", (0.42, 0, 1.20), 0.09, 0.56, mat_skin, verts=12)
bind_vertices_to_bone(arm_r, "Arm_R")
leg_l = add_cylinder("Leg_Left", (-0.16, 0, 0.46), 0.11, 0.92, mat_pants, verts=12)
bind_vertices_to_bone(leg_l, "Leg_L")
leg_r = add_cylinder("Leg_Right", (0.16, 0, 0.46), 0.11, 0.92, mat_pants, verts=12)
bind_vertices_to_bone(leg_r, "Leg_R")

wave = bpy.data.actions.new(name="Explorer_Wave")
arm_obj.animation_data_create()
arm_obj.animation_data.action = wave
for pb in arm_obj.pose.bones:
    pb.rotation_mode = 'XYZ'
for f, ang in [(1, 0.0), (15, 1.2), (25, 0.8), (35, 1.25), (50, 0.0)]:
    arm_obj.pose.bones["Arm_R"].rotation_euler = (0, ang, 0)
    arm_obj.pose.bones["Arm_R"].keyframe_insert(data_path="rotation_euler", frame=f)
    arm_obj.pose.bones["Head"].rotation_euler = (0, 0, ang * 0.18)
    arm_obj.pose.bones["Head"].keyframe_insert(data_path="rotation_euler", frame=f)

bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "explorer_character.blend"), compress=True)


# ============================================================
# 5. oak_tree_rock_pack.blend (Prop pack for scene composition)
# ============================================================
clear_scene()
mat_oak_bark = make_material("Oak_Bark", (0.32, 0.20, 0.11), roughness=0.88)
mat_oak_leaf = make_material("Oak_Canopy", (0.18, 0.48, 0.15), roughness=0.70)
mat_moss_rock = make_material("Mossy_Boulder", (0.38, 0.44, 0.36), roughness=0.84)

add_cylinder("Oak_Trunk", (0, 0, 1.0), 0.28, 2.0, mat_oak_bark, verts=14)
add_sphere("Oak_Canopy_Center", (0, 0, 2.55), 1.15, mat_oak_leaf, segs=18, rings=12)
add_sphere("Oak_Canopy_Left", (-0.75, 0.2, 2.25), 0.78, mat_oak_leaf, segs=14, rings=10)
add_sphere("Oak_Canopy_Right", (0.72, -0.25, 2.30), 0.82, mat_oak_leaf, segs=14, rings=10)
bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=0.65, location=(1.3, 0.5, 0.38))
boulder = bpy.context.active_object
boulder.name = "Mossy_Boulder"
boulder.scale = (1.3, 0.9, 0.65)
bpy.ops.object.transform_apply(scale=True)
assign_mat(boulder, mat_moss_rock)

bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "oak_tree_rock_pack.blend"), compress=True)

print("GENERATED_5_REAL_BLEND_FILES_OK")
