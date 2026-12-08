"""Packs the case STLs into one 3MF with the parts laid out on a 256 x 256 mm
plate (Bambu Lab P2S/P1/X1 size), one named object per part.

Usage: python3 make_3mf.py <out.3mf> <name>=<file.stl> [<name>=<file.stl> ...]
"""
import re
import struct
import sys
import zipfile

PLATE = 256.0
GAP = 8.0


def read_stl(path):
    data = open(path, "rb").read()
    if data[:5] == b"solid" and b"facet" in data[:400]:
        nums = re.findall(rb"vertex\s+(\S+)\s+(\S+)\s+(\S+)", data)
        verts = [tuple(float(v) for v in n) for n in nums]
    else:
        count = struct.unpack("<I", data[80:84])[0]
        verts = []
        for i in range(count):
            off = 84 + i * 50 + 12
            for k in range(3):
                verts.append(struct.unpack("<3f", data[off + 12 * k: off + 12 * k + 12]))
    # Merge identical vertices so the 3MF mesh is properly connected.
    index, points, tris = {}, [], []
    for t in range(0, len(verts), 3):
        tri = []
        for v in verts[t:t + 3]:
            key = (round(v[0], 5), round(v[1], 5), round(v[2], 5))
            if key not in index:
                index[key] = len(points)
                points.append(key)
            tri.append(index[key])
        if len(set(tri)) == 3:
            tris.append(tri)
    return points, tris


def main():
    out = sys.argv[1]
    parts = [a.split("=", 1) for a in sys.argv[2:]]
    meshes = []
    for name, path in parts:
        pts, tris = read_stl(path)
        mn = [min(p[i] for p in pts) for i in range(3)]
        mx = [max(p[i] for p in pts) for i in range(3)]
        meshes.append((name, pts, tris, mn, mx))

    # Stack the parts down the plate, centred.
    total_h = sum(m[4][1] - m[3][1] for m in meshes) + GAP * (len(meshes) - 1)
    if total_h > PLATE:
        sys.exit("parts don't fit on one plate")
    y = (PLATE - total_h) / 2

    objects, items = [], []
    for oid, (name, pts, tris, mn, mx) in enumerate(meshes, start=1):
        w, h = mx[0] - mn[0], mx[1] - mn[1]
        dx = (PLATE - w) / 2 - mn[0]
        dy = y - mn[1]
        dz = -mn[2]  # sit flat on the plate
        y += h + GAP
        vs = "".join(f'<vertex x="{p[0]:.4f}" y="{p[1]:.4f}" z="{p[2]:.4f}"/>' for p in pts)
        ts = "".join(f'<triangle v1="{a}" v2="{b}" v3="{c}"/>' for a, b, c in tris)
        objects.append(
            f'<object id="{oid}" name="{name}" type="model"><mesh>'
            f"<vertices>{vs}</vertices><triangles>{ts}</triangles></mesh></object>")
        items.append(f'<item objectid="{oid}" transform="1 0 0 0 1 0 0 0 1 {dx:.4f} {dy:.4f} {dz:.4f}"/>')
        print(f"{name}: {w:.1f} x {h:.1f} x {mx[2]-mn[2]:.1f} mm, {len(tris)} triangles")

    model = (
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        '<model unit="millimeter" xml:lang="en-US" '
        'xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02">'
        '<metadata name="Title">Lens Slate case</metadata>'
        f'<resources>{"".join(objects)}</resources><build>{"".join(items)}</build></model>')
    content_types = (
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
        '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
        '<Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/>'
        '</Types>')
    rels = (
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
        '<Relationship Target="/3D/3dmodel.model" Id="rel0" '
        'Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/>'
        '</Relationships>')
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("[Content_Types].xml", content_types)
        z.writestr("_rels/.rels", rels)
        z.writestr("3D/3dmodel.model", model)
    print("wrote", out)


if __name__ == "__main__":
    main()
