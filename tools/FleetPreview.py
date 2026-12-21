"""Blender studio lighting and cameras for the exported ship and pickup data."""
import numpy as np
from mathutils import Matrix
import os

bpy.ops.wm.read_factory_settings(use_empty=True)
s = bpy.context.scene
s.render.engine='CYCLES'
s.render.image_settings.file_format='PNG'
s.render.resolution_percentage=100
s.cycles.max_bounces=4
s.cycles.use_denoising=True
s.cycles.use_adaptive_sampling=True
s.render.threads_mode='FIXED'
s.render.threads=6
s.view_settings.view_transform='AgX'
s.view_settings.look='AgX - Medium High Contrast'
s.world=bpy.data.worlds.new("Orbital studio")
s.world.color=(.053,.076,.128)
try:
    prefs=bpy.context.preferences.addons['cycles'].preferences
    prefs.compute_device_type='OPTIX'
    prefs.refresh_devices()
    for device in prefs.devices:
        device.use=device.type=='OPTIX'
        if device.use:
            s.cycles.device='GPU'
except Exception as exc:
    print(exc)

def xyz(p):
    return Vector((p[0],-p[2],p[1]))


def material(i):
    m=bpy.data.materials.new("Finish %d"%i)
    m.use_nodes=True
    nodes=m.node_tree.nodes
    p=nodes.get('Principled BSDF')
    c=nodes.new('ShaderNodeVertexColor')
    c.layer_name="Tint"
    m.node_tree.links.new(c.outputs[0],p.inputs['Base Color'])
    if i==24:
        p.inputs['Transmission Weight'].default_value=.94
        p.inputs['IOR'].default_value=1.47
    if i==3:
        m.node_tree.links.new(c.outputs[0],p.inputs['Emission Color'])
        p.inputs['Emission Strength'].default_value=3
    p.inputs['Metallic'].default_value={2:.68,9:.24,19:.83,23:.88,12:.23,11:.75}.get(i,.06)
    p.inputs['Roughness'].default_value={2:.32,9:.25,19:.22,23:.17,12:.28,11:.12,4:.79,18:.8,16:.24,24:.055}.get(i,.43)
    return m


mats=[material(i) for i in range(27)]
def mesh(name,data):
    m=bpy.data.meshes.new(name)
    ob=bpy.data.objects.new(name,m)
    s.collection.objects.link(ob)
    pos=data[:,[0,2,1]]*[1,-1,1]
    m.from_pydata(pos.tolist(),[],np.arange(len(data)).reshape(-1,3).tolist())
    for mat in mats:
        m.materials.append(mat)
    m.polygons.foreach_set('material_index',data[::3,10].astype(np.int32))
    col=m.color_attributes.new(name='Tint',type='FLOAT_COLOR',domain='POINT')
    col.data.foreach_set('color',np.column_stack((data[:,6:9],np.ones(len(data)))).astype('f').ravel())
    m.normals_split_custom_set_from_vertices((data[:,[3,5,4]]*[1,-1,1]).tolist())
    return ob


def ship(k):
    with open(work/('ship%d.raw'%k),'rb') as f:
        a,b=struct.unpack('<ii',f.read(8))
        v=np.fromfile(f,dtype='<f4').reshape(-1,11)
    group=bpy.data.objects.new("Hull %d"%k,None)
    s.collection.objects.link(group)
    pieces=[mesh('Fixed',v[:a])]
    pieces.extend(mesh('Leaf %d'%i,x) for i,x in enumerate(np.split(v[a:b],4)))
    if k==6 or k>=9:
        n=(work/f"gate{k}.raw").stat().st_size//12
        gate=v[-n:].copy()
        gate[:,1:3]=np.column_stack((-1.65-gate[:,2],-59+gate[:,1]))
        gate[:,4:6]=np.column_stack((-gate[:,5],gate[:,4]))
        mesh("Stern gate",gate).parent=group
        v=v[:-n]
    pieces.append(mesh("Ramp",v[b:]))
    for piece in pieces:
        piece.parent=group
    return group,pieces


def opening(pair,t):
    group,parts=pair
    def smooth(x):
        x=max(0,min(1,x))
        return x*x*(3-2*x)
    d=smooth((t-.08)/.92)
    for i,p in enumerate(parts[1:5]):
        p.location.x=(-1 if i<2 else 1)*(.96-.47*(i%2))*(d*d*(1.1-.1*d) if i%2 else d)
    ramp=parts[-1]
    ramp.location=xyz((0,-1.05,-4.8))
    ramp.scale.y=smooth(t/.94)
    ramp.hide_render=t==0


def reset():
    for o in list(s.objects):
        bpy.data.objects.remove(o,do_unlink=True)
    for m in list(bpy.data.meshes):
        if not m.users:
            bpy.data.meshes.remove(m)
    bpy.ops.object.camera_add()
    s.camera=bpy.context.object
    s.camera.data.clip_start=.003


def light(at,target,w,size,rgb=(1,.91,.79)):
    bpy.ops.object.light_add(type='AREA',location=xyz(at))
    o=bpy.context.object
    o.rotation_euler=(xyz(target)-o.location).to_track_quat('-Z','Y').to_euler()
    o.data.energy=w
    o.data.color=rgb
    o.data.shape='DISK'
    o.data.size=size


def shot(name,eye,target,lens=44,w=1200,h=750,samples=12,up=None):
    s.camera.location=xyz(eye)
    s.camera.rotation_euler=(xyz(target)-s.camera.location).to_track_quat('-Z','Y').to_euler()
    if up is not None:
        forward=(xyz(target)-s.camera.location).normalized()
        side=forward.cross(xyz(up)).normalized()
        s.camera.rotation_euler=Matrix([side,side.cross(forward),-forward]).transposed().to_euler()
    s.camera.data.lens=lens
    s.cycles.samples=samples
    s.render.resolution_x=w
    s.render.resolution_y=h
    s.render.filepath=str((work/(name+'.png')).resolve())
    bpy.ops.render.render(write_still=True)


def outside():
    light((-6,10,-9),(0,0,-1),3400,9)
    light((8,4,5),(0,0,0),3700,7,(.42,.68,1))
    light((-4,-4,3),(0,0,0),1300,5,(.31,.51,1))
    light((1,3,-10),(0,0,-4.7),630,4,(.74,.87,1))


def inside():
    for z in (-3.7,-1.1,1.5):
        light((0,1.34,z),(0,-1,z),53,1.5)
        light((.75,.78,z),(-1.5,.2,z),21,1.1,(.56,.78,1))
        light((-.75,.78,z),(1.5,.2,z),23,1.1)


def models():
    with archive.open('rb') as f:
        f.read(4)
        for i in range(35):
            n,l=struct.unpack('<II',f.read(8))
            data=np.array([vertex.unpack(f.read(24)) for _ in range(n)],dtype='f')
            data[:,3:6]/=127
            data[:,7:10]/=4096
            yield data[np.fromfile(f,'<u2',l)][:,[0,1,2,3,4,5,7,8,9,6,10]]


def collection(numbers):
    reset()
    for j,id in enumerate(numbers):
        data=art[2+id].copy()
        # Show long silhouettes broadside in a common product-photography rig.
        a=data[:,:3]
        if id in (15,16,17,18,14,19,23):
            a[:]=a[:,[1,0,2]]*[-1,1,1]
            data[:,3:6]=data[:,[4,3,5]]*[-1,1,1]
        a-=.5*(a.max(0)+a.min(0))
        a/=max(np.ptp(a,axis=0))
        ob=mesh('Inventory %d'%id,data)
        ob.location=xyz((0,.4-j//2*.81,.69-(j%2)*1.38))
    light((-1.3,1.65,1.1),(0,0,0),75,1.55)
    light((.55,1.16,-1.7),(0,0,0),115,1.15,(.39,.67,1))
    light((-.95,-1.2,-.7),(0,0,0),43,1.2,(.75,.85,1))


if sys.argv[-1]=='habitat':
    exec(Path(__file__).with_name("HabitatPreview.py").read_text())
elif sys.argv[-1]=='airlocks':
    exec(Path(__file__).with_name("AirlockPreview.py").read_text())
elif sys.argv[-1]=='ride':
    reset()
    pair=ship(6)
    inside()
    for z in (-6,-9.6,-13.4):
        light((0,2.69,z),(0,-1.5,z),175,2.2,(.62,.82,1))
    for z in (-7,-2,3):
        light((0,11.46,z),(0,8.3,z),340,4)
        for x in (-4,4):
            light((x,11.46,z),(x,8.3,z),180,3.3,(1,.75,.5))
    for y in (2.7,5.2,7.7):
        light((0,y,-3.33),(0,y,-1.53),32,1.2,(.57,.8,1))
    (work/'ride').mkdir(exist_ok=True)
    def ease(t):
        x=max(0,min(1,t))
        return x*x*(3-2*x)
    s.cycles.max_bounces=2
    for j in range(84):
        opening(pair,min(1,max(0,(j-9)/12)))
        pair[1][-1].hide_render=True
        z=-13.5+3.83*ease(j/11)+7.17*ease((j-21)/27)
        y=-1.65+.6*max(0,min(1,(z+11)/6.2))+1.66+9.25*ease((j-51)/25)
        tilt=-.137*(1-ease(j/15))+.84*ease((j-46)/9)-.99*ease((j-67)/11)
        shot('ride/frame%03d'%j,(0,y,z),(0,y+tilt,z+1),18,720,432,5)
elif sys.argv[-1]=='wayfarer':
    reset()
    pair=ship(6)
    opening(pair,1)
    pair[1][-1].hide_render=True
    for z in (-6,-9.6,-13.4):
        light((0,2.69,z),(0,-1.5,z),175,2.2,(.62,.82,1))
    inside()
    light((-3,4,-18),(0,0,-11),800,6)
    shot('wayfarer-transfer',(0,.29,-13.5),(0,-.25,-7),18,1320,820,24)
    light((6,18,-80),(0,1,-58),15500,15)
    light((-24,7,-69),(-8,4,-59),6800,11,(.44,.68,1))
    shot('wayfarer-door',(17,9,-100),(0,3,-58),31,1320,820,24)
elif sys.argv[-1]=='yachts':
    for k,name in ((9,"meridian"),(10,"vespera")):
        reset()
        opening(ship(k),0)
        s.world.color=(.027,.041,.078)
        light((-75,142,118),(0,5,39.5),216000,58)
        light((85,68,58),(0,5,39.5),112000,47,(.56,.74,1))
        light((24,79,-72),(0,5,39.5),245000,37,(.7,.88,1))
        light((-105,0,0),(0,5,39.5),42000,48,(.43,.63,1))
        shot(name+'-studio',(-151,103,188),(0,5,39.5),37,1400,880,26)
        if k==10:
            light((-4,15.61,-6),(-4,12.65,-6),225,4)
            light((0,14.8,-6),(-4,13.2,-6),85,2.6,(.71,.89,1))
            shot(name+'-conference',(.08,14.24,-6),(-4,13.68,-6),16,1200,750,32)
        else:
            light((3.1,15.61,-11.3),(3.1,12.65,-11.3),165,3.2)
            light((6.1,15.61,-12.8),(6.1,13,-12.8),65,1.6,(.61,.8,1))
            shot(name+'-whirlpool',(1.28,14.19,-8.19),(4.26,14.05,-11.12),13,1200,675,32)
        light((3.6,15.665,-5.5),(3,12.65,-5.9),132,2.9)
        light((6.85,14.38,-5.95),(1.65,13.35,-5.95),142,2.6,(.64,.88,1))
        shot(name+'-suite',(5.98,14.19,-4.61),(2.49,13.67,-5.84),22,1200,675,32)
        light((0,15.63,6.33),(0,13.45,8.54),157,3.3)
        light((0,15.48,12.15),(0,13.65,12.15),56,1.5,(.34,.79,1))
        for side in (-1,1):
            light((side*6.92,15.10,8.5),(side*4.50,13.25,8.15),87,1.65,(.64,.88,1))
        shot(name+'-bridge',(0,14.62,2.85),(0,13.95,8.60),14,1200,675,32)
elif sys.argv[-1]=='ring':
    reset()
    opening(ship(8),0)
    for i in range(7):
        a=.13*i
        def radius(r):
            return (r*math.cos(a),9.1,r*math.sin(a))
        light(radius(24.25),radius(26.95),42,1.6,(.63,.82,1))
    shot('endurance-ring',(25.4,9.1,-1.2),(25,9.1,4.2),17,1200,720,24,up=(-1,0,0))
    reset()
    opening(ship(8),0)
    light((24,65,-31),(0,9,0),44000,28)
    light((-25,21,36),(0,9,0),23000,22,(.56,.72,1))
    light((33,-16,21),(0,9,0),17000,16,(.67,.83,1))
    shot('endurance-solar',(38,78,53),(0,9,0),40,1400,1000,36)
elif sys.argv[-1]=='skins':
    reset()
    s.world.color=(.012,.017,.03)
    textmat=bpy.data.materials.new("Frost")
    textmat.diffuse_color=(.77,.86,1.,1.)
    for i,label in enumerate(("CARBON","LAGOON","ORCHID","ACID","SOLAR")):
        data=np.fromfile(work/f"aurora{i}.raw",dtype='<f4').reshape(-1,11)
        item=mesh(label,data)
        item.rotation_euler=(-math.pi/2,0,.13)
        item.location=((i-2)*.113,0,-.006)
        bpy.ops.object.text_add(location=((i-2)*.113,-.012,-.192),rotation=(math.pi/2,0,0))
        txt=bpy.context.object
        txt.data.body=label
        txt.data.align_x='CENTER'
        txt.data.space_character=1.19
        txt.data.size=.0135
        txt.data.materials.append(textmat)
    s.camera.location=(0,-1,0)
    s.camera.rotation_euler=(math.pi/2,0,0)
    s.camera.data.type='ORTHO'
    s.camera.data.ortho_scale=.60
    light((-.35,.52,-.23),(0,0,0),5,.28)
    light((.39,.36,.2),(0,0,0),4,.28,(.58,.79,1))
    light((-.09,.27,.6),(0,0,0),6,.44,(.89,.94,1))
    light((.28,-.19,-.15),(0,0,0),9,.31,(.42,.65,1))
    s.render.resolution_x=1440
    s.render.resolution_y=1050
    s.cycles.samples=24
    s.render.filepath=str((work/'aurora-skins.png').resolve())
    bpy.ops.render.render(write_still=True)
elif sys.argv[-1]=='butterfly':
    reset()
    art=list(models())
    collection([23])
    ob=bpy.data.objects['Inventory 23']
    ob.location=(0,0,0)
    ob.rotation_euler.x=-.26
    light((-.75,.6,1),(0,0,0),36,.71,(.76,.86,1.0))
    shot("aurora",(-1.47,.21,.24),(0,0,0),41,1120,620,24)
elif sys.argv[-1] in ('catalog','hulls'):
    art=list(models())
    for i in range(26 if sys.argv[-1]=='catalog' else 0):
        reset()
        data=art[2+i].copy()
        points=data[:,:3]
        # Sort axes by size to put the narrowest dimension into depth.
        order=list(np.argsort(np.ptp(points,axis=0)))
        orientation=np.eye(3)[order]
        orientation[0]*=np.linalg.det(orientation)
        if i<=5 or i in (9,20,21,22,25):
            orientation=np.eye(3) if i>=3 else np.array([[0,-1,0],[0,0,1],[-1,0,0]])
        if i in (6,7,8,10,11,12,13,24):
            orientation=np.eye(3)
        data[:,:3]=points@orientation.T
        data[:,3:6]=data[:,3:6]@orientation.T
        points-=.5*(points.max(0)+points.min(0))
        points/=max(np.ptp(points,axis=0)*[1,1.49,1])
        mesh('Inventory',data)
        light((-1,1.65,1.1),(0,0,0),60,1.5)
        light((.55,1.16,-1.7),(0,0,0),126,1.15,(.39,.67,1))
        light((-.95,-1.2,-.7),(0,0,0),35,1.2,(.75,.85,1))
        shot('item%02d'%i,(-1.87,.44,-.53),(0,0,0),51,520,344,9)
    for i in range(7):
        reset()
        pair=ship(i)
        opening(pair,0)
        outside()
        corners=[Vector(p) for p in pair[1][0].bound_box]
        low,high=Vector(np.min(corners,axis=0)),Vector(np.max(corners,axis=0))
        center=(low+high)*.5
        span=max(high-low)
        center=Vector((center.x,center.z,-center.y))
        light(center+Vector((.3,.88,-.56))*span,center,span*span*12,span*.72)
        light(center+Vector((-.7,.45,.8))*span,center,span*span*7,span*.56,(.88,.94,1))
        shot('ship%d'%i,center+Vector((-.98,.77,1.21))*span,center,35 if i in (4,5) else 42,760,472,8)
        if i==0:
            inside()
            shot('explorer',(-10.6,7.5,-14.7),(0,0,-.5),38)
            shot('airlock',(-1.47,.57,-10.04),(0,.14,-4.85),42)
elif sys.argv[-1]=='players':
    reset()
    for i in range(5):
        data=np.fromfile(work/('player%d.raw'%i),dtype='<f4').reshape(-1,11)
        ob=mesh('Pilot %d'%i,data)
        ob.location.x=(i-2)*1.05
        if i in (2,3):
            ob.scale=(.56,)*3
        ob.rotation_euler.z=(2-i)*.165
    light((-2,4,4),(0,.9,0),385,4)
    light((2,3,-1),(0,.9,0),460,3,(.41,.73,1))
    light((3,.7,3),(0,1,0),143,3)
    shot('crew',(0,1.35,7.6),(0,.98,0),49,1500,690,20)
    for i in range(19):
        a=math.cos(i*math.pi/9)*1.12
        for o in s.objects:
            if o.type=='MESH':
                o.rotation_euler.z=a
        shot('suits%02d'%i,(0,1.35,7.6),(0,.98,0),49,888,410,6)
    bpy.ops.wm.quit_blender()
else:
    if sys.argv[-1]=='preview':
        art=list(models())
        reset()
        explorer=ship(0)
        opening(explorer,0)
        outside()
        inside()
        shot('airlock',(-1.47,.57,-9.24),(0,.14,-4.85),46)
        shot('explorer',(-10.6,7.5,-14.7),(0,0,-.5),38)
        shot('cabin',(.12,.54,-4.45),(0,.16,1.52),19)
        shot('provisions',(-.48,.48,-3.68),(-1.43,.31,-4.04),29)
        for k,title in ((2,'solenne'),(3,'nocturne')):
            reset()
            opening(ship(k),0)
            inside()
            light((2.1,1.15,1.42),(2.71,.18,2.6),38,1)
            light((3.3,.74,2.4),(2.62,.14,2.55),14,.55,(.62,.82,1))
            light((2.9,1.42,-1.02),(2,-.5,-.83),51,1.39)
            shot(title,(2.06,.715,1.59),(2.71,.22,2.65),36)
            shot(title+'-cabin',(-.32,.48,-3.81),(1.02,-.12,1.22),19)
        for numbers,title in (([6,7,11,13],'equipment'),([15,16,18,23],'melee'),([0,4,5,21],'collectibles')):
            collection(numbers)
            shot(title,(-4,.5,.53),(0,0,0),46)
    reset()
    first=ship(0)
    second=ship(1)
    second[0].rotation_euler.z=math.pi
    outside()
    light((-6,9,-18),(0,0,-19),5000,10)
    light((6,5,-27),(0,0,-20),3300,8,(.58,.74,1))
    light((0,6,-11),(0,0,-11),1320,6)
    for i in range(25):
        fraction=min(1,i/12)
        d=21.6+6*(1-fraction)**2
        second[0].location=xyz((0,0,-d))
        for pair in (first,second):
            opening(pair,max(0,(i-12)/12))
        shot('bridge%02d'%i,(-27+i*.21,14-i*.10,-13.6),(0,0,-d/2),24,784,448,5)
    reset()
    pair=ship(0)
    outside()
    inside()
    for i in range(17):
        opening(pair,i/16)
        shot('hatch%02d'%i,(-.91+i*.05,.57,-10.55),(0,.04,-4.83),43,784,448,6)
