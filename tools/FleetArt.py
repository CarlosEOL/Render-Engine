"""Blender 5.3. Bake with the local MCP server after running ExportPickups from the repo root."""
import bpy
import bmesh
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from pathlib import Path
import math
import struct
import sys

work = Path("build/dock")
archive = Path("assets/fleet/finish.bin")
vertex = struct.Struct("<3f3bB4H")
# All modelling coordinates are in the game's Y-up metre frame.
graphite, shell, alloy, lit, amber, seal = [
    (.036,.057,.088), (.76,.81,.85), (.29,.38,.48), (.21,.84,1.5),
    (1,.29,.042), (.009,.016,.024)]


def encode(out, rows):
    unique, indices = {}, []
    for p, n, color, joint, material in rows:
        record = vertex.pack(*p, *(round(c*127) for c in n.normalized()), int(joint),
                             *(round(max(0, c)*4096) for c in color), int(material))
        indices.append(unique.setdefault(record, len(unique)))
    assert len(unique) < 65536 and len(indices) % 3 == 0 and indices
    out.write(struct.pack("<II", len(unique), len(indices)))
    out.write(b"".join(unique))
    out.write(struct.pack("<%dH" % len(indices), *indices))


def bevel(center, half, width, color, material=2, angle=0, segments=2):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=2)
    for v in bm.verts:
        v.co = Vector(tuple(a*b for a,b in zip(v.co,half)))
    bmesh.ops.bevel(bm, geom=list(bm.edges), offset=width, segments=segments,
                    profile=.5, affect='EDGES', clamp_overlap=True)
    bmesh.ops.triangulate(bm, faces=list(bm.faces))
    bm.normal_update()
    from mathutils import Matrix
    rotation = Matrix.Rotation(angle, 3, 'Z')
    for f in bm.faces:
        n = rotation @ f.normal
        for v in f.verts:
            yield (rotation @ v.co + Vector(center), n, color, 0, material)
    bm.free()


def port():
    # Gasket, four capture shoes, enamel fairings, illuminated guide bars.
    for s in (-1, 1):
        yield from bevel((s*1.108,.025,-4.98),(.061,1.04,.046),.012,seal)
        yield from bevel((s*1.11,.025,-5.027),(.039,1.01,.018),.008,alloy)
        for y in (-.685,.724):
            yield from bevel((s*1.161,y,-4.993),(.128,.276,.095),.033,graphite)
            yield from bevel((s*1.165,y,-5.077),(.113,.222,.049),.024,shell,9)
            yield from bevel((s*1.161,y,-5.119),(.071,.181,.022),.012,seal)
            yield from bevel((s*1.161,y,-5.14),(.048,.102,.012),.006,amber,9)
            for k in (-1,1):
                yield from bevel((s*1.161,y+k*.14,-5.145),(.041,.009,.005),.003,lit,3,segments=1)
        yield from bevel((s*1.108,.025,-5.05),(.013,.322,.007),.004,lit,3)
        yield from bevel((s*.965,1.113,-4.988),(.166,.069,.069),.021,graphite,2,-s*.72)
        yield from bevel((s*.965,1.113,-5.052),(.113,.043,.023),.01,amber,9,-s*.72)
    yield from bevel((0,1.249,-4.986),(.903,.086,.064),.024,graphite)
    yield from bevel((0,1.25,-5.047),(.818,.055,.023),.011,alloy)
    for s in (-1,1):
        yield from bevel((s*.496,1.25,-5.072),(.276,.014,.008),.005,lit,3)
        yield from bevel((s*.072,1.25,-5.074),(.046,.014,.009),.004,amber,3,s*.56)


def leaf():
    # Millimetre-scale emboss at the top and foot of each sliding leaf.
    for y in (.805,-.402):
        yield from bevel((0,y,-.018),(.155,.13,.0016),.0013,alloy,segments=1)
        yield from bevel((0,y,-.020),(.142,.117,.0012),.001,graphite,segments=1)
        for i in range(3):
            yield from bevel((0,y+(i-1)*.056,-.0215),(.112,.013,.0009),.0006,
                             amber if i==1 and y>0 else alloy,9,segments=1)


def pickups():
    for part in (work/"pickups.txt").read_text().split("# ")[1:]:
        name, *rows = part.splitlines()
        values = [list(map(float,r.split())) for r in rows]
        yield name, [(Vector(v[:3]), Vector(v[3:6]), v[6:9], v[9], v[10]) for v in values]


def polish(rows):
    # Replace sharp rectangular solids with true roundovers. Never alter art
    # decals, thin strips, mixed finishes or triangles spanning two joints.
    i = 0
    while i < len(rows):
        p,n,c,j,m = rows[i]
        if n.x == -1 and m!=3 and i+36<=len(rows) and rows[i+6][1].x==1:
            group = rows[i:i+36]
            corners = set(tuple(r[0]) for r in group)
            low = Vector(tuple(min(axis) for axis in zip(*corners)))
            high = Vector(tuple(max(axis) for axis in zip(*corners)))
            h = (high-low)*.5
            if (len(corners)==8 and min(h)>.0014 and j==0 and
                all(r[2:]==group[0][2:] and all(v in (a,b) for v,a,b in zip(r[0],low,high)) for r in group)):
                yield from bevel((low+high)*.5,h,min(.0025,min(h)*.34),c,m)
                i += 36
                continue
        yield rows[i]
        i += 1


def finish(rows, index):
    # Bake local contact shadows and edge highlights in object space.
    # A short radius avoids projecting a distant part across a moving joint.
    points = [r[0] for r in rows]
    tree = BVHTree.FromPolygons(points, [(i,i+1,i+2) for i in range(0,len(rows),3)], all_triangles=True)
    radius = .003 if index<3 else .024 if index<6 else .015
    rays = []
    for i in range(32):
        z = (i+.5)/16-1
        r = math.sqrt(1-z*z)
        rays.append(Vector((r*math.cos(i*2.39996),r*math.sin(i*2.39996),z)))
    cache = {}
    for i,(p,n,c,j,m) in enumerate(rows):
        key = (*p,*n)
        if key not in cache:
            start = p + .00007*n
            weight = 0
            for ray in rays:
                dot = n.dot(ray)
                if dot<.04:
                    continue
                d = tree.ray_cast(start,ray,radius)[3]
                if d is not None:
                    weight += dot*(1-d/radius)
            cache[key] = 1-min(.49, weight*.083)
        ao = cache[key]
        if m!=3:
            # Keep metals cool and preserve the hue of painted and cloth surfaces.
            c = [v*ao for v in c]
            if m in (2,23):
                c = [v*1.06+ao*b for v,b in zip(c,(.003,.005,.009))]
        yield p,n,c,j,m


def round_curves(rows):
    # Bisect shared smooth edges, highest silhouette error first. Adjacent
    # faces use the same projected midpoint, including at colour boundaries.
    edges = {}
    def key(a,b):
        return tuple(sorted((tuple(a[0]),tuple(b[0]))))
    for i in range(0,len(rows),3):
        a,b,c = rows[i:i+3]
        for u,v in ((a,b),(b,c),(c,a)):
            if u[1].dot(v[1]) < .998 and u[1].dot(v[1])>.57:
                edges.setdefault(key(u,v),[]).append((i,u,v))
    def lift(u,v):
        return .125*(v[0]-u[0]).dot(v[1]-u[1])*(u[1]+v[1])*.5
    cuts = {}
    for pair in sorted(edges.values(),key=lambda pair:-lift(*pair[0][1:]).length):
        if len(pair)!=2 or any(i in cuts for i,u,v in pair):
            continue
        if len(rows)//3+len(cuts)+2>=19500:
            break
        _,u,v=pair[0]
        delta=lift(u,v)
        if delta.length<.000005:
            continue
        p=(u[0]+v[0])*.5+delta.normalized()*min(.00031,delta.length)
        for i,u,v in pair:
            cuts[i]=(u,v,p)
    for i in range(0,len(rows),3):
        tri=rows[i:i+3]
        if i not in cuts:
            yield from tri
            continue
        u,v,p=cuts[i]
        w=tri[(tri.index(u)+2)%3]
        mid=(p,(u[1]+v[1]).normalized(),u[2],u[3],u[4])
        yield from (u,mid,w,mid,v,w)


def bake():
    archive.parent.mkdir(exist_ok=True)
    with (work/"finish.tmp").open("wb") as out:
        out.write(b"FAR2")
        encode(out,port())
        encode(out,leaf())
        for index,(name,rows) in enumerate(pickups()):
            final = list(butterfly()) if index==23 else list(finish(list(round_curves(list(polish(rows)))), index))
            encode(out,final)
            print(name,len(rows)//3,"->",len(final)//3,flush=True)
        assert index==25
        encode(out,cabin())
        for i in range(6):
            encode(out,amenities(i))
    (work/"finish.tmp").replace(archive)


exec(Path(__file__).with_name("FleetButterfly.py").read_text())
exec((Path(__file__).with_name("FleetFittings.py")).read_text())
if sys.argv[-1] in ("airlock-seams","airlocks","habitat","lift-clearance"):
    work=work/"airlocks"
if sys.argv[-1]=="lift-clearance":
    exec(Path(__file__).with_name("LiftClearance.py").read_text())
elif sys.argv[-1] in ("seams","airlock-seams"):
    exec(Path(__file__).with_name("FleetSeams.py").read_text())
elif sys.argv[-1]=="butterfly":
    bake_butterfly()
    exec(Path(__file__).with_name("FleetPreview.py").read_text())
elif sys.argv[-1]=="bake":
    bake()
elif sys.argv[-1]=="crew":
    exec((Path(__file__).with_name("FleetCrew.py")).read_text())
else:
    exec((Path(__file__).with_name("FleetPreview.py")).read_text())
