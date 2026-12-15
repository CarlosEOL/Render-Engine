"""Compare the actual moving triangles with the two independent hull frames."""
import numpy as np

def hull(index):
    with open(work/f"ship{index}.raw","rb") as file:
        end,doors=struct.unpack("<ii",file.read(8))
        data=np.fromfile(file,dtype="<f4",count=doors*11).reshape(-1,11)[:,:3]
        # The transfer interlock permits travel only after the pressure
        # leaves have reached their fully stacked positions.
        for leaf,x in zip(np.split(data[end:],4),(-.96,-.49,.96,.49)):
            leaf[:,0]+=x
        return data

def tree(points):
    return BVHTree.FromPolygons(points.tolist(),np.arange(len(points)).reshape(-1,3).tolist(),all_triangles=True)

def plate(name):
    return np.fromfile(work/(name+".raw"),dtype="<f4").reshape(-1,11)[:,:3]

def check(name,structure,poses):
    bad=[]
    for i,points in enumerate(poses):
        hits=structure.overlap(tree(points))
        if hits:
            if not bad and isinstance(name,tuple):
                j=hits[0][0]*3
                print("Blocked by",walls[j:j+3].round(4),flush=True)
            bad.append((i,len(hits),points[hits[0][1]*3].round(3).tolist()))
    print(name,i+1,"samples",len(bad),"intersections",bad[:1],bad[-1:],flush=True)
    return len(bad)

with open(work/"ring-track.raw","rb") as file:
    split,=struct.unpack("<i",file.read(4))
    track=np.fromfile(file,dtype="<f4").reshape(-1,2,4,4)
station=hull(8)
sled=plate("ring-platform")
failures=0
for i,(name,structure) in enumerate([("Stationary",station[split:]),("Rotor",station[:split])]):
    failures+=check(name,tree(structure),(sled@mat[:3,:3]+mat[3,:3] for mat in track[:,i]))

platform=plate("sky-platform")-[0,8.20,-2.5]
for model in (6,9,10):
    walls=hull(model)
    structure=tree(walls)
    tram=np.fromfile(work/"tram-track.raw",dtype="<f4").reshape(-1,4,4)
    base=plate("sky-platform")
    failures+=check((model,"tram"),structure,(base@mat[:3,:3]+mat[3,:3] for mat in tram))
    for sky in (False,True):
        if sky and model==6:
            continue
        low,high,z,scale=(8.2,12.65,-6,.8/.98) if sky else (-1.05,8.2,-2.5,.962/.98)
        # Include both stops, the landing recess, shaft and every guide post.
        car=platform*[scale,1,scale]
        failures+=check((model,"sky" if sky else "crew"),structure,
                        (car+[0,y,z] for y in np.linspace(low,high,161)))
if failures:
    raise RuntimeError(f"{failures} moving platform samples obstructed")
