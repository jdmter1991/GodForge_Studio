"""Turns a GodForge GLB into a finished Blender scene: materials, bone collections, actions and root motion."""
import json, os
import bpy
from mathutils import Matrix, Quaternion, Vector

MAIN = ("Pelvis", "Back", "Neck", "Head", "Clavicle", "UpperArm", "LowerArm", "Wrist", "UpperLeg", "LowerLeg", "Ankle", "Toe",
        "Index", "Middle", "Ring", "Pinky", "Thum")
FACE = ("Cheek", "Lid", "Brow", "Lip", "Nostril", "Eye", "eye1", "Jaw", "Chin")


def read_meta(path):
    """Reads the JSON chunk of a GLB without loading the binary data."""
    with open(path, "rb") as f:
        head = f.read(20)
        if head[:4] != b"glTF":
            raise ValueError("Not a GLB file: " + path)
        doc = json.loads(f.read(int.from_bytes(head[12:16], "little")))
    scene = doc.get("scenes", [{}])[doc.get("scene", 0)]
    return doc, scene.get("extras", {}).get("godforge", {})


def finish_material(mat, info):
    if not mat.use_nodes:
        return
    tree, nodes = mat.node_tree, mat.node_tree.nodes
    bsdf = next((n for n in nodes if n.type == "BSDF_PRINCIPLED"), None)
    if bsdf is None:
        return
    for key, value in info.items():
        mat["godforge_" + key] = json.dumps(value) if isinstance(value, (dict, list)) else value
    if bsdf.inputs["Alpha"].is_linked:
        # Hair, fur and torn cloth are dithered in the game: feed the coverage straight in instead of a hard cut.
        src = bsdf.inputs["Alpha"].links[0].from_node
        tex = next((n for n in nodes if n.type == "TEX_IMAGE" and n.image and n.image.name.startswith(mat.name + "_color")), None)
        if tex is not None:
            tree.links.new(tex.outputs["Alpha"], bsdf.inputs["Alpha"])
            if src.type == "MATH" and not any(o.is_linked for o in src.outputs):
                nodes.remove(src)
        if hasattr(mat, "surface_render_method"):
            mat.surface_render_method = "DITHERED"
        if hasattr(mat, "blend_method"):
            mat.blend_method = "HASHED"
        if hasattr(mat, "shadow_method"):
            mat.shadow_method = "HASHED"
    orm = next((n for n in nodes if n.type == "TEX_IMAGE" and n.image and n.image.name.startswith(mat.name + "_orm")), None)
    spec = bsdf.inputs.get("Specular IOR Level") or bsdf.inputs.get("Specular")
    if orm is not None and spec is not None:
        # The alpha channel holds the game's own sqrt(F0 / 0.16); Blender's specular 0..1 spans F0 0..0.08.
        orm.image.alpha_mode = "CHANNEL_PACKED"
        power = nodes.new("ShaderNodeMath"); power.operation = "POWER"; power.inputs[1].default_value = 2.0
        scale = nodes.new("ShaderNodeMath"); scale.operation = "MULTIPLY"; scale.inputs[1].default_value = 2.0; scale.use_clamp = True
        power.location, scale.location = (orm.location.x + 280, orm.location.y - 220), (orm.location.x + 440, orm.location.y - 220)
        power.label = scale.label = "Original specular"
        tree.links.new(orm.outputs["Alpha"], power.inputs[0]); tree.links.new(power.outputs[0], scale.inputs[0]); tree.links.new(scale.outputs[0], spec)
    if info.get("skin"):
        weight = bsdf.inputs.get("Subsurface Weight") or bsdf.inputs.get("Subsurface")
        image = bpy.data.images.get(info.get("scatterImage", ""))
        if weight is not None:
            weight.default_value = 0.12
            bsdf.inputs["Subsurface Radius"].default_value = (1.0, 0.35, 0.2)
            if "Subsurface Scale" in bsdf.inputs:
                bsdf.inputs["Subsurface Scale"].default_value = 0.012
        if image is not None:
            node = nodes.new("ShaderNodeTexImage"); node.image = image; node.label = "Original scatter channels (reference)"
            node.location = (bsdf.location.x - 700, bsdf.location.y - 900)


def bone_collections(arm):
    data = arm.data
    if not hasattr(data, "collections"):
        return
    sets = {n: data.collections.new(n) for n in ("Body", "Face", "Weapons", "Helpers")}
    for old in [c for c in data.collections if c.name not in sets]:
        data.collections.remove(old)
    for b in data.bones:
        name = b.name
        if ":" in name or "Weapon" in name:
            key = "Weapons"
        elif name.startswith("JO") and any(f in name for f in FACE):
            key = "Face"
        elif name.startswith("JO") and any(m in name for m in MAIN) and "Twist" not in name and "Tip" not in name:
            key = "Body"
        else:
            key = "Helpers"
        sets[key].assign(b)
    sets["Helpers"].is_visible = sets["Face"].is_visible = False


def find_curve(action, path, index):
    """F-curves live on the action up to Blender 4.3 and in per-slot channel bags since 4.4 (the old access is gone in 5.0)."""
    if hasattr(action, "layers") and len(action.layers):
        for layer in action.layers:
            for strip in layer.strips:
                for bag in getattr(strip, "channelbags", ()):
                    curve = bag.fcurves.find(path, index=index)
                    if curve is not None:
                        return curve
        return None
    return action.fcurves.find(path, index=index) if hasattr(action, "fcurves") else None


def set_action(owner, action):
    """Assigns an action and, where Blender has them, the slot that carries this object's channels."""
    data = owner.animation_data or owner.animation_data_create()
    data.action = action
    if hasattr(data, "action_slot") and data.action_slot is None and action.slots:
        data.action_slot = action.slots[0]


def in_place_copy(arm, action, bone_name):
    """Duplicates an action without the horizontal travel of the root-motion joint. The original action keeps it.
    The travel may sit on any joint above the hips, and weapons hang from the top joint, so the top joint takes it out for all."""
    bone = arm.data.bones.get(bone_name)
    if bone is None:
        return None
    chain = [bone]
    while chain[-1].parent:
        chain.append(chain[-1].parent)
    chain.reverse()
    top = chain[0]
    parts = {"location": (0, 0, 0), "rotation_quaternion": (1, 0, 0, 0), "scale": (1, 1, 1)}

    def value(b, what, frame):
        path = 'pose.bones["%s"].%s' % (b.name, what)
        rest = getattr(arm.pose.bones[b.name], what)
        out = []
        for i in range(len(parts[what])):
            c = find_curve(action, path, i)
            out.append(rest[i] if c is None else c.evaluate(frame))
        return out

    def hips(frame):
        m = Matrix.Identity(4)
        for b in chain:
            offset = b.matrix_local if b.parent is None else b.parent.matrix_local.inverted() @ b.matrix_local
            m = m @ offset @ Matrix.LocRotScale(Vector(value(b, "location", frame)), Quaternion(value(b, "rotation_quaternion", frame)), Vector(value(b, "scale", frame)))
        return m.translation

    start, end = int(action.frame_range[0]), int(action.frame_range[1])
    if end <= start:
        return None
    first, turn, keys = hips(start), top.matrix_local.to_3x3().inverted(), []
    for f in range(start, end + 1):
        d = hips(f) - first
        # Armature space is Z up here because the importer converts axes.
        keys.append(Vector(value(top, "location", f)) - turn @ Vector((d.x, d.y, 0)))
    copy = action.copy(); copy.name = action.name + " (in place)"; copy.use_fake_user = True
    data = arm.animation_data or arm.animation_data_create()
    before = data.action
    set_action(arm, copy)
    pose = arm.pose.bones[top.name]; held = pose.location.copy()
    for f, v in zip(range(start, end + 1), keys):
        pose.location = v
        pose.keyframe_insert("location", frame=f)
    pose.location = held
    if before is not None:
        set_action(arm, before)
    copy["godforge_variant"] = "in-place"
    return copy


def build(path, in_place=True, context=None):
    """Imports a GodForge GLB. Returns (armature, meta)."""
    context = context or bpy.context
    doc, meta = read_meta(path)
    fps = {a.get("extras", {}).get("godforge", {}).get("fps") for a in doc.get("animations", [])} - {None}
    context.scene.render.fps = int(round(max(fps))) if fps else 30
    before, acts = set(bpy.data.objects), set(bpy.data.actions)
    bpy.ops.import_scene.gltf(filepath=path, bone_heuristic="TEMPERANCE", guess_original_bind_pose=False)
    new = [o for o in bpy.data.objects if o not in before]
    arm = next((o for o in new if o.type == "ARMATURE"), None)
    infos = {m["name"]: m.get("extras", {}).get("godforge", {}) for m in doc.get("materials", [])}
    used = {s.material for o in new if o.type == "MESH" for s in o.material_slots if s.material}
    images = {i["name"] for i in doc.get("images", [])}
    for m in used:
        finish_material(m, infos.get(m.name.rsplit(".", 1)[0], infos.get(m.name, {})))
        if "godforge" in m:
            del m["godforge"]
    label = meta.get("character", {}).get("label", "GodForge character")
    if arm is not None:
        arm.name = arm.data.name = label
        arm["godforge"] = json.dumps(meta)
        # The game's forward axis is -Z, which Blender's importer turns into +Y. Face the front view instead.
        arm.rotation_mode = "XYZ"; arm.rotation_euler = (0, 0, 3.141592653589793)
        arm.data.display_type = "STICK"; arm.show_in_front = False
        bone_collections(arm)
        by_name = {a["name"]: a.get("extras", {}).get("godforge", {}) for a in doc.get("animations", [])}
        made = [a for a in bpy.data.actions if a not in acts]
        for a in made:
            for name, info in by_name.items():
                if a.name == name or a.name.startswith(name + "_"):
                    a.name = name
                    for k, v in info.items():
                        a["godforge_" + k] = v
            a.use_fake_user = True
            if in_place:
                in_place_copy(arm, a, meta.get("rootMotionJoint", "JOPelvis1"))
        if made and arm.animation_data:
            for t in arm.animation_data.nla_tracks:
                t.mute = True
            set_action(arm, made[0])
            context.scene.frame_start, context.scene.frame_end = 0, int(made[0].frame_range[1])
    for i in bpy.data.images:
        if i.name in images and not i.packed_file and i.has_data:
            i.pack()
    return arm, meta
