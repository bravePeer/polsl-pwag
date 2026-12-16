"""Generates a simple low-poly airport (same style as simple_plane.blend).

Usage:
    blender -b airport.blend --python generate_airport.py

Builds one mesh object "Airport" with flat-colored LP_* materials,
saves the .blend and exports out/airport.obj (+ .mtl) triangulated,
with UVs and normals (format required by engine's parser_obj.hpp).
Units: meters, Blender Z-up, runway centered at origin along X axis.

No geometry overlaps:
  * the whole ground (grass, runway, taxiway, apron, markings) is ONE flat
    planar mesh partitioned into material regions, with holes cut under
    rectangular building footprints,
  * windows/doors are panels of the wall itself (not decals in front of it),
  * stacked round parts (tower, tanks, trees) are single lathed profiles
    without internal caps,
  * parts that touch never share coplanar faces.
"""
import math
import os
import random

import bmesh
import bpy
from mathutils import Matrix, Vector
from mathutils.geometry import tessellate_polygon

# --------------------------------------------------------------------------
# Materials (Principled BSDF base color -> Kd in .mtl)
# --------------------------------------------------------------------------
MATERIALS = {
    "LP_Grass":    ((0.25, 0.55, 0.20), 0.9, 0.0),
    "LP_Asphalt":  ((0.12, 0.12, 0.13), 0.9, 0.0),
    "LP_Concrete": ((0.60, 0.60, 0.58), 0.8, 0.0),
    "LP_Marking":  ((0.95, 0.95, 0.95), 0.7, 0.0),
    "LP_Yellow":   ((0.95, 0.75, 0.10), 0.7, 0.0),
    "LP_Wall":     ((0.90, 0.88, 0.82), 0.7, 0.0),
    "LP_Glass":    ((0.15, 0.35, 0.55), 0.1, 0.0),
    "LP_Roof":     ((0.30, 0.30, 0.33), 0.8, 0.0),
    "LP_Dark":     ((0.05, 0.05, 0.06), 0.8, 0.0),
    "LP_Metal":    ((0.70, 0.70, 0.72), 0.3, 1.0),
    "LP_Hangar":   ((0.45, 0.55, 0.60), 0.6, 0.0),
    "LP_Orange":   ((0.95, 0.40, 0.05), 0.7, 0.0),
    "LP_Light":    ((1.00, 0.90, 0.50), 0.5, 0.0),
    "LP_Tree":     ((0.12, 0.38, 0.12), 0.9, 0.0),
    "LP_Trunk":    ((0.35, 0.22, 0.10), 0.9, 0.0),
}
MAT_NAMES = list(MATERIALS.keys())
M = {name: i for i, name in enumerate(MAT_NAMES)}


def make_material(name, color, roughness, metallic):
    mat = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = (*color, 1.0)
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metallic
    mat.diffuse_color = (*color, 1.0)
    return mat


# --------------------------------------------------------------------------
# Geometry helpers (all faces get correct outward winding)
# --------------------------------------------------------------------------
bm = bmesh.new()


def face(points, mat, outward):
    verts = [bm.verts.new(p) for p in points]
    f = bm.faces.new(verts)
    f.normal_update()
    if f.normal.dot(Vector(outward)) < 0.0:
        f.normal_flip()
    f.material_index = M[mat]
    f.smooth = False
    return f


def box(x0, x1, y0, y1, z0, z1, mat, sides="tnsew"):
    """Axis-aligned box. sides: t=top b=bottom n=+Y s=-Y e=+X w=-X.
    Faces that would touch another part are simply left out."""
    if "t" in sides:
        face([(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)], mat, (0, 0, 1))
    if "b" in sides:
        face([(x0, y0, z0), (x0, y1, z0), (x1, y1, z0), (x1, y0, z0)], mat, (0, 0, -1))
    if "s" in sides:
        face([(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)], mat, (0, -1, 0))
    if "n" in sides:
        face([(x1, y1, z0), (x0, y1, z0), (x0, y1, z1), (x1, y1, z1)], mat, (0, 1, 0))
    if "w" in sides:
        face([(x0, y1, z0), (x0, y0, z0), (x0, y0, z1), (x0, y1, z1)], mat, (-1, 0, 0))
    if "e" in sides:
        face([(x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1)], mat, (1, 0, 0))


def wall(origin, u, v, ucuts, vcuts, mat_fn, outward):
    """Planar wall split into a grid of panels; mat_fn(u, v) -> material
    name for the panel whose center is (u, v), or None for an opening."""
    o, u, v = Vector(origin), Vector(u), Vector(v)
    for i in range(len(ucuts) - 1):
        for j in range(len(vcuts) - 1):
            mat = mat_fn((ucuts[i] + ucuts[i + 1]) / 2, (vcuts[j] + vcuts[j + 1]) / 2)
            if mat is None:
                continue
            p = lambda a, b: o + u * a + v * b
            face([p(ucuts[i], vcuts[j]), p(ucuts[i + 1], vcuts[j]),
                  p(ucuts[i + 1], vcuts[j + 1]), p(ucuts[i], vcuts[j + 1])], mat, outward)


def ring_xy(x, y, r, segs, rot):
    return [(x + r * math.cos(rot + 2 * math.pi * i / segs),
             y + r * math.sin(rot + 2 * math.pi * i / segs)) for i in range(segs)]


def lathe(x, y, profile, mats, segs, cap_mat=None, rot=0.0, cap_hole=None):
    """Solid of revolution around a vertical axis at (x, y), standing on the
    ground (no bottom). profile: [(radius, z), ...] bottom to top,
    mats[i]: material of band between profile[i] and profile[i+1].
    One continuous surface: no internal caps between stacked parts.
    cap_hole: optional [(x, y)] polygon left open in the top cap
    (for something standing on it)."""
    ang = [rot + 2 * math.pi * i / segs for i in range(segs)]
    for k in range(len(profile) - 1):
        (r0, z0), (r1, z1) = profile[k], profile[k + 1]
        n_r, n_z = (z1 - z0), -(r1 - r0)          # outward normal in (r, z)
        for i in range(segs):
            a0, a1 = ang[i], ang[(i + 1) % segs]
            am = (a0 + a1) / 2
            out = (n_r * math.cos(am), n_r * math.sin(am), n_z)
            P = lambda r, a, z: (x + r * math.cos(a), y + r * math.sin(a), z)
            pts = [P(r0, a0, z0), P(r0, a1, z0), P(r1, a1, z1), P(r1, a0, z1)]
            if r0 < 1e-6:
                pts = pts[1:]
            elif r1 < 1e-6:
                pts = pts[:3]
            face(pts, mats[k], out)
    r_top, z_top = profile[-1]
    if cap_mat and r_top > 1e-6:
        top = [(px, py, z_top) for px, py in ring_xy(x, y, r_top, segs, rot)]
        if cap_hole:
            zip_loops(top, [(px, py, z_top) for px, py in cap_hole], x, y, cap_mat, (0, 0, 1))
        else:
            face(top, cap_mat, (0, 0, 1))


def frustum(matrix, r0, r1, h, segs, mat, cap0=True, cap1=True):
    """Frustum along local +Z, transformed by matrix."""
    ring = lambda r, z: [matrix @ Vector((r * math.cos(2 * math.pi * i / segs),
                                          r * math.sin(2 * math.pi * i / segs), z))
                         for i in range(segs)]
    a, b = ring(r0, 0.0), ring(r1, h)
    axis = (matrix.to_3x3() @ Vector((0, 0, 1))).normalized()
    center = matrix @ Vector((0, 0, h * 0.5))
    for i in range(segs):
        j = (i + 1) % segs
        pts = [a[i], a[j], b[j], b[i]]
        face(pts, mat, sum(pts, Vector()) / 4 - center)
    if cap0:
        face(a, mat, -axis)
    if cap1:
        face(b, mat, axis)


# --------------------------------------------------------------------------
# Ground: one planar mesh partitioned by axis-aligned rectangles
# --------------------------------------------------------------------------
def build_ground(rects, bounds):
    """rects: [(x0, x1, y0, y1, mat_or_None)], later entries win.
    None = hole (building footprint). Builds a grid from all rectangle edges,
    assigns each cell a material, then merges coplanar same-material cells."""
    gx0, gx1, gy0, gy1 = bounds
    xs = sorted({gx0, gx1, *[c for r in rects for c in r[0:2] if gx0 < c < gx1]})
    ys = sorted({gy0, gy1, *[c for r in rects for c in r[2:4] if gy0 < c < gy1]})
    grid = {}

    def vert(i, j):
        if (i, j) not in grid:
            grid[(i, j)] = bm.verts.new((xs[i], ys[j], 0.0))
        return grid[(i, j)]

    faces = []
    for i in range(len(xs) - 1):
        cx = (xs[i] + xs[i + 1]) / 2
        for j in range(len(ys) - 1):
            cy = (ys[j] + ys[j + 1]) / 2
            mat = "LP_Grass"
            for x0, x1, y0, y1, m in rects:
                if x0 < cx < x1 and y0 < cy < y1:
                    mat = m
            if mat is None:
                continue
            f = bm.faces.new((vert(i, j), vert(i + 1, j), vert(i + 1, j + 1), vert(i, j + 1)))
            f.material_index = M[mat]
            f.smooth = False
            f.normal_update()                 # dissolve_limit needs normals
            faces.append(f)
    edges = list({e for f in faces for e in f.edges})
    verts = list({v for f in faces for v in f.verts})
    bmesh.ops.dissolve_limit(bm, angle_limit=math.radians(0.5), verts=verts, edges=edges,
                             delimit={"MATERIAL"})


def zip_loops(outer, inner, cx, cy, mat, normal):
    """Triangulates the ring between two nested, star-shaped (around cx, cy)
    vertex loops lying in one plane."""
    angle = lambda p: math.atan2(p[1] - cy, p[0] - cx) % (2 * math.pi)
    outer = sorted((Vector(p) for p in outer), key=angle)
    inner = sorted((Vector(p) for p in inner), key=angle)
    pts = outer + inner
    for tri in tessellate_polygon([outer, inner]):   # polygon with a hole
        face([pts[k] for k in tri], mat, normal)


def round_hole_fill(cx, cy, half, footprint, mat="LP_Grass"):
    """Fills the square ground hole (cx±half, cy±half) up to the footprint
    polygon of a round object standing there, so there is no ground under
    the object. Uses the hole's real boundary vertices (incl. ones added by
    crossing grid lines) so the result stays conforming."""
    eps = 1e-5
    on_border = lambda v: (abs(v.co.z) < eps and v.link_faces and
                           cx - half - eps <= v.co.x <= cx + half + eps and
                           cy - half - eps <= v.co.y <= cy + half + eps and
                           (abs(abs(v.co.x - cx) - half) < eps or abs(abs(v.co.y - cy) - half) < eps))
    outer = [v.co.copy() for v in bm.verts if on_border(v)]
    zip_loops(outer, [(x, y, 0.0) for x, y in footprint], cx, cy, mat, (0, 0, 1))


def fix_t_junctions(eps=1e-4):
    """Splits every edge that has a foreign vertex lying on it, then welds,
    so parts that touch share vertices instead of forming T-junctions."""
    cell = 2.0
    key = lambda co: (int(math.floor(co.x / cell)), int(math.floor(co.y / cell)),
                      int(math.floor(co.z / cell)))
    for _ in range(50):
        grid = {}
        for v in bm.verts:
            grid.setdefault(key(v.co), []).append(v)
        splits = []
        for e in bm.edges:
            a, b = e.verts[0].co, e.verts[1].co
            d = b - a
            L2 = d.length_squared
            if L2 < eps * eps:
                continue
            lo, hi = key(Vector(map(min, a, b))), key(Vector(map(max, a, b)))
            best = None
            for ix in range(lo[0], hi[0] + 1):
                for iy in range(lo[1], hi[1] + 1):
                    for iz in range(lo[2], hi[2] + 1):
                        for v in grid.get((ix, iy, iz), ()):
                            if v in e.verts:
                                continue
                            t = (v.co - a).dot(d) / L2
                            if t <= 1e-6 or t >= 1 - 1e-6:
                                continue
                            if (a + d * t - v.co).length < eps and (best is None or t < best[0]):
                                best = (t, v.co.copy())
            if best:
                splits.append((e, best))
        if not splits:
            return
        for e, (t, co) in splits:
            _, nv = bmesh.utils.edge_split(e, e.verts[0], t)
            nv.co = co
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=eps)
    raise RuntimeError("T-junction fix did not converge")


# --------------------------------------------------------------------------
# Layout (meters)
# --------------------------------------------------------------------------
RW_HALF_LEN, RW_HALF_W = 80.0, 7.0
TX0, TX1, TY0, TY1 = 10.0, 50.0, -70.0, -58.0          # terminal footprint
HX, HY0, HY1, HR, HSEGS = -30.0, -50.0, -32.0, 9.0, 8   # hangar
PILLAR = (34.3, 35.7, -51.0, -50.3)                     # jet bridge pillar
WS_X, WS_Y, WS_H = -62.0, 14.0, 5.0                     # windsock pole
LIGHT_H = 0.15
TOWER = (58.0, -66.0, 1.8, 8, math.pi / 8)               # x, y, base r, segs, rot
TANKS = [(-56.0, -64.0), (-50.0, -64.0)]
TANK_R, TANK_SEGS = 2.2, 8
TREE_SEGS = 6


def tree_layout():
    rng = random.Random(7)
    placed = []
    while len(placed) < 28:
        x, y = rng.uniform(-115, 115), rng.uniform(-85, 65)
        if -95 < x < 95 and -14 < y < 14:       # runway strip
            continue
        if -60 < x < 70 and -78 < y < -8:       # apron / buildings
            continue
        if -70 < x < -54 and 8 < y < 20:        # windsock
            continue
        s = rng.uniform(0.8, 1.4)
        if any(math.hypot(x - px, y - py) < 1.6 * (s + ps) + 0.5 for px, py, ps, _ in placed):
            continue                            # crowns must not intersect
        placed.append((x, y, s, rng.uniform(0, math.pi)))
    return placed


TREES = tree_layout()


def round_footprints():
    """(cx, cy, square_hole_half_size, footprint polygon) of round objects."""
    tx, ty, tr, tsegs, trot = TOWER
    yield tx, ty, tr + 0.8, ring_xy(tx, ty, tr, tsegs, trot)
    for fx, fy in TANKS:
        yield fx, fy, TANK_R + 0.6, ring_xy(fx, fy, TANK_R, TANK_SEGS, 0.0)
    for x, y, s, rot in TREES:
        yield x, y, 0.25 * s + 0.6, ring_xy(x, y, 0.25 * s, TREE_SEGS, rot)


def light_positions():
    for i in range(17):
        for ly in (-RW_HALF_W - 0.8, RW_HALF_W + 0.8):
            yield -RW_HALF_LEN + i * 10.0, ly


def ground():
    r = []
    add = lambda x0, x1, y0, y1, m: r.append((min(x0, x1), max(x0, x1), min(y0, y1), max(y0, y1), m))

    # Paved areas
    add(-RW_HALF_LEN, RW_HALF_LEN, -RW_HALF_W, RW_HALF_W, "LP_Asphalt")
    add(16, 24, -25, -RW_HALF_W, "LP_Asphalt")
    add(-48, 62, -56, -25, "LP_Concrete")

    # Runway markings
    for s in (-1, 1):
        for k in range(6):
            y = -5.5 + k * 2.2 if k < 3 else -5.5 + k * 2.2 + 0.4
            add(s * (RW_HALF_LEN - 6.0), s * (RW_HALF_LEN - 2.0), y, y + 0.9, "LP_Marking")
        add(s * 50.0, s * 56.0, 2.5, 4.0, "LP_Marking")
        add(s * 50.0, s * 56.0, -4.0, -2.5, "LP_Marking")
    x = -66.0
    while x < 66.0:
        add(x, x + 4.0, -0.2, 0.2, "LP_Marking")
        x += 8.0
    for y in (-RW_HALF_W + 0.4, RW_HALF_W - 0.7):
        add(-RW_HALF_LEN + 1, RW_HALF_LEN - 1, y, y + 0.3, "LP_Marking")

    # Taxiway / apron markings
    add(19.85, 20.15, -25, -RW_HALF_W, "LP_Yellow")
    add(16.5, 23.5, -11.0, -10.6, "LP_Yellow")
    add(16.5, 23.5, -10.2, -9.8, "LP_Yellow")
    add(-30, 50, -26.85, -26.55, "LP_Yellow")
    for sx in (20, 35, 50):
        add(sx - 0.15, sx + 0.15, -52, -26.55, "LP_Yellow")
        add(sx - 3.0, sx + 3.0, -52.3, -52.0, "LP_Yellow")
    add(-30.15, -29.85, -32, -26.55, "LP_Yellow")

    # Holes under rectangular footprints (walls stand on the hole border)
    add(TX0, TX1, TY0, TY1, None)
    add(HX - HR, HX + HR, HY0, HY1, None)
    add(*PILLAR, None)
    add(WS_X - 0.06, WS_X + 0.06, WS_Y - 0.06, WS_Y + 0.06, None)
    for lx, ly in light_positions():
        add(lx - LIGHT_H, lx + LIGHT_H, ly - LIGHT_H, ly + LIGHT_H, None)
    footprints = list(round_footprints())
    for cx, cy, half, _ in footprints:
        add(cx - half, cx + half, cy - half, cy + half, None)

    build_ground(r, (-120, 120, -90, 70))
    for cx, cy, half, poly in footprints:
        round_hole_fill(cx, cy, half, poly)


def terminal():
    doors = ((10.5, 13.5), (26.5, 29.5))     # u ranges on front wall
    bridge_u, bridge_v = (24.0, 26.0), (2.2, 4.4)

    def front(u, v):
        if bridge_u[0] < u < bridge_u[1] and bridge_v[0] < v < bridge_v[1]:
            return None                       # opening for jet bridge
        if any(a < u < b for a, b in doors) and v < 1.8:
            return "LP_Dark"
        if 1 < u < 39 and 2 < v < 4.8:
            return "LP_Glass"
        return "LP_Wall"

    W = TX1 - TX0
    D = TY1 - TY0
    wall((TX0, TY1, 0), (1, 0, 0), (0, 0, 1),
         [0, 1, 10.5, 13.5, 24, 26, 26.5, 29.5, 39, W], [0, 1.8, 2, 2.2, 4.4, 4.8, 6],
         front, (0, 1, 0))
    wall((TX0, TY0, 0), (1, 0, 0), (0, 0, 1), [0, W], [0, 6],
         lambda u, v: "LP_Wall", (0, -1, 0))
    end = lambda u, v: "LP_Glass" if 1 < u < D - 1 and 2 < v < 4.8 else "LP_Wall"
    for ex, n in ((TX0, -1), (TX1, 1)):
        wall((ex, TY0, 0), (0, 1, 0), (0, 0, 1), [0, 1, D - 1, D], [0, 2, 4.8, 6], end, (n, 0, 0))

    # Roof slab; its underside is split exactly along the wall tops so the
    # middle panel closes the building (walls share its edges)
    box(TX0 - 1, TX1 + 1, TY0 - 1, TY1 + 1.5, 6.0, 6.5, "LP_Roof", sides="tnsew")
    wall((0, 0, 6.0), (1, 0, 0), (0, 1, 0), [TX0 - 1, TX0, TX1, TX1 + 1],
         [TY0 - 1, TY0, TY1, TY1 + 1.5], lambda u, v: "LP_Roof", (0, 0, -1))

    # Jet bridge: plugs into the wall opening (no face at the wall),
    # underside has an opening where the pillar meets it
    bx0, bx1 = TX0 + bridge_u[0], TX0 + bridge_u[1]
    px0, px1, py0, py1 = PILLAR
    box(bx0, bx1, TY1, -50.0, bridge_v[0], bridge_v[1], "LP_Metal", sides="tnew")
    wall((0, 0, bridge_v[0]), (1, 0, 0), (0, 1, 0), [bx0, px0, px1, bx1], [TY1, py0, py1, -50.0],
         lambda u, v: None if (px0 < u < px1 and py0 < v < py1) else "LP_Metal", (0, 0, -1))
    box(*PILLAR, 0.0, bridge_v[0], "LP_Dark", sides="nsew")


def control_tower():
    cx, cy, r, segs, rot = TOWER
    a = 0.08                                   # antenna half size
    lathe(cx, cy,
          [(r, 0.0), (r, 14.0), (3.0, 15.0), (3.0, 17.5), (3.4, 17.5), (3.4, 18.0)],
          ["LP_Wall", "LP_Wall", "LP_Glass", "LP_Roof", "LP_Roof"],
          segs, cap_mat="LP_Roof", rot=rot,
          cap_hole=[(cx - a, cy - a), (cx + a, cy - a), (cx + a, cy + a), (cx - a, cy + a)])
    box(cx - a, cx + a, cy - a, cy + a, 18.0, 21.0, "LP_Metal")


def hangar():
    arc = [(HX + HR * math.cos(math.pi * i / HSEGS), round(HR * math.sin(math.pi * i / HSEGS), 6))
           for i in range(HSEGS + 1)]
    for i in range(HSEGS):
        (ax, az), (bx, bz) = arc[i], arc[i + 1]
        out = ((ax + bx) / 2 - HX, 0, (az + bz) / 2)
        face([(ax, HY0, az), (bx, HY0, bz), (bx, HY1, bz), (ax, HY1, az)], "LP_Hangar", out)
    face([(x, HY0, z) for x, z in arc], "LP_Hangar", (0, -1, 0))
    # Front wall with a door-shaped notch, door fills the notch exactly
    dw, dh = 6.0, 5.5
    face([(x, HY1, z) for x, z in arc] +
         [(HX - dw, HY1, 0.0), (HX - dw, HY1, dh), (HX + dw, HY1, dh), (HX + dw, HY1, 0.0)],
         "LP_Hangar", (0, 1, 0))
    face([(HX - dw, HY1, 0.0), (HX + dw, HY1, 0.0), (HX + dw, HY1, dh), (HX - dw, HY1, dh)],
         "LP_Dark", (0, 1, 0))


def fuel_tanks():
    for fx, fy in TANKS:
        lathe(fx, fy, [(TANK_R, 0.0), (TANK_R, 4.0), (0.6, 4.8), (0.6, 4.9)],
              ["LP_Wall", "LP_Metal", "LP_Metal"], TANK_SEGS, cap_mat="LP_Metal")


def windsock():
    box(WS_X - 0.06, WS_X + 0.06, WS_Y - 0.06, WS_Y + 0.06, 0.0, WS_H, "LP_Metal")
    # Sock starts 2 cm from the pole face (no intersection with the pole)
    base = Matrix.Translation((WS_X + 0.08, WS_Y, WS_H - 0.5)) @ Matrix.Rotation(math.pi / 2, 4, "Y")
    radii = [0.45, 0.37, 0.29, 0.21]
    for k in range(3):
        frustum(base @ Matrix.Translation((0, 0, k * 1.0)), radii[k], radii[k + 1], 1.0, 6,
                "LP_Orange" if k % 2 == 0 else "LP_Marking", cap0=(k == 0), cap1=(k == 2))


def runway_lights():
    for lx, ly in light_positions():
        box(lx - LIGHT_H, lx + LIGHT_H, ly - LIGHT_H, ly + LIGHT_H, 0.0, 0.35, "LP_Light")


def trees():
    for x, y, s, rot in TREES:
        lathe(x, y,
              [(0.25 * s, 0.0), (0.25 * s, 1.2 * s), (1.6 * s, 1.2 * s), (1.0 * s, 2.8 * s),
               (1.2 * s, 2.8 * s), (0.0, 5.0 * s)],
              ["LP_Trunk", "LP_Tree", "LP_Tree", "LP_Tree", "LP_Tree"],
              TREE_SEGS, rot=rot)


def planar_uvs(bm_, scale=0.1):
    uv = bm_.loops.layers.uv.verify()
    for f in bm_.faces:
        n = f.normal
        ax = max(range(3), key=lambda i: abs(n[i]))
        u_i, v_i = [(1, 2), (0, 2), (0, 1)][ax]
        for loop in f.loops:
            co = loop.vert.co
            loop[uv].uv = (co[u_i] * scale, co[v_i] * scale)


def main():
    ground()
    terminal()
    control_tower()
    hangar()
    fuel_tanks()
    windsock()
    runway_lights()
    trees()
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4)
    fix_t_junctions()
    bmesh.ops.triangulate(bm, faces=bm.faces, quad_method="BEAUTY", ngon_method="BEAUTY")
    planar_uvs(bm)

    # Replace previous result if re-run
    old = bpy.data.objects.get("Airport")
    if old:
        bpy.data.objects.remove(old, do_unlink=True)
    old_mesh = bpy.data.meshes.get("Airport")
    if old_mesh:
        bpy.data.meshes.remove(old_mesh)
    for o in list(bpy.data.objects):
        o.select_set(False)

    mesh = bpy.data.meshes.new("Airport")
    bm.to_mesh(mesh)
    bm.free()
    for name in MAT_NAMES:
        color, rough, metal = MATERIALS[name]
        mesh.materials.append(make_material(name, color, rough, metal))
    for mat in list(bpy.data.materials):
        if mat.users == 0:
            bpy.data.materials.remove(mat)

    obj = bpy.data.objects.new("Airport", mesh)
    coll = bpy.data.collections.get("Collection") or bpy.context.scene.collection
    coll.objects.link(obj)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj

    here = os.path.dirname(bpy.data.filepath) if bpy.data.filepath else os.path.dirname(__file__)
    out_dir = os.path.join(here, "out")
    os.makedirs(out_dir, exist_ok=True)
    bpy.ops.wm.obj_export(
        filepath=os.path.join(out_dir, "airport.obj"),
        export_selected_objects=True,
        export_triangulated_mesh=True,
        export_uv=True,
        export_normals=True,
        export_materials=True,
        apply_modifiers=True,
        forward_axis="NEGATIVE_Z",
        up_axis="Y",
    )
    if bpy.data.filepath:
        bpy.ops.wm.save_mainfile()
    print(f"Airport: {len(mesh.polygons)} faces, {len(mesh.vertices)} verts")


main()
