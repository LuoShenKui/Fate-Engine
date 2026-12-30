"""Original artist retopology authoring: explicit loops, no generation or bind."""
import bpy
import bmesh
import hashlib
import json
import math
import sys
from collections import Counter, defaultdict
from pathlib import Path
from bpy.props import EnumProperty
from bpy.types import Operator, Panel

ROLES = {
    "eye_aperture_L": "Left eye opening",
    "eye_aperture_R": "Right eye opening",
    "orbital_support_L": "Left orbital support",
    "orbital_support_R": "Right orbital support",
    "nose_support": "Nose / alar support",
    "mouth_support": "Mouth / lip support",
    "jaw_support": "Jaw / underchin support",
    "mouth_aperture": "Mouth opening (optional)",
    "neck_join": "Neck attachment opening",
}
OPTIONAL = {"mouth_aperture"}
BOUNDARY = {"eye_aperture_L", "eye_aperture_R", "mouth_aperture", "neck_join"}
PREFIX = "FATE_RETOPO_"
ENUM = [(k, v, "Explicit artist edge cycle") for k, v in ROLES.items()]
LANDMARKS = ("eye_inner_L", "eye_outer_L", "eye_upper_L", "eye_lower_L",
             "eye_inner_R", "eye_outer_R", "eye_upper_R", "eye_lower_R",
             "nose_tip", "mouth_corner_L", "mouth_corner_R", "chin", "jaw_angle_L", "jaw_angle_R")
LM_PREFIX = "FATE_RETOPO_LM_"
LM_ENUM = [(k, k.replace("_", " "), "Explicit artist vertex") for k in LANDMARKS]


def need(ok, reason):
    if not ok:
        raise ValueError(reason)


def edge(a, b):
    return tuple(sorted((a, b)))


def canonical(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True, separators=(",", ":"),
                                     allow_nan=False).encode()).hexdigest()


def ordered_cycle(edges):
    """Exact undirected artist cycle, canonical starting point and orientation."""
    graph = defaultdict(set)
    for a, b in edges:
        need(a != b and b not in graph[a], "Duplicate or zero-length edge")
        graph[a].add(b)
        graph[b].add(a)
    need(len(graph) >= 3 and all(len(adj) == 2 for adj in graph.values()),
         "Choose one simple closed edge cycle")
    start = min(graph)
    prev, cur = start, min(graph[start])
    path = [start]
    while cur != start:
        need(cur not in path, "Repeated vertex in selected cycle")
        path.append(cur)
        nxt = next(iter(graph[cur] - {prev}))
        prev, cur = cur, nxt
    need(len(path) == len(graph), "Choose one cycle, not multiple disjoint cycles")
    return path


def component(seed, graph):
    seen = {seed}
    todo = [seed]
    while todo:
        for n in graph[todo.pop()]:
            if n not in seen:
                seen.add(n)
                todo.append(n)
    return seen


def audit(obj):
    """Read raw authored mesh, not modifier evaluated or old GLB indices."""
    need(obj and obj.type == "MESH" and obj.mode == "OBJECT", "Select one mesh in Object Mode")
    mesh = obj.data
    need(not obj.library and not mesh.library, "Artist source must be local editable mesh")
    need(not obj.modifiers, "Apply/review modifiers in a separate new source revision before review")
    verts = [tuple(float(x) for x in v.co) for v in mesh.vertices]
    matrix = [[float(x) for x in row] for row in obj.matrix_world]
    need(verts and all(math.isfinite(x) for v in verts for x in v) and
         all(math.isfinite(x) for row in matrix for x in row), "Invalid vertex/transform")
    need(obj.matrix_world.to_3x3().determinant() > 0, "Source transform must have positive orientation")
    faces = [tuple(p.vertices) for p in mesh.polygons]
    need(faces, "No actual surface")
    uses = defaultdict(list)
    links = defaultdict(lambda: defaultdict(set))
    face_seen = set()
    graph = defaultdict(set)
    face_count = Counter()
    for p, f in zip(mesh.polygons, faces):
        need(len(f) in (3, 4) and len(set(f)) == len(f) and
             math.isfinite(p.area) and p.area > 1e-14, "Degenerate face or n-gon")
        key = tuple(sorted(f))
        need(key not in face_seen, "Duplicate face")
        face_seen.add(key)
        face_count[len(f)] += 1
        for k, a in enumerate(f):
            b, before = f[(k+1) % len(f)], f[k-1]
            uses[edge(a, b)].append((a, b))
            graph[a].add(b)
            graph[b].add(a)
            links[a][before].add(b)
            links[a][b].add(before)
    all_edges = {edge(*e.vertices) for e in mesh.edges}
    need(all_edges == set(uses) and len(graph) == len(verts), "Loose topology")
    need(len(component(0, graph)) == len(verts), "Disconnected geometry component")
    boundary = set()
    for e, traversals in uses.items():
        need(len(traversals) <= 2, "Non-manifold edge")
        if len(traversals) == 1:
            boundary.add(e)
        else:
            need(traversals[0] == traversals[1][::-1], "Inconsistent face winding")
    boundary_vertices = set(v for e in boundary for v in e)
    for v, fan in links.items():
        degrees = [len(a) for a in fan.values()]
        need(len(component(next(iter(fan)), fan)) == len(fan) and
             all(q in (1, 2) for q in degrees) and
             degrees.count(1) == (2 if v in boundary_vertices else 0),
             "Non-manifold/disconnected vertex fan")
    witness = {}
    labeled = set()
    labeled_vertices = set()
    labeled_boundary = set()
    for role in ROLES:
        attr = mesh.attributes.get(PREFIX + role)
        if attr is None and role in OPTIONAL:
            continue
        need(attr is not None and attr.domain == "EDGE" and attr.data_type == "INT",
             "Missing explicit artist edge role: " + role)
        values = [int(x.value) for x in attr.data]
        need(all(x in (0, 1) for x in values), "Invalid semantic edge label")
        assigned = {edge(*e.vertices) for e, x in zip(mesh.edges, values) if x}
        if not assigned and role in OPTIONAL:
            continue
        path = ordered_cycle(assigned)
        need(not assigned & labeled and not set(path) & labeled_vertices,
             "Semantic cycles overlap at an edge or vertex")
        labeled.update(assigned)
        labeled_vertices.update(path)
        if role in BOUNDARY:
            need(assigned <= boundary, "Not an actual open boundary: " + role)
            labeled_boundary.update(assigned)
        else:
            need(not assigned & boundary and not set(path) & boundary_vertices,
                 "Support cycle touches open boundary: " + role)
        witness[role] = {"ordered_local_vertex_rows": path, "count": len(path),
                         "edge_cycle_sha256": canonical(path)}
    need(labeled_boundary == boundary, "Unlabeled open mesh edge: repair or mark an intentional aperture")
    landmarks = {}
    for role in LANDMARKS:
        attr = mesh.attributes.get(LM_PREFIX + role)
        need(attr is not None and attr.domain == "POINT" and attr.data_type == "INT",
             "Missing explicit artist landmark: " + role)
        values = [int(x.value) for x in attr.data]
        need(all(x in (0, 1) for x in values) and sum(values) == 1,
             "Mark exactly one vertex for landmark: " + role)
        landmarks[role] = values.index(1)
    need(len(set(landmarks.values())) == len(landmarks), "Landmarks overlap")
    lids = {}
    for side in ("L", "R"):
        loop = witness["eye_aperture_" + side]["ordered_local_vertex_rows"]
        inner, outer, upper, lower = [landmarks["eye_" + k + "_" + side] for k in
                                      ("inner", "outer", "upper", "lower")]
        need({inner, outer, upper, lower} <= set(loop), "Eyelid landmarks must be on authored aperture")
        path = loop[loop.index(inner):] + loop[:loop.index(inner)]
        first = path[:path.index(outer)+1]
        second = [inner] + list(reversed(path[path.index(outer):]))
        need((upper in first) != (lower in first) and (upper in second) != (lower in second),
             "Upper/lower eyelid marks must separate authored aperture arcs")
        lids[side] = {"upper": first if upper in first else second,
                      "lower": first if lower in first else second}
    mouth = set(witness.get("mouth_aperture", witness["mouth_support"])["ordered_local_vertex_rows"])
    need({landmarks["mouth_corner_L"], landmarks["mouth_corner_R"]} <= mouth,
         "Mouth corner landmarks must lie on selected mouth cycle")
    need({landmarks["chin"], landmarks["jaw_angle_L"], landmarks["jaw_angle_R"]} <=
         set(witness["jaw_support"]["ordered_local_vertex_rows"]), "Chin/jaw marks must lie on jaw cycle")
    geometry_sha = canonical({"local_vertex_rows": verts, "face_rows": faces,
                              "world_matrix": matrix})
    uv = {}
    for layer in mesh.uv_layers:
        rows = [tuple(float(x) for x in q.uv) for q in layer.data]
        need(all(math.isfinite(x) for row in rows for x in row), "Invalid UV")
        uv[layer.name] = canonical(rows)
    return {"schema": "fate.original.artist-face-retopology-source.v1",
            "mesh_object": obj.name, "vertex_count": len(verts), "face_count": len(faces),
            "triangle_count": face_count[3], "quad_count": face_count[4],
            "geometry_sha256": geometry_sha, "explicit_cycles": witness,
            "explicit_landmarks": landmarks, "eyelid_arcs": lids,
            "uv_loop_sha256": uv,
            "shape_key_rows_sha256": {k.name: canonical([tuple(float(q) for q in v.co) for v in k.data])
                                        for k in mesh.shape_keys.key_blocks} if mesh.shape_keys else {},
            "named_skin_rows_sha256": canonical([
                sorted((obj.vertex_groups[g.group].name, float(g.weight)) for g in v.groups)
                for v in mesh.vertices]),
            "semantic_boundary_complete": True, "connected_manifold": True,
            "geometry_review_only": True, "artist_acceptance": False,
            "posed_expression_clearance_verified": False, "rig_binding_verified": False,
            "native_export_created": False, "signed_project_created": False}


class FATE_OT_retopo_mark(Operator):
    bl_idname = "fate_retopo.mark_cycle"
    bl_label = "Mark selected edge cycle"
    bl_options = {"REGISTER", "UNDO"}

    def execute(self, ctx):
        try:
            obj = ctx.active_object
            need(obj and obj.type == "MESH" and obj.mode == "EDIT", "Select one edge cycle in Edit Mode")
            bm = bmesh.from_edit_mesh(obj.data)
            need(tuple(ctx.tool_settings.mesh_select_mode) == (False, True, False), "Use Edge Select mode")
            bm.verts.index_update()
            bm.edges.index_update()
            selected = [e for e in bm.edges if e.select and not e.hide]
            ordered_cycle([edge(*(v.index for v in e.verts)) for e in selected])
            selected_set = {e.index for e in selected}
            old = bm.edges.layers.int.get(PREFIX + ctx.scene.fate_retopo_role)
            layer = old if old is not None else bm.edges.layers.int.new(PREFIX + ctx.scene.fate_retopo_role)
            for e in bm.edges:
                e[layer] = int(e.index in selected_set)
            bmesh.update_edit_mesh(obj.data, loop_triangles=False, destructive=False)
            return {"FINISHED"}
        except Exception as exc:
            self.report({"ERROR"}, str(exc))
            return {"CANCELLED"}


class FATE_OT_retopo_select(Operator):
    bl_idname = "fate_retopo.select_cycle"
    bl_label = "Select marked edge cycle"
    bl_options = {"REGISTER", "UNDO"}

    def execute(self, ctx):
        try:
            obj = ctx.active_object
            need(obj and obj.type == "MESH" and obj.mode == "EDIT", "Enter mesh Edit Mode")
            bm = bmesh.from_edit_mesh(obj.data)
            need(tuple(ctx.tool_settings.mesh_select_mode) == (False, True, False), "Use Edge Select mode")
            layer = bm.edges.layers.int.get(PREFIX + ctx.scene.fate_retopo_role)
            need(layer is not None, "No marked cycle")
            for f in bm.faces:
                f.select_set(False)
            for e in bm.edges:
                e.select_set(False)
            for v in bm.verts:
                v.select_set(False)
            for e in bm.edges:
                if e[layer] and not e.hide:
                    e.select_set(True)
            bm.select_flush_mode()
            bmesh.update_edit_mesh(obj.data, loop_triangles=False, destructive=False)
            return {"FINISHED"}
        except Exception as exc:
            self.report({"ERROR"}, str(exc))
            return {"CANCELLED"}


class FATE_OT_retopo_landmark(Operator):
    bl_idname = "fate_retopo.mark_landmark"
    bl_label = "Mark selected landmark vertex"
    bl_options = {"REGISTER", "UNDO"}

    def execute(self, ctx):
        try:
            obj = ctx.active_object
            need(obj and obj.type == "MESH" and obj.mode == "EDIT", "Enter mesh Edit Mode")
            bm = bmesh.from_edit_mesh(obj.data)
            need(tuple(ctx.tool_settings.mesh_select_mode) == (True, False, False), "Use Vertex Select mode")
            bm.verts.index_update()
            selected = [v.index for v in bm.verts if v.select and not v.hide]
            need(len(selected) == 1, "Select exactly one visible landmark vertex")
            name = LM_PREFIX + ctx.scene.fate_retopo_landmark
            layer = bm.verts.layers.int.get(name)
            if layer is None:
                layer = bm.verts.layers.int.new(name)
            for v in bm.verts:
                v[layer] = int(v.index == selected[0])
            bmesh.update_edit_mesh(obj.data, loop_triangles=False, destructive=False)
            return {"FINISHED"}
        except Exception as exc:
            self.report({"ERROR"}, str(exc))
            return {"CANCELLED"}


class FATE_OT_retopo_audit(Operator):
    bl_idname = "fate_retopo.audit"
    bl_label = "Check authored topology"
    def execute(self, ctx):
        try:
            receipt = audit(ctx.active_object)
            self.report({"INFO"}, f"Draft structural pass: {receipt['quad_count']} quads, "
                        f"{receipt['triangle_count']} triangles; art/rig NOT verified")
            return {"FINISHED"}
        except Exception as exc:
            self.report({"ERROR"}, str(exc))
            return {"CANCELLED"}


class FATE_PT_retopo(Panel):
    bl_label = "Fate Face Retopology"
    bl_idname = "FATE_PT_retopology"
    bl_space_type = "VIEW_3D"
    bl_region_type = "UI"
    bl_category = "Fate Retopo"

    def draw(self, ctx):
        layout = self.layout
        layout.label(text="Artist mesh only; no auto binding")
        layout.prop(ctx.scene, "fate_retopo_role")
        layout.operator(FATE_OT_retopo_mark.bl_idname)
        layout.operator(FATE_OT_retopo_select.bl_idname)
        layout.prop(ctx.scene, "fate_retopo_landmark")
        layout.operator(FATE_OT_retopo_landmark.bl_idname)
        layout.operator(FATE_OT_retopo_audit.bl_idname)
        layout.label(text="Review rest / expression before export")


CLASSES = (FATE_OT_retopo_mark, FATE_OT_retopo_select, FATE_OT_retopo_landmark, FATE_OT_retopo_audit, FATE_PT_retopo)


def register():
    for cls in CLASSES:
        bpy.utils.register_class(cls)
    bpy.types.Scene.fate_retopo_role = EnumProperty(name="Explicit semantic loop", items=ENUM)
    bpy.types.Scene.fate_retopo_landmark = EnumProperty(name="Explicit landmark", items=LM_ENUM)


def unregister():
    del bpy.types.Scene.fate_retopo_landmark
    del bpy.types.Scene.fate_retopo_role
    for cls in reversed(CLASSES):
        bpy.utils.unregister_class(cls)


def main():
    args = sys.argv[sys.argv.index("--")+1:] if "--" in sys.argv else []
    if not args:
        register()  # Blender Text Editor -> Run Script
        return
    need(len(args) == 3 and args[0] == "audit", "Use -- audit OBJECT NEW_RECEIPT")
    source = Path(bpy.data.filepath)
    need(source.is_file(), "Open a saved artist source revision first")
    need(bpy.app.background, "Source witness CLI operates only on a separate background Blender")
    # Blender may mark a freshly loaded file dirty during internal version
    # migration. Never trust the current in-memory scene or discard a live UI
    # edit; reopen the exact saved file independently in background, with
    # embedded source scripts disabled, and bind its bytes before/after.
    source = source.resolve()
    with source.open("rb") as fh:
        digest = hashlib.file_digest(fh, "sha256").hexdigest()
    bpy.ops.wm.open_mainfile(filepath=str(source), load_ui=False, use_scripts=False)
    need(Path(bpy.data.filepath).resolve() == source, "Cold source reopen mismatch")
    obj = bpy.data.objects.get(args[1])
    receipt = audit(obj)
    with source.open("rb") as fh:
        need(hashlib.file_digest(fh, "sha256").hexdigest() == digest, "Source changed during review")
    receipt["source_blend_sha256"] = digest
    path = Path(args[2])
    need(path.parent.is_dir() and not path.exists() and not path.is_symlink(), "Choose new receipt")
    with path.open("x", encoding="utf-8") as fh:
        json.dump(receipt, fh, indent=2, allow_nan=False)
        fh.write("\n")


if __name__ == "__main__":
    main()
