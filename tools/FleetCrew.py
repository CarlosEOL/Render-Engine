"""Simplify each rigid island independently. Never collapse across a wrist socket."""
import numpy as np


def simplify(group,ratio):
    m=bpy.data.meshes.new("Pressure suit")
    obj=bpy.data.objects.new("Segment",m)
    bpy.context.scene.collection.objects.link(obj)
    v,ids=np.unique(group[:,:3],axis=0,return_inverse=True)
    palette,colors=np.unique(group[::3,6:11],axis=0,return_inverse=True)
    m.from_pydata(v.tolist(),[],ids.reshape(-1,3).tolist())
    m.polygons.foreach_set('material_index',colors.ravel().astype(np.int32))
    m.validate()
    mod=obj.modifiers.new('Silhouette','DECIMATE')
    mod.ratio=ratio
    mod.use_collapse_triangulate=True
    ob=obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    bm=bmesh.new()
    bm.from_mesh(ob.data)
    bmesh.ops.triangulate(bm,faces=list(bm.faces))
    bm.normal_update()
    result=[]
    for f in bm.faces:
        if f.calc_area()<1.e-10:
            continue
        c=palette[f.material_index]
        for v in f.verts:
            n=v.normal if v.normal.dot(f.normal)>.84 else f.normal
            color=c[:3]
            if c[4]==1:
                color=color*[1.18,1.11,1.03]
            elif c[4]==4:
                color=color*[.94,.97,1.0]
            result.append((v.co.copy(),n.copy(),color,c[3],c[4]))
    bm.free()
    bpy.data.objects.remove(obj,do_unlink=True)
    bpy.data.meshes.remove(m)
    return result


def crew():
    with (work/'crew.tmp').open('wb') as out:
        out.write(b'SUT1')
        for i in range(5):
            v=np.fromfile(work/('player%d.raw'%i),dtype='<f4').reshape(-1,11)
            sleeves=np.fromfile(work/('sleeve%d.bin'%i),dtype='<u4')
            result=[]
            cuffs=[]
            # Boots keep their full contact profile under tilted bike poses.
            boot_vertices=np.count_nonzero(v[:,9]>=10)
            ratio=(10600*3-boot_vertices)/(len(v)-boot_vertices)
            for j in range(12):
                part=v[v[:,9]==j]
                if j>=10:
                    result.extend((Vector(r[:3]),Vector(r[3:6]),r[6:9],r[9],r[10]) for r in part)
                    continue
                if j in (3,5):
                    split=sleeves[(j-3)//2]
                    cuff=simplify(part[:split],ratio)
                    cuffs.append(len(cuff))
                    result.extend(cuff)
                    part=part[split:]
                result.extend(simplify(part,ratio))
            assert len(result)<=10800*3, len(result)
            out.write(struct.pack('<II',*cuffs))
            encode(out,finish(result,6))
            print('Crew',i,len(v)//3,'->',len(result)//3,flush=True)
    (work/'crew.tmp').replace(archive.with_name('crew.bin'))


crew()
