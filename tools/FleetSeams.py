"""Blender BVH coverage check. Include glass as a boundary and leave the ramp stowed."""
from collections import Counter

def inspect(index):
    data=(work/f"ship{index}.raw").read_bytes()
    _,end=struct.unpack_from("<II",data)
    points=list(struct.iter_unpack("<3f32x",data[8:8+end*44]))
    bottom=sys.argv[-1]=="airlock-seams" and index in (0,1,7)
    if bottom:
        points.extend(struct.iter_unpack("<3f32x",(work/"frame.raw").read_bytes()))
        leaf=list(struct.iter_unpack("<3f32x",(work/"panel.raw").read_bytes()))
        points.extend(leaf)
        points.extend((-x,y,-3.08-z) for x,y,z in leaf)
    if index==6 or index>=9:
        points.extend(struct.iter_unpack("<3f",(work/f"gate{index}.raw").read_bytes()))
    tree=BVHTree.FromPolygons(points,[(i,i+1,i+2) for i in range(0,len(points),3)],all_triangles=True)
    eyes=[(0,.68,-4),(0,.65,-1),(.52,.58,.6),(0,.69,1.8),(-.75,.46,-3)]
    if bottom:
        eyes.extend([(0,-.72,-1.54),(.61,-.84,-2.21),(-.61,-.84,-.86)])
    if index in (2,3):
        eyes+=[(x,.64,z) for x in (-2.48,2.48) for z in (-3.5,1)]
    if index==6:
        eyes+=[(0,9.6,-4),(3,9.5,-10),(0,.02,-26),(14,.02,-47),(-14,.02,-47)]
    if index==6 or index>=9:
        eyes+=[(0,.16,-9.67),(0,.4,-6.22)]
    if index>=9:
        eyes+=[(0,9.77,-4),(3,9.77,-10),(0,14.28,-6),(-4,14.28,-6),(0,14.28,-.36),
               (2,14.28,-9.8),(6.09,14.28,-12.68),(-3,14.28,-11.7),(4,14.28,-7),
               (0,.02,-26),(14,.02,-47),(-14,.02,-47)]
    if index==8:
        # Sample from inside both liners, the swivel and the spoke mouth.
        eyes.extend([(0,3.2,0),(0,6.9,0),(0,9.1,0),(2,9.1,0),
                     (12,9.1,0),(23.4,9.1,0),(25.4,9.1,0)])
        # Check every pressure deck segment, including the inter-module joins.
        for k in range(192):
            angle=math.tau*k/192
            n=Vector((math.cos(angle),0,math.sin(angle)))
            t=Vector((-n.z,0,n.x))
            eye=Vector((0,9.1,0))+n*25.37
            # Sample the full suit corridor including shoulder clearance
            # at every station. Outer lanes are furnished in crew bays.
            module=((-k-1)//16)%12
            bay=abs(k%16-8)
            width=.39 if bay<=(7 if module%3==0 else 4) else 1.
            for lane in (-width,0.,width):
                p=eye+Vector((0,lane,0))
                assert tree.ray_cast(p,t,1.5)[0] is None,("blocked ring",k,lane)
                for d in (n,-n,Vector((0,1,0)),Vector((0,-1,0))):
                    # At the centre of the lift entrance the inward ray
                    # travels down the entire spoke to the hub's rear wall.
                    if k in (191,0,1) and d==-n:
                        hit,_,_,travel=tree.ray_cast(p,d,27.1)
                        assert hit and abs(hit.x+1.54)<.06,("open hub",travel)
                        continue
                    _,_,face,dist=tree.ray_cast(p,d,5.51)
                    assert dist is not None and dist>.48,("ring seam",k,lane,dist,tuple(d))
                    if dist>3.1:  # The centreline hits the mullion just before the glass.
                        assert abs(abs((p+d*dist).y-9.1)-4.48)<.10,("missing window",k,lane,dist,tuple(d),tuple(p+d*dist),face)
        panes=0
        for module in (0,3,6,9):
            angle=-math.tau*(module+.5)/12
            n=Vector((math.cos(angle),0,math.sin(angle)))
            tangent=Vector((-n.z,0,n.x))
            for sign in (-1,1):
                for offset in (-.66,.66):
                    eye=Vector((0,9.1,0))+n*25.37+tangent*offset
                    direction=Vector((0,sign,0))
                    hit,normal,face,distance=tree.ray_cast(eye,direction)
                    assert hit and abs(distance-4.48)<.01 and normal.dot(direction)>.99,(module,sign,offset,distance)
                    assert struct.unpack_from("<f",data,8+face*132+40)[0]==24
                    assert tree.ray_cast(hit+direction*.01,direction,8)[0] is None
                    panes+=1
        print("576 rotating deck clearance samples and",panes,"glass sightlines passed")
    for eye in eyes:
        gaps=Counter()
        for ray in rays:
            if tree.ray_cast(eye,ray)[0] is None:
                if (index==6 or index>=9) and eye[1]<.1:
                    bounds=((-20,20),(-1.65,7.31),(-59,-11))
                    t=min(((hi if d>0 else lo)-p)/d for d,p,(lo,hi) in zip(ray,eye,bounds) if abs(d)>1e-9)
                    gaps[tuple(round(x) for x in Vector(eye)+ray*t)]+=1
                    continue
                # Bucket the missing rays at the nominal lining for diagnostics.
                t=min(((hi if d>0 else lo)-p)/d for d,p,(lo,hi) in zip(ray,eye,
                    ((-3.71,3.71) if index in (2,3) else (-1.55,1.55),(-1.05,1.6),(-4.8,3))) if abs(d)>1e-9)
                gaps[tuple(round(x,1) for x in Vector(eye)+ray*t)]+=1
        if gaps:
            raise RuntimeError((index,eye,sum(gaps.values()),gaps.most_common(16)))
    print("checked",index, len(eyes)*len(rays),flush=True)

rays=[]
for i in range(32768):
    z=1-(i+.5)/16384
    a=i*2.399963229728653
    r=math.sqrt(1-z*z)
    rays.append(Vector((r*math.cos(a),r*math.sin(a),z)))
def inspect_link():
    """Check the open Ranger well against the extended Endurance hall."""
    import numpy as np
    def fitting(name):
        return np.fromfile(work/(name+'.raw'),dtype='<f4').reshape(-1,11)[:,:3]
    def ship(index):
        with (work/f"ship{index}.raw").open("rb") as stream:
            start,end=struct.unpack("<II",stream.read(8))
            vertices=np.fromfile(stream,dtype='<f4').reshape(-1,11)[:,:3]
        return vertices[:start],np.split(vertices[start:end],4),vertices[end:]
    def opened(index):
        hull,leaves,ramp=ship(index)
        for panel,x in zip(leaves,(-.96,-.49,.96,.49)):
            panel[:,0]+=x
        return [hull,*leaves,ramp+[0,-1.05,-4.8]]
    station=opened(8)+[fitting("hall")]
    # Match the underside port normal and tangent to the Endurance port.
    # Only the underside opens. Keep the independent aft pressure doors
    # closed and retract the exterior ramp just like the docking controller.
    hull,leaves,_=ship(7)
    shuttle=np.vstack([hull,*leaves,fitting("frame"),fitting("sleeve")])
    shuttle=-shuttle[:,[0,2,1]]+[0,-1.51,-16.4]
    points=np.vstack([*station,shuttle])
    tree=BVHTree.FromPolygons(points.tolist(),np.arange(len(points)).reshape(-1,3).tolist(),all_triangles=True)
    for z in (-5.2,-8.6,-10.7,-10.9,-12.5,-14.78,-15.67):
        eye=(0,.03,z)
        gaps=[v for v in rays if tree.ray_cast(eye,v)[0] is None]
        if gaps:
            raise RuntimeError(("open dock",eye,len(gaps),tuple(gaps[0])))
    print("checked mated Ranger and Endurance",7*len(rays),flush=True)

if sys.argv[-1]=="airlock-seams":
    inspect_link()
for index in [8,9,10,*range(8)]:
    inspect(index)
