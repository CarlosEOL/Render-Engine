"""Cycles strip-light study of the production hulls. Run MCP tool hull-reflections."""
import json
import math
from pathlib import Path
import struct

import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.geometry import barycentric_transform
import numpy as np


OUT = Path("build/staged/checks/reflections")
# Game coordinates, metres, Y up. Match the base PBR lobes without the
# shader's procedural panel seams, weathering or reentry effects.
FINISHES = {2: (1., .30), 9: (.86, .29), 10: (0., .88), 11: (0., .07),
            12: (.235, .245), 19: (1., .28), 23: (1., .205)}


def angle(a, b):
    return math.degrees(math.atan2(a.cross(b).length, a.dot(b)))


def inspect_patch(name, patch):
    # Cast parallel rays at fixed spacing on four tracks. Evaluate both
    # authored and geometric normals at each *same* hit, including the
    # crossings between triangles. Do not average across duplicated edges.
    patch = patch.reshape(-1, 3, 11)
    patch = patch[np.isin(patch[:, 0, 10], (2, 9, 11))]
    points = [Vector(p) for p in patch[:, :, :3].reshape(-1, 3)]
    normals = [Vector(n) for n in patch[:, :, 3:6].reshape(-1, 3)]
    triangles = [(i, i+1, i+2) for i in range(0, len(points), 3)]
    tree = BVHTree.FromPolygons(points, triangles, all_triangles=True)
    incident = Vector((0., -1., 0.))
    normal_steps, smooth_steps, face_steps = [], [], []
    hits = crossings = 0
    for track in range(4):
        previous = None
        for i in range(401):
            if name == "nocturne":
                # Sweep across the bow's bilateral join ahead of the glass.
                ray = (-.6 + .003*i, 5., 6.11 + .085*track)
            else:
                # Follow the camber on the starboard foil, clear of the probe.
                ray = (6.13 + .37*track, 5., -2.60 + .010*i)
            p, face, index, _ = tree.ray_cast(Vector(ray), incident)
            if p is None:
                raise ValueError(f"{name} missing skin under {ray}")
            start = 3*index
            normal = barycentric_transform(p, *points[start:start+3], *normals[start:start+3]).normalized()
            if normal.y <= 0 or not math.isfinite(normal.length):
                raise ValueError(f"{name} invalid upper normal at {p}")
            reflected, flat = incident.reflect(normal), incident.reflect(face)
            if previous is not None:
                n, r, f, last = previous
                normal_steps.append(angle(n, normal))
                smooth_steps.append(angle(r, reflected))
                face_steps.append(angle(f, flat))
                crossings += int(last != index)
            previous = normal, reflected, flat, index
            hits += 1
    return dict(hits=hits, triangle_crossings=crossings, step_mm=3 if name == "nocturne" else 10,
                max_normal_deg=max(normal_steps), max_reflected_deg=max(smooth_steps),
                max_flat_reflected_deg=max(face_steps))


def finish_material(finish):
    mat = bpy.data.materials.new(f"Finish {finish}")
    nodes = mat.node_tree.nodes
    colour = nodes.new("ShaderNodeVertexColor")
    colour.layer_name = "Tint"
    shader = nodes.get("Principled BSDF")
    mat.node_tree.links.new(colour.outputs["Color"], shader.inputs["Base Color"])
    metallic, roughness = FINISHES.get(finish, (0., .6))
    shader.inputs["Metallic"].default_value = metallic
    shader.inputs["Roughness"].default_value = roughness
    if finish == 11:
        shader.inputs["IOR"].default_value = 1.52
        shader.inputs["Transmission Weight"].default_value = .76
    if finish == 3:
        mat.node_tree.links.new(colour.outputs["Color"], shader.inputs["Emission Color"])
        shader.inputs["Emission Strength"].default_value = 2.
    return mat


def model(name):
    with (OUT / (name + ".raw")).open("rb") as f:
        first, count = struct.unpack("<II", f.read(8))
        vertices = np.fromfile(f, dtype="<f4").reshape(-1, 11)
    if not np.isfinite(vertices).all() or not np.allclose(np.linalg.norm(vertices[:, 3:6], axis=1), 1., atol=.001):
        raise ValueError("Invalid production position or normal")
    report = inspect_patch(name, vertices[first:first+count])
    report["triangles"] = len(vertices)//3
    mesh = bpy.data.meshes.new(name)
    # Preserve the triangle stream exactly. No welding, modifiers or Blender
    # auto-smoothing. Rotate the complete object for the Z-up studio.
    mesh.from_pydata(vertices[:, :3].tolist(), [], np.arange(len(vertices)).reshape(-1, 3).tolist())
    mesh.polygons.foreach_set("use_smooth", np.ones(len(mesh.polygons), dtype=bool))
    mesh.normals_split_custom_set(vertices[:, 3:6].tolist())
    rgba = np.ones((len(vertices), 4), dtype=np.float32)
    rgba[:, :3] = vertices[:, 6:9]
    mesh.color_attributes.new(name="Tint", type="FLOAT_COLOR", domain="CORNER").data.foreach_set("color", rgba.ravel())
    finishes, ids = np.unique(vertices[::3, 10], return_inverse=True)
    for finish in finishes:
        mesh.materials.append(finish_material(int(finish)))
    mesh.polygons.foreach_set("material_index", ids.astype(np.int32))
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    obj.rotation_euler.x = math.pi/2
    bpy.context.scene.collection.objects.link(obj)
    return report


def studio(p):
    return Vector((p[0], -p[2], p[1]))


def render(name, eye, target, fov):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    report = model(name)
    scene.world = bpy.data.worlds.new("Studio")
    scene.world.color = (.052, .069, .092)
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 16
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 6
    scene.cycles.glossy_bounces = 3
    scene.cycles.diffuse_bounces = 2
    scene.render.resolution_x, scene.render.resolution_y = 960, 576
    scene.render.resolution_percentage = 100
    bpy.ops.object.camera_add(location=studio(eye))
    camera = scene.camera = bpy.context.object
    camera.data.angle = math.radians(fov)
    camera.rotation_euler = (studio(target)-camera.location).to_track_quat("-Z", "Y").to_euler()
    bpy.ops.mesh.primitive_plane_add(size=100, location=(0., 0., -3.))
    floor = bpy.data.materials.new("Bounce floor")
    floor.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (.026, .038, .062, 1.)
    bpy.context.object.data.materials.append(floor)
    for offset, width, power, rgb in [
        ((-7, 4, 5), .44, 3500, (.60, .83, 1.)),
        ((-3, 7, -4), .9, 2800, (1., .84, .72)),
        ((6, 6, -2), .72, 2900, (.68, .78, 1.)),
        ((-1, 2, 10), .32, 2400, (1., .93, .76)),
    ]:
        bpy.ops.object.light_add(type="AREA", location=studio(target)+studio(offset))
        light = bpy.context.object
        light.rotation_euler = (-studio(offset)).to_track_quat("-Z", "Y").to_euler()
        light.data.shape = "RECTANGLE"
        light.data.size, light.data.size_y = 10., width
        light.data.energy, light.data.color = power, rgb
    scene.render.filepath = str((OUT / (name + ".png")).resolve())
    scene.render.image_settings.file_format = "PNG"
    bpy.ops.render.render(write_still=True)
    return report


reports = {
    "nocturne": render("nocturne", (6.7, 3.7, 12.5), (0, .38, 4.45), 37),
    "cirrus": render("cirrus", (12.2, 5.4, 10.8), (8.2, 1.2, -.75), 51)
}
(OUT / "continuity.json").write_text(json.dumps(reports, indent=2) + "\n", encoding="utf-8")
for name, result in reports.items():
    print(name, result)
    # A sharp step can still beat a deeply faceted baseline. Require the
    # reflection to stay within one degree per sample at these spacings.
    if result["triangle_crossings"] < 40 or result["max_reflected_deg"] >= min(1., result["max_flat_reflected_deg"]):
        raise ValueError(f"{name} insufficient curvature samples or discontinuous normals")
print("Hull reflections passed", OUT)
