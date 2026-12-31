"""blender -b --factory-startup --python build_blend.py -- in.glb out.blend [--fbx f] [--render f.png --action name --frame n --view front|face] [--report f.json]"""
import argparse, json, math, os, sys
import bpy
from mathutils import Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from godforge_blender import core


def render(arm, out, view, size):
    s = bpy.context.scene
    head = arm.matrix_world @ arm.pose.bones["JOHead1"].head if "JOHead1" in arm.pose.bones else Vector((0, 0, 1.7))
    hips = arm.matrix_world @ arm.pose.bones["JOPelvis1"].head if "JOPelvis1" in arm.pose.bones else Vector((0, 0, 1))
    target, dist = (head + Vector((0, 0, .03)), 1.1) if view == "face" else (Vector((hips.x, hips.y, hips.z - .02)), 4.4)
    cam = bpy.data.objects.new("GodForge camera", bpy.data.cameras.new("GodForge camera")); s.collection.objects.link(cam); s.camera = cam
    cam.data.lens = 60
    d = Vector((-.35, -1, .08)).normalized() * dist
    cam.location = target + d; cam.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
    for name, loc, power, size_ in (("Key", (-2, -3, 3.2), 260, 1.5), ("Fill", (3, -2, 1.5), 70, 3), ("Rim", (1, 3, 3), 260, 1)):
        l = bpy.data.objects.new(name, bpy.data.lights.new(name, "AREA")); l.data.energy = power; l.data.size = size_; s.collection.objects.link(l)
        l.location = Vector((hips.x, hips.y, 0)) + Vector(loc); l.rotation_euler = (target - l.location).to_track_quat("-Z", "Y").to_euler()
    s.world = s.world or bpy.data.worlds.new("World"); s.world.use_nodes = True; s.world.node_tree.nodes["Background"].inputs[0].default_value = (.16, .17, .19, 1)
    s.render.engine = "CYCLES"; s.cycles.samples = 48; s.cycles.use_denoising = True
    prefs = bpy.context.preferences.addons["cycles"].preferences
    for kind in ("OPTIX", "CUDA"):
        try:
            prefs.compute_device_type = kind; prefs.get_devices()
            for dev in prefs.devices: dev.use = dev.type != "CPU"
            s.cycles.device = "GPU"; break
        except Exception:
            continue
    s.view_settings.view_transform = "Standard"; s.render.resolution_x, s.render.resolution_y = size; s.render.filepath = os.path.abspath(out); bpy.ops.render.render(write_still=True)


def main():
    p = argparse.ArgumentParser(); p.add_argument("glb"); p.add_argument("blend"); p.add_argument("--fbx"); p.add_argument("--render"); p.add_argument("--action"); p.add_argument("--frame", type=int, default=0); p.add_argument("--view", default="front"); p.add_argument("--report"); p.add_argument("--width", type=int, default=800); p.add_argument("--height", type=int, default=1000)
    a = p.parse_args(sys.argv[sys.argv.index("--") + 1:])
    bpy.ops.wm.read_factory_settings(use_empty=True)
    arm, meta = core.build(os.path.abspath(a.glb))
    if a.action:
        arm.animation_data.action = bpy.data.actions[a.action]
    bpy.context.scene.frame_set(a.frame)
    os.makedirs(os.path.dirname(os.path.abspath(a.blend)), exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(a.blend), compress=True)
    if a.fbx:
        bpy.ops.export_scene.fbx(filepath=os.path.abspath(a.fbx), add_leaf_bones=False, bake_anim_simplify_factor=0, path_mode="COPY", embed_textures=True)
    mesh = [o for o in bpy.data.objects if o.type == "MESH"]
    report = {"blender": bpy.app.version_string, "bones": len(arm.data.bones) if arm else 0, "meshes": len(mesh), "vertices": sum(len(o.data.vertices) for o in mesh), "materials": len({m.name for o in mesh for m in o.data.materials if m}), "actions": {x.name: [float(v) for v in x.frame_range] for x in bpy.data.actions}, "unweighted": sum(1 for o in mesh for v in o.data.vertices if not v.groups), "missingImages": [i.name for i in bpy.data.images if i.source == "FILE" and not i.packed_file and not os.path.exists(bpy.path.abspath(i.filepath))]}
    print("GODFORGE_REPORT " + json.dumps(report))
    if a.report:
        with open(a.report, "w") as f: json.dump(report, f, indent=1)
    if a.render:
        render(arm, a.render, a.view, (a.width, a.height))


main()
