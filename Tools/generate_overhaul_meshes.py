#!/usr/bin/env python3
"""
Generates 25 sculpted, beveled, multi-material sci-fi StaticMesh .obj/.mtl assets for Ascension
into Saved/GeneratedAssets/Meshes/ with clean normals, planar/box UVs, and material slot groups:
  - Gunmetal      (dark brushed gunmetal armor/structure)
  - Carbon        (matte dark carbon recessed panels/grips)
  - Titanium      (worn light titanium trim/edges/blade steel)
  - Hazard        (industrial yellow/orange hazard striping)
  - CyanEmissive  (muted cyan chevron/visor/katana edge glow, Lumen-safe)
  - OrangeEmissive(muted orange grapple/reactor/beacon glow, Lumen-safe)
"""

import math
import os

MATERIALS = [
    ("Gunmetal", (0.14, 0.16, 0.19)),
    ("Carbon", (0.05, 0.06, 0.07)),
    ("Titanium", (0.42, 0.45, 0.49)),
    ("Hazard", (0.82, 0.52, 0.06)),
    ("CyanEmissive", (0.12, 0.88, 0.98)),
    ("OrangeEmissive", (0.98, 0.46, 0.08)),
]


def v_sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def v_add(a, b):
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def v_mul(a, s):
    return (a[0] * s, a[1] * s, a[2] * s)


def v_cross(a, b):
    return (
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    )


def v_norm(a):
    l = math.sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2])
    if l < 1e-8:
        return (0.0, 0.0, 1.0)
    return (a[0] / l, a[1] / l, a[2] / l)


def rot_z(pt, deg):
    r = math.radians(deg)
    c, s = math.cos(r), math.sin(r)
    return (pt[0] * c - pt[1] * s, pt[0] * s + pt[1] * c, pt[2])


def rot_y(pt, deg):
    r = math.radians(deg)
    c, s = math.cos(r), math.sin(r)
    return (pt[0] * c + pt[2] * s, pt[1], -pt[0] * s + pt[2] * c)


def rot_x(pt, deg):
    r = math.radians(deg)
    c, s = math.cos(r), math.sin(r)
    return (pt[0], pt[1] * c - pt[2] * s, pt[1] * s + pt[2] * c)


class ObjBuilder:
    """Builds multi-material Wavefront OBJ geometry in centimeters (1 unit = 1 cm)."""

    def __init__(self, name: str):
        self.name = name
        self.verts = []
        self.uvs = []
        self.norms = []
        self.faces_by_mat = {m[0]: [] for m in MATERIALS}

    def add_poly(self, pts, mat: str = "Gunmetal", uv_scale: float = 0.01):
        """Adds a convex polygon (3 or 4+ points) with flat/bevel face normal and automatic box UVs."""
        if len(pts) < 3:
            return
        n = v_norm(v_cross(v_sub(pts[1], pts[0]), v_sub(pts[2], pts[0])))
        ax, ay, az = abs(n[0]), abs(n[1]), abs(n[2])

        v_indices = []
        vt_indices = []
        self.norms.append(n)
        vn_idx = len(self.norms)

        for p in pts:
            self.verts.append(p)
            v_indices.append(len(self.verts))
            if az >= ax and az >= ay:
                uv = (p[0] * uv_scale, p[1] * uv_scale)
            elif ax >= ay:
                uv = (p[1] * uv_scale, p[2] * uv_scale)
            else:
                uv = (p[0] * uv_scale, p[2] * uv_scale)
            self.uvs.append(uv)
            vt_indices.append(len(self.uvs))

        bucket = self.faces_by_mat.setdefault(mat, [])
        for i in range(1, len(pts) - 1):
            bucket.append((
                (v_indices[0], vt_indices[0], vn_idx),
                (v_indices[i], vt_indices[i], vn_idx),
                (v_indices[i + 1], vt_indices[i + 1], vn_idx),
            ))

    def add_chamfered_box(self, center, size, bevel: float, mat_main: str = "Gunmetal", mat_bevel: str = None):
        """
        Creates a true 26-face 3D beveled box (6 main faces + 12 edge chamfers + 8 corner tris)
        so edges catch specular highlights cleanly in Lumen.
        """
        cx, cy, cz = center
        hx, hy, hz = size[0] * 0.5, size[1] * 0.5, size[2] * 0.5
        b = min(bevel, hx * 0.42, hy * 0.42, hz * 0.42)
        mb = mat_bevel if mat_bevel else mat_main

        if b <= 1e-4:
            # Standard 6-face box
            x0, x1 = cx - hx, cx + hx
            y0, y1 = cy - hy, cy + hy
            z0, z1 = cz - hz, cz + hz
            self.add_poly([(x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1)], mat_main)
            self.add_poly([(x0, y1, z0), (x0, y0, z0), (x0, y0, z1), (x0, y1, z1)], mat_main)
            self.add_poly([(x1, y1, z0), (x0, y1, z0), (x0, y1, z1), (x1, y1, z1)], mat_main)
            self.add_poly([(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)], mat_main)
            self.add_poly([(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)], mat_main)
            self.add_poly([(x0, y1, z0), (x1, y1, z0), (x1, y0, z0), (x0, y0, z0)], mat_main)
            return

        ix, iy, iz = hx - b, hy - b, hz - b

        def corner_pt(sx, sy, sz, axis_push):
            px = cx + sx * (hx if axis_push == 0 else ix)
            py = cy + sy * (hy if axis_push == 1 else iy)
            pz = cz + sz * (hz if axis_push == 2 else iz)
            return (px, py, pz)

        # 6 Primary faces
        # +X / -X
        self.add_poly([corner_pt(1, -1, -1, 0), corner_pt(1, 1, -1, 0), corner_pt(1, 1, 1, 0), corner_pt(1, -1, 1, 0)], mat_main)
        self.add_poly([corner_pt(-1, 1, -1, 0), corner_pt(-1, -1, -1, 0), corner_pt(-1, -1, 1, 0), corner_pt(-1, 1, 1, 0)], mat_main)
        # +Y / -Y
        self.add_poly([corner_pt(1, 1, -1, 1), corner_pt(-1, 1, -1, 1), corner_pt(-1, 1, 1, 1), corner_pt(1, 1, 1, 1)], mat_main)
        self.add_poly([corner_pt(-1, -1, -1, 1), corner_pt(1, -1, -1, 1), corner_pt(1, -1, 1, 1), corner_pt(-1, -1, 1, 1)], mat_main)
        # +Z / -Z
        self.add_poly([corner_pt(-1, -1, 1, 2), corner_pt(1, -1, 1, 2), corner_pt(1, 1, 1, 2), corner_pt(-1, 1, 1, 2)], mat_main)
        self.add_poly([corner_pt(-1, 1, -1, 2), corner_pt(1, 1, -1, 2), corner_pt(1, -1, -1, 2), corner_pt(-1, -1, -1, 2)], mat_main)

        # 4 Vertical XY edge chamfers
        self.add_poly([corner_pt(1, 1, -1, 0), corner_pt(1, 1, -1, 1), corner_pt(1, 1, 1, 1), corner_pt(1, 1, 1, 0)], mb)
        self.add_poly([corner_pt(-1, 1, -1, 1), corner_pt(-1, 1, -1, 0), corner_pt(-1, 1, 1, 0), corner_pt(-1, 1, 1, 1)], mb)
        self.add_poly([corner_pt(-1, -1, -1, 0), corner_pt(-1, -1, -1, 1), corner_pt(-1, -1, 1, 1), corner_pt(-1, -1, 1, 0)], mb)
        self.add_poly([corner_pt(1, -1, -1, 1), corner_pt(1, -1, -1, 0), corner_pt(1, -1, 1, 0), corner_pt(1, -1, 1, 1)], mb)

        # 4 Top Z=+1 edge chamfers
        self.add_poly([corner_pt(1, -1, 1, 0), corner_pt(1, 1, 1, 0), corner_pt(1, 1, 1, 2), corner_pt(1, -1, 1, 2)], mb)
        self.add_poly([corner_pt(-1, 1, 1, 0), corner_pt(-1, -1, 1, 0), corner_pt(-1, -1, 1, 2), corner_pt(-1, 1, 1, 2)], mb)
        self.add_poly([corner_pt(1, 1, 1, 1), corner_pt(-1, 1, 1, 1), corner_pt(-1, 1, 1, 2), corner_pt(1, 1, 1, 2)], mb)
        self.add_poly([corner_pt(-1, -1, 1, 1), corner_pt(1, -1, 1, 1), corner_pt(1, -1, 1, 2), corner_pt(-1, -1, 1, 2)], mb)

        # 4 Bottom Z=-1 edge chamfers
        self.add_poly([corner_pt(1, 1, -1, 0), corner_pt(1, -1, -1, 0), corner_pt(1, -1, -1, 2), corner_pt(1, 1, -1, 2)], mb)
        self.add_poly([corner_pt(-1, -1, -1, 0), corner_pt(-1, 1, -1, 0), corner_pt(-1, 1, -1, 2), corner_pt(-1, -1, -1, 2)], mb)
        self.add_poly([corner_pt(-1, 1, -1, 1), corner_pt(1, 1, -1, 1), corner_pt(1, 1, -1, 2), corner_pt(-1, 1, -1, 2)], mb)
        self.add_poly([corner_pt(1, -1, -1, 1), corner_pt(-1, -1, -1, 1), corner_pt(-1, -1, -1, 2), corner_pt(1, -1, -1, 2)], mb)

        # 8 Corner triangles
        for sx in (-1, 1):
            for sy in (-1, 1):
                for sz in (-1, 1):
                    p0 = corner_pt(sx, sy, sz, 0)
                    p1 = corner_pt(sx, sy, sz, 1)
                    p2 = corner_pt(sx, sy, sz, 2)
                    if sx * sy * sz > 0:
                        self.add_poly([p0, p1, p2], mb)
                    else:
                        self.add_poly([p0, p2, p1], mb)

    def add_lathe(self, center, axis: str, segments: int, profile_rz, mat: str = "Gunmetal", cap_start: bool = True, cap_end: bool = True):
        """Revolves a (radius, height) profile around X, Y, or Z axis."""
        cx, cy, cz = center

        def to_world(r, h, ang):
            ca, sa = math.cos(ang), math.sin(ang)
            if axis == "Z":
                return (cx + r * ca, cy + r * sa, cz + h)
            elif axis == "X":
                return (cx + h, cy + r * ca, cz + r * sa)
            else:
                return (cx + r * sa, cy + h, cz + r * ca)

        rings = []
        for r, h in profile_rz:
            ring = [to_world(r, h, TWO_PI * i / segments) for i in range(segments)]
            rings.append((r, h, ring))

        for k in range(len(rings) - 1):
            _, _, r0 = rings[k]
            _, _, r1 = rings[k + 1]
            for i in range(segments):
                ni = (i + 1) % segments
                self.add_poly([r0[i], r0[ni], r1[ni], r1[i]], mat)

        if cap_start and rings[0][0] > 1e-4:
            self.add_poly(list(reversed(rings[0][2])), mat)
        if cap_end and rings[-1][0] > 1e-4:
            self.add_poly(rings[-1][2], mat)

    def add_tube_ring(self, center, axis: str, major_r: float, minor_r: float, seg_major: int, seg_minor: int, mat: str = "Gunmetal"):
        """Builds an octagonal/polygonal torus ring."""
        cx, cy, cz = center
        rings = []
        for i in range(seg_major):
            ang = TWO_PI * i / seg_major
            ca, sa = math.cos(ang), math.sin(ang)
            ring = []
            for j in range(seg_minor):
                phi = TWO_PI * j / seg_minor
                r = major_r + minor_r * math.cos(phi)
                h = minor_r * math.sin(phi)
                if axis == "Z":
                    ring.append((cx + r * ca, cy + r * sa, cz + h))
                elif axis == "X":
                    ring.append((cx + h, cy + r * ca, cz + r * sa))
                else:
                    ring.append((cx + r * sa, cy + h, cz + r * ca))
            rings.append(ring)

        for i in range(seg_major):
            ni = (i + 1) % seg_major
            for j in range(seg_minor):
                nj = (j + 1) % seg_minor
                self.add_poly([rings[i][j], rings[ni][j], rings[ni][nj], rings[i][nj]], mat)

    def add_extruded_poly_y(self, poly_xz, y0: float, y1: float, mat: str = "Gunmetal"):
        """Extrudes a 2D (x, z) CCW polygon along Y from y0 to y1."""
        front = [(x, y0, z) for (x, z) in poly_xz]
        back = [(x, y1, z) for (x, z) in poly_xz]
        self.add_poly(list(reversed(front)), mat)
        self.add_poly(back, mat)
        n = len(poly_xz)
        for i in range(n):
            ni = (i + 1) % n
            self.add_poly([front[i], front[ni], back[ni], back[i]], mat)

    def save(self, out_dir: str, mtl_filename: str = "AscensionKit.mtl"):
        obj_path = os.path.join(out_dir, f"{self.name}.obj")
        lines = [
            f"# Ascension Procedural Sculpted Mesh: {self.name}",
            f"mtllib {mtl_filename}",
            f"o {self.name}",
        ]
        # Note: UE5 Interchange OBJ maps (X, Y, Z) -> UE axes; write clean precision floats.
        for vx, vy, vz in self.verts:
            lines.append(f"v {vx:.4f} {vy:.4f} {vz:.4f}")
        for u, v in self.uvs:
            lines.append(f"vt {u:.4f} {v:.4f}")
        for nx, ny, nz in self.norms:
            lines.append(f"vn {nx:.4f} {ny:.4f} {nz:.4f}")

        lines.append(f"g {self.name}")
        for mat_name, _ in MATERIALS:
            tris = self.faces_by_mat.get(mat_name, [])
            if not tris:
                continue
            lines.append(f"usemtl {mat_name}")
            for (v0, t0, n0), (v1, t1, n1), (v2, t2, n2) in tris:
                lines.append(f"f {v0}/{t0}/{n0} {v1}/{t1}/{n1} {v2}/{t2}/{n2}")

        with open(obj_path, "w", encoding="utf-8") as f:
            f.write("\n".join(lines) + "\n")
        return obj_path


TWO_PI = 2.0 * math.pi


def write_shared_mtl(out_dir: str, mtl_filename: str = "AscensionKit.mtl"):
    lines = ["# Ascension Shared Material Slots"]
    for name, (r, g, b) in MATERIALS:
        lines.extend([
            f"newmtl {name}",
            f"Kd {r:.3f} {g:.3f} {b:.3f}",
            "Ks 0.500 0.500 0.500",
            "Ns 64.0",
            "d 1.0",
            "",
        ])
    with open(os.path.join(out_dir, mtl_filename), "w", encoding="utf-8") as f:
        f.write("\n".join(lines))


# ---------------------------------------------------------------------------
# 1. FIRST-PERSON SCI-FI KATANA
# ---------------------------------------------------------------------------

def build_katana():
    b = ObjBuilder("SM_AscensionKatana")
    # Pivot at (0,0,0) right inside the upper grip; blade extends upward along +Z (74 cm) with subtle forward curve (+X)
    # Tsuka Grip (-22..0 cm Z)
    b.add_chamfered_box((-0.4, 0.0, -11.0), (3.4, 2.2, 21.0), 0.45, "Carbon", "Gunmetal")
    # Diamond wrap ribs along grip
    for i in range(7):
        gz = -20.0 + i * 2.8
        b.add_chamfered_box((-0.4, 0.0, gz), (3.8, 2.55, 1.05), 0.25, "Titanium")
    # Pommel cap (Kashira)
    b.add_chamfered_box((-0.6, 0.0, -22.5), (4.2, 2.8, 2.6), 0.55, "Titanium", "CyanEmissive")
    # Angled Hexagonal Tsuba Handguard
    b.add_lathe((0.0, 0.0, 0.4), "Z", 6, [(0.1, -0.7), (5.6, -0.7), (6.0, 0.0), (5.6, 0.7), (0.1, 0.7)], "Gunmetal")
    b.add_tube_ring((0.0, 0.0, 0.4), "Z", 5.8, 0.45, 6, 6, "CyanEmissive")
    # Habaki blade collar
    b.add_chamfered_box((0.2, 0.0, 2.6), (3.6, 1.7, 3.4), 0.3, "Hazard", "Titanium")

    # Curved multi-segment beveled katana blade (Z = 4..76 cm, curving gently along +X with glowing Cyan cutting edge)
    segs = 14
    z_start, z_end = 4.0, 76.0
    rings_steel = []
    rings_edge = []
    for s in range(segs + 1):
        u = s / float(segs)
        z = z_start + (z_end - z_start) * u
        curve_x = (u ** 1.85) * 4.8  # Sori curvature
        taper = 1.0 - 0.52 * (u ** 2.4)
        if u > 0.90:
            kissaki = (1.0 - u) / 0.10
            taper *= max(0.08, kissaki)
        spine_x = curve_x - 1.45 * taper
        mid_x = curve_x + 0.55 * taper
        edge_x = curve_x + 1.55 * taper
        edge_tip_x = curve_x + 1.95 * taper
        half_thick = 0.42 * taper
        groove_thick = 0.22 * taper

        # Main titanium/carbon spine cross-section (6-vertex beveled profile)
        rings_steel.append([
            (spine_x, -half_thick * 0.75, z),
            (spine_x, half_thick * 0.75, z),
            (mid_x, half_thick, z),
            (edge_x, half_thick * 0.32, z),
            (edge_x, -half_thick * 0.32, z),
            (mid_x, -half_thick, z),
        ])
        # Glowing cyan plasma edge strip along cutting front
        rings_edge.append([
            (edge_x, -half_thick * 0.30, z),
            (edge_x, half_thick * 0.30, z),
            (edge_tip_x, 0.03 * taper, z),
            (edge_tip_x, -0.03 * taper, z),
        ])
        # Fuller blood-groove accent strips on sides
        if 0.06 <= u < 0.78:
            b.add_chamfered_box((curve_x - 0.35 * taper, half_thick * 0.92, z), (0.65 * taper, 0.18, 4.4), 0.04, "Carbon")
            b.add_chamfered_box((curve_x - 0.35 * taper, -half_thick * 0.92, z), (0.65 * taper, 0.18, 4.4), 0.04, "Carbon")

    for s in range(segs):
        r0, r1 = rings_steel[s], rings_steel[s + 1]
        m = len(r0)
        for j in range(m):
            nj = (j + 1) % m
            b.add_poly([r0[j], r0[nj], r1[nj], r1[j]], "Titanium")
        e0, e1 = rings_edge[s], rings_edge[s + 1]
        me = len(e0)
        for j in range(me):
            nj = (j + 1) % me
            b.add_poly([e0[j], e0[nj], e1[nj], e1[j]], "CyanEmissive")

    b.add_poly(rings_steel[-1], "Titanium")
    b.add_poly(rings_edge[-1], "CyanEmissive")
    return b


# ---------------------------------------------------------------------------
# 2. MODULAR SCI-FI FACILITY KIT
# ---------------------------------------------------------------------------

def build_wallrun_panel():
    """400 x 24 x 260 cm beveled bulkhead with grip ribs and 3 glowing cyan '>' chevrons."""
    b = ObjBuilder("SM_WallRunPanel")
    # Main recessed carbon core & heavy gunmetal backing
    b.add_chamfered_box((0.0, 0.0, 0.0), (400.0, 18.0, 260.0), 4.0, "Carbon", "Gunmetal")
    # Top & bottom armored frame rails
    b.add_chamfered_box((0.0, 0.0, 118.0), (402.0, 26.0, 26.0), 4.5, "Gunmetal", "Titanium")
    b.add_chamfered_box((0.0, 0.0, -118.0), (402.0, 26.0, 26.0), 4.5, "Gunmetal", "Titanium")
    # End vertical frame pillars
    b.add_chamfered_box((-188.0, 0.0, 0.0), (24.0, 25.0, 220.0), 3.5, "Gunmetal", "Titanium")
    b.add_chamfered_box((188.0, 0.0, 0.0), (24.0, 25.0, 220.0), 3.5, "Gunmetal", "Titanium")
    # Horizontal armored grip ribs
    for rz in (-72.0, 72.0):
        b.add_chamfered_box((0.0, 0.0, rz), (355.0, 22.0, 12.0), 2.5, "Gunmetal")
    # 3 Recessed Glowing Cyan Directional Chevrons ('>' on BOTH +Y and -Y faces so panel works on Left OR Right walls!)
    chevron_xs = (-105.0, 0.0, 105.0)
    for cx in chevron_xs:
        poly_xz = [
            (cx - 28.0, 44.0),
            (cx - 10.0, 44.0),
            (cx + 26.0, 0.0),
            (cx - 10.0, -44.0),
            (cx - 28.0, -44.0),
            (cx + 8.0, 0.0),
        ]
        b.add_extruded_poly_y(poly_xz, -11.5, 11.5, "CyanEmissive")
    # Subtle top/bottom cyan trim lines
    b.add_chamfered_box((0.0, 0.0, 102.0), (352.0, 21.5, 3.5), 0.8, "CyanEmissive")
    b.add_chamfered_box((0.0, 0.0, -102.0), (352.0, 21.5, 3.5), 0.8, "CyanEmissive")
    return b


def build_wallclimb_panel():
    """220 x 26 x 260 cm vertical climb wall with 6 glowing cyan horizontal grip rungs and mantle lip."""
    b = ObjBuilder("SM_WallClimbPanel")
    b.add_chamfered_box((0.0, 0.0, 0.0), (220.0, 20.0, 260.0), 4.0, "Carbon", "Gunmetal")
    # Heavy side guide columns
    b.add_chamfered_box((-96.0, 0.0, 0.0), (28.0, 28.0, 262.0), 4.5, "Gunmetal", "Titanium")
    b.add_chamfered_box((96.0, 0.0, 0.0), (28.0, 28.0, 262.0), 4.5, "Gunmetal", "Titanium")
    # Top mantle ledge lip with hazard stripe
    b.add_chamfered_box((0.0, 0.0, 122.0), (224.0, 30.0, 18.0), 4.0, "Titanium", "Hazard")
    # 6 Horizontal climb rungs + cyan lit recesses
    for i in range(6):
        rz = -98.0 + i * 38.0
        b.add_chamfered_box((0.0, 0.0, rz), (166.0, 26.0, 10.0), 2.2, "Gunmetal", "Titanium")
        b.add_chamfered_box((0.0, 0.0, rz + 7.5), (148.0, 23.0, 3.2), 0.6, "CyanEmissive")
    return b


def build_slide_gate_arch():
    """
    440 wide (Y) x 90 deep (X) x 300 tall (Z), base at Z=0.
    Bottom hazard crossbeam sits at Z = 116..168 cm so standing (192 cm) is blocked
    while sliding (112 cm) zips cleanly underneath!
    """
    b = ObjBuilder("SM_SlideGateArch")
    # Left & Right heavy angled support pylons
    for sy in (-1.0, 1.0):
        py = sy * 195.0
        b.add_chamfered_box((0.0, py, 20.0), (96.0, 56.0, 40.0), 6.0, "Gunmetal", "Titanium")
        b.add_chamfered_box((0.0, py, 155.0), (78.0, 44.0, 240.0), 5.0, "Gunmetal", "Carbon")
        # Warning strobe cap
        b.add_chamfered_box((0.0, py, 284.0), (54.0, 36.0, 18.0), 3.5, "OrangeEmissive")
    # Upper structural bridge header
    b.add_chamfered_box((0.0, 0.0, 258.0), (84.0, 430.0, 36.0), 5.0, "Gunmetal", "Titanium")
    # Low Slide Cross-Beam (underside strictly at Z = 118 cm!)
    b.add_chamfered_box((0.0, 0.0, 146.0), (72.0, 360.0, 56.0), 6.0, "Gunmetal", "Carbon")
    # Hazard chevron warning blocks along lower lip (Z = 118..130)
    for k in range(-3, 4):
        b.add_chamfered_box((0.0, k * 48.0, 124.0), (75.0, 28.0, 12.0), 2.0, "Hazard")
    # Glowing orange clearance laser/strip right along the underside edge
    b.add_chamfered_box((0.0, 0.0, 136.0), (76.0, 344.0, 4.0), 0.8, "OrangeEmissive")
    return b


def build_grapple_anchor_node():
    """Octagonal clamping housing with 4 mounting claws, inner core, and glowing orange beacon ring."""
    b = ObjBuilder("SM_GrappleAnchorNode")
    b.add_lathe((0.0, 0.0, 0.0), "Z", 8, [(14.0, -34.0), (42.0, -24.0), (46.0, 0.0), (42.0, 24.0), (14.0, 34.0)], "Gunmetal")
    # 4 Outer clamping brackets
    for ang in (0.0, 90.0, 180.0, 270.0):
        rad = math.radians(ang)
        bx, by = math.cos(rad) * 42.0, math.sin(rad) * 42.0
        b.add_chamfered_box((bx, by, 0.0), (22.0, 22.0, 56.0), 3.5, "Titanium", "Carbon")
    # Glowing Orange Beacon Halo Rings (horizontal + vertical gyro)
    b.add_tube_ring((0.0, 0.0, 0.0), "Z", 50.0, 5.5, 12, 6, "OrangeEmissive")
    b.add_tube_ring((0.0, 0.0, 0.0), "X", 36.0, 4.2, 10, 6, "OrangeEmissive")
    return b


def build_facility_floor_tile():
    """400 x 400 x 32 cm chamfered deck slab (top walkable surface at Z = 0)."""
    b = ObjBuilder("SM_FacilityFloorTile")
    b.add_chamfered_box((0.0, 0.0, -16.0), (400.0, 400.0, 32.0), 4.0, "Gunmetal", "Titanium")
    # Recessed dark carbon deck inlays
    for sx in (-92.0, 92.0):
        for sy in (-92.0, 92.0):
            b.add_chamfered_box((sx, sy, -1.0), (156.0, 156.0, 3.0), 0.8, "Carbon")
    # Subtle center trim cross
    b.add_chamfered_box((0.0, 0.0, -0.5), (380.0, 14.0, 2.0), 0.5, "Titanium")
    b.add_chamfered_box((0.0, 0.0, -0.5), (14.0, 380.0, 2.0), 0.5, "Titanium")
    return b


def build_cover_pillar():
    """140 x 140 x 240 cm beveled tactical cover column (base at Z = 0)."""
    b = ObjBuilder("SM_CoverPillar")
    # Flared armored base
    b.add_lathe((0.0, 0.0, 0.0), "Z", 8, [(82.0, 0.0), (82.0, 18.0), (66.0, 36.0)], "Gunmetal")
    # Main chamfered shaft
    b.add_chamfered_box((0.0, 0.0, 124.0), (112.0, 112.0, 184.0), 14.0, "Gunmetal", "Carbon")
    # 4 Vertical titanium armor ribs
    for sx, sy in ((56.0, 0.0), (-56.0, 0.0), (0.0, 56.0), (0.0, -56.0)):
        b.add_chamfered_box((sx, sy, 124.0), (18.0, 18.0, 168.0), 3.0, "Titanium")
    # Mid hazard band & top chamfered cap
    b.add_chamfered_box((0.0, 0.0, 148.0), (118.0, 118.0, 12.0), 2.5, "Hazard")
    b.add_lathe((0.0, 0.0, 212.0), "Z", 8, [(66.0, 0.0), (76.0, 14.0), (58.0, 28.0)], "Titanium")
    return b


def build_catwalk_rail():
    """400 x 18 x 105 cm industrial handrail (base at Z = 0)."""
    b = ObjBuilder("SM_CatwalkRail")
    b.add_chamfered_box((0.0, 0.0, 10.0), (400.0, 14.0, 20.0), 2.5, "Hazard", "Gunmetal")
    b.add_chamfered_box((0.0, 0.0, 58.0), (396.0, 8.0, 7.0), 1.5, "Gunmetal")
    b.add_chamfered_box((0.0, 0.0, 100.0), (402.0, 14.0, 10.0), 2.5, "Titanium")
    for px in (-185.0, -62.0, 62.0, 185.0):
        b.add_chamfered_box((px, 0.0, 52.0), (12.0, 16.0, 100.0), 2.0, "Gunmetal")
    return b


def build_overhead_truss():
    """800 x 90 x 95 cm space-frame ceiling truss with under-slung cyan light bar."""
    b = ObjBuilder("SM_OverheadTruss")
    # Upper & lower chords
    for sy in (-38.0, 38.0):
        b.add_chamfered_box((0.0, sy, 38.0), (800.0, 14.0, 14.0), 2.5, "Gunmetal")
        b.add_chamfered_box((0.0, sy, -38.0), (800.0, 14.0, 14.0), 2.5, "Gunmetal")
    # Vertical & cross struts
    for x in range(-360, 361, 120):
        b.add_chamfered_box((float(x), 0.0, 38.0), (12.0, 86.0, 10.0), 2.0, "Titanium")
        b.add_chamfered_box((float(x), 0.0, -38.0), (12.0, 86.0, 10.0), 2.0, "Titanium")
        b.add_chamfered_box((float(x), -38.0, 0.0), (12.0, 10.0, 82.0), 2.0, "Titanium")
        b.add_chamfered_box((float(x), 38.0, 0.0), (12.0, 10.0, 82.0), 2.0, "Titanium")
    # Under-slung facility light fixture
    b.add_chamfered_box((0.0, 0.0, -45.0), (540.0, 24.0, 8.0), 2.0, "Carbon")
    b.add_chamfered_box((0.0, 0.0, -49.5), (510.0, 12.0, 3.0), 0.6, "CyanEmissive")
    return b


def build_pipe_cluster():
    """400 x 56 x 68 cm triple industrial coolant conduit with flanged collars."""
    b = ObjBuilder("SM_PipeCluster")
    offsets = [(0.0, -16.0, 18.0, 12.0), (0.0, 16.0, 18.0, 12.0), (0.0, 0.0, -14.0, 16.0)]
    for _, py, pz, rad in offsets:
        b.add_lathe((0.0, py, pz), "X", 10, [(rad, -200.0), (rad, 200.0)], "Gunmetal")
        for fx in (-140.0, 0.0, 140.0):
            b.add_lathe((fx, py, pz), "X", 10, [(rad + 4.5, -7.0), (rad + 4.5, 7.0)], "Titanium")
    b.add_chamfered_box((-140.0, 0.0, 2.0), (18.0, 58.0, 66.0), 3.0, "Carbon")
    b.add_chamfered_box((140.0, 0.0, 2.0), (18.0, 58.0, 66.0), 3.0, "Carbon")
    return b


def build_doorway_frame():
    """560 wide (Y) x 110 deep (X) x 430 tall (Z), clear opening 360 wide x 350 tall."""
    b = ObjBuilder("SM_DoorwayFrame")
    for sy in (-1.0, 1.0):
        b.add_chamfered_box((0.0, sy * 230.0, 215.0), (110.0, 100.0, 430.0), 10.0, "Gunmetal", "Titanium")
        b.add_chamfered_box((0.0, sy * 179.0, 175.0), (88.0, 6.0, 330.0), 1.0, "CyanEmissive")
    # Grand lintel header
    b.add_chamfered_box((0.0, 0.0, 390.0), (118.0, 560.0, 80.0), 10.0, "Gunmetal", "Titanium")
    b.add_chamfered_box((0.0, 0.0, 349.0), (92.0, 356.0, 5.0), 1.0, "CyanEmissive")
    return b


# ---------------------------------------------------------------------------
# 3. MULTI-PART SCULPTED SKY DRONE
# ---------------------------------------------------------------------------

def build_drone_carapace():
    b = ObjBuilder("SM_DroneCarapace")
    # Faceted stealth armored hexagonal fuselage
    b.add_lathe((0.0, 0.0, 0.0), "Z", 6, [(18.0, -22.0), (54.0, -8.0), (58.0, 6.0), (36.0, 22.0), (12.0, 26.0)], "Gunmetal")
    # Forward mandible prongs & dorsal spine
    for sy in (-24.0, 24.0):
        b.add_chamfered_box((42.0, sy, -2.0), (38.0, 14.0, 12.0), 2.5, "Titanium", "Carbon")
    b.add_chamfered_box((-12.0, 0.0, 22.0), (52.0, 22.0, 12.0), 3.0, "Carbon", "Titanium")
    return b


def build_drone_nacelle():
    b = ObjBuilder("SM_DroneNacelle")
    b.add_chamfered_box((0.0, 0.0, 6.0), (44.0, 18.0, 18.0), 3.5, "Gunmetal", "Titanium")
    # Flared downward vector thruster nozzle
    b.add_lathe((0.0, 0.0, -18.0), "Z", 8, [(14.0, 0.0), (9.0, 10.0), (13.0, 20.0)], "Carbon")
    b.add_tube_ring((0.0, 0.0, -17.0), "Z", 12.5, 2.2, 8, 5, "CyanEmissive")
    return b


def build_drone_stabilizer_ring():
    b = ObjBuilder("SM_DroneStabilizerRing")
    b.add_tube_ring((0.0, 0.0, 0.0), "Z", 68.0, 4.2, 12, 6, "CyanEmissive")
    for ang in (0.0, 90.0, 180.0, 270.0):
        rad = math.radians(ang)
        b.add_chamfered_box((math.cos(rad) * 68.0, math.sin(rad) * 68.0, 0.0), (14.0, 14.0, 12.0), 2.0, "Titanium")
    return b


def build_drone_core_lens():
    b = ObjBuilder("SM_DroneCoreLens")
    # Faceted glowing core sphere + armored iris bezel
    b.add_lathe((0.0, 0.0, 0.0), "X", 10, [(4.0, -26.0), (22.0, -16.0), (28.0, 0.0), (22.0, 16.0), (4.0, 26.0)], "OrangeEmissive")
    b.add_tube_ring((12.0, 0.0, 0.0), "X", 24.0, 3.2, 10, 5, "Titanium")
    return b


# ---------------------------------------------------------------------------
# 4. MULTI-PART ARTICULATED BOSS (AEGIS CONSTRUCT)
# ---------------------------------------------------------------------------

def build_boss_pedestal():
    """Stepped octagonal reactor dais (~260 cm radius, 90 cm tall, centered at Z=0)."""
    b = ObjBuilder("SM_BossPedestal")
    b.add_lathe((0.0, 0.0, -45.0), "Z", 8, [(265.0, 0.0), (255.0, 35.0), (215.0, 55.0), (195.0, 90.0)], "Gunmetal")
    for i in range(8):
        ang = math.radians(i * 45.0)
        rx, ry = math.cos(ang) * 225.0, math.sin(ang) * 225.0
        b.add_chamfered_box((rx, ry, -5.0), (54.0, 36.0, 68.0), 5.0, "Titanium", "Carbon")
    b.add_tube_ring((0.0, 0.0, 44.0), "Z", 182.0, 6.0, 16, 6, "OrangeEmissive")
    return b


def build_boss_pelvis():
    """Flared armored thruster skirt with 6 tasset plates and downward hover-jet nozzle."""
    b = ObjBuilder("SM_BossPelvis")
    b.add_lathe((0.0, 0.0, -35.0), "Z", 8, [(48.0, 0.0), (105.0, 28.0), (86.0, 72.0)], "Gunmetal")
    for i in range(6):
        ang = math.radians(i * 60.0 + 30.0)
        b.add_chamfered_box((math.cos(ang) * 92.0, math.sin(ang) * 92.0, -4.0), (34.0, 48.0, 52.0), 4.5, "Titanium", "Carbon")
    b.add_tube_ring((0.0, 0.0, -34.0), "Z", 46.0, 6.0, 10, 6, "OrangeEmissive")
    return b


def build_boss_torso():
    """Imposing V-shaped layered armored chest chassis, sternum grille, and dorsal radiator fins."""
    b = ObjBuilder("SM_BossTorso")
    # Main V-tapered armored torso core
    b.add_lathe((0.0, 0.0, -95.0), "Z", 8, [(74.0, 0.0), (96.0, 65.0), (126.0, 145.0), (92.0, 195.0)], "Gunmetal")
    # Heavy front V-chest plates
    b.add_chamfered_box((88.0, -42.0, 22.0), (44.0, 72.0, 115.0), 8.0, "Titanium", "Gunmetal")
    b.add_chamfered_box((88.0, 42.0, 22.0), (44.0, 72.0, 115.0), 8.0, "Titanium", "Gunmetal")
    # Center sternum armored spine & hazard collar
    b.add_chamfered_box((96.0, 0.0, 10.0), (36.0, 28.0, 138.0), 5.0, "Carbon", "Hazard")
    # Dorsal radiator spine fins
    for i in range(4):
        fz = -45.0 + i * 38.0
        b.add_chamfered_box((-102.0, 0.0, fz), (48.0, 24.0, 20.0), 3.5, "Titanium", "Carbon")
    return b


def build_boss_head_visor():
    """Angular crested guardian helm with swept-back horn fins."""
    b = ObjBuilder("SM_BossHeadVisor")
    b.add_chamfered_box((0.0, 0.0, 0.0), (86.0, 88.0, 62.0), 10.0, "Gunmetal", "Titanium")
    # Swept-back crest fins
    for sy in (-38.0, 38.0):
        b.add_chamfered_box((-24.0, sy, 26.0), (74.0, 14.0, 34.0), 3.5, "Titanium", "Hazard")
    # Recessed dark visor trench
    b.add_chamfered_box((38.0, 0.0, 4.0), (18.0, 74.0, 18.0), 2.5, "Carbon")
    return b


def build_boss_pauldron():
    """Multi-tiered beveled shoulder pauldron armor."""
    b = ObjBuilder("SM_BossPauldron")
    b.add_chamfered_box((0.0, 0.0, 10.0), (108.0, 88.0, 68.0), 10.0, "Gunmetal", "Titanium")
    b.add_chamfered_box((0.0, 0.0, 38.0), (82.0, 64.0, 26.0), 6.0, "Titanium", "Hazard")
    return b


def build_boss_forearm_cannon():
    """Heavy twin-barreled plasma cannon forearm pod."""
    b = ObjBuilder("SM_BossForearmCannon")
    b.add_chamfered_box((0.0, 0.0, 0.0), (118.0, 56.0, 62.0), 8.0, "Gunmetal", "Carbon")
    # Twin forward cannon barrels
    for bz in (-14.0, 14.0):
        b.add_lathe((52.0, 0.0, bz), "X", 8, [(11.0, 0.0), (11.0, 48.0), (14.0, 56.0)], "Titanium")
        b.add_tube_ring((106.0, 0.0, bz), "X", 10.0, 2.5, 8, 5, "OrangeEmissive")
    b.add_chamfered_box((-10.0, 0.0, 28.0), (84.0, 38.0, 14.0), 3.0, "Hazard")
    return b


def build_boss_turbine_cage():
    """Ribbed protective cage framing the flank weak-point reactor turbines."""
    b = ObjBuilder("SM_BossTurbineCage")
    b.add_tube_ring((0.0, 0.0, 0.0), "Y", 54.0, 5.5, 12, 6, "Titanium")
    for ang in (45.0, 135.0, 225.0, 315.0):
        rad = math.radians(ang)
        b.add_chamfered_box((math.cos(rad) * 52.0, 0.0, math.sin(rad) * 52.0), (14.0, 36.0, 14.0), 2.5, "Gunmetal")
    return b


def build_boss_turbine_core():
    """8-bladed glowing reactor turbine rotor (WeakPoint)."""
    b = ObjBuilder("SM_BossTurbineCore")
    b.add_lathe((0.0, 0.0, 0.0), "Y", 10, [(16.0, -28.0), (38.0, -14.0), (42.0, 0.0), (38.0, 14.0), (16.0, 28.0)], "OrangeEmissive")
    for i in range(8):
        ang = i * 45.0
        pts = [rot_y(p, ang) for p in [(-6.0, -20.0, 18.0), (6.0, -16.0, 18.0), (8.0, 16.0, 46.0), (-4.0, 20.0, 46.0)]]
        b.add_poly(pts, "OrangeEmissive")
        b.add_poly(list(reversed(pts)), "OrangeEmissive")
    return b


def build_boss_top_petal():
    """Chamfered armor carapace petal door (hinges from X=0 outward when Pitch rotates negative)."""
    b = ObjBuilder("SM_BossTopPetal")
    b.add_chamfered_box((-34.0, 0.0, 8.0), (68.0, 64.0, 18.0), 4.5, "Gunmetal", "Titanium")
    b.add_chamfered_box((-12.0, 0.0, 16.0), (22.0, 44.0, 10.0), 2.5, "Hazard")
    return b


def build_boss_top_core():
    """Faceted crystal fusion sphere with equatorial containment ring (Phase 2 HighWeakPoint)."""
    b = ObjBuilder("SM_BossTopCore")
    b.add_lathe((0.0, 0.0, 0.0), "Z", 8, [(4.0, -52.0), (38.0, -24.0), (50.0, 0.0), (38.0, 24.0), (4.0, 52.0)], "CyanEmissive")
    b.add_tube_ring((0.0, 0.0, 0.0), "Z", 52.0, 3.5, 10, 5, "Titanium")
    return b


def generate_all_meshes(out_dir: str):
    os.makedirs(out_dir, exist_ok=True)
    write_shared_mtl(out_dir)

    builders = [
        build_katana(),
        build_wallrun_panel(),
        build_wallclimb_panel(),
        build_slide_gate_arch(),
        build_grapple_anchor_node(),
        build_facility_floor_tile(),
        build_cover_pillar(),
        build_catwalk_rail(),
        build_overhead_truss(),
        build_pipe_cluster(),
        build_doorway_frame(),
        build_drone_carapace(),
        build_drone_nacelle(),
        build_drone_stabilizer_ring(),
        build_drone_core_lens(),
        build_boss_pedestal(),
        build_boss_pelvis(),
        build_boss_torso(),
        build_boss_head_visor(),
        build_boss_pauldron(),
        build_boss_forearm_cannon(),
        build_boss_turbine_cage(),
        build_boss_turbine_core(),
        build_boss_top_petal(),
        build_boss_top_core(),
    ]

    for builder in builders:
        path = builder.save(out_dir)
        tri_count = sum(len(tris) for tris in builder.faces_by_mat.values())
        print(f"Generated {builder.name}.obj ({len(builder.verts)} verts, {tri_count} tris) -> {path}")

    print(f"Successfully generated {len(builders)} sculpted multi-material OBJ meshes in {out_dir}")


if __name__ == "__main__":
    project_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    target_dir = os.path.join(project_root, "Saved", "GeneratedAssets", "Meshes")
    generate_all_meshes(target_dir)
