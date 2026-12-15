"""Cycles inspection cameras, using exported hull vertices in game metres."""

def fitting(part):
    return np.fromfile(work/(part+'.raw'),dtype='<f4').reshape(-1,11)

def floor_hatch(index, deployed=False):
    opening(ship(index),0)
    mesh("Capture frame",fitting("frame"))
    for sign in [1,-1]:
        data=fitting("panel")
        data[:,0]=sign*(data[:,0]+(.698 if deployed else 0.))
        if deployed:
            data[:,1]-=.036
        data[:,2]=(data[:,2]+1.54)*sign-1.54
        data[:,[3,5]]*=sign
        mesh("Pressure panel",data)
    if deployed:
        mesh("Docking sleeve",fitting("sleeve"))
        cradle=fitting("cradle")
        cradle[:,:3]+=[0,-3.62,-1.54]
        mesh("Transfer cradle",cradle)
        for y in (-2.65,-4.55):
            light((0,y,-1.93),(0,y-.92,-1.54),28,.80,(.40,.72,1))

reset()
opening(ship(8),0.)
mesh("Incoming docking request",fitting("dock-request"))
inside()
light((.64,.83,-3.99),(1.075,.29,-4.59),6,.55,(.77,.83,1))
shot("DockRequest",(.755,.397,-3.72),(1.046,.285,-4.59),49,1100,1000,18)

reset()
floor_hatch(1,True)
inside()
light((-.25,.88,-.53),(0,-1.45,-1.54),42,1.4,(.5,.74,1))
shot('Vesper-Open',(.25,1.33,-2.16),(0,-1.38,-1.49),32,1440,1080,24,up=(0,0,1))

reset()
floor_hatch(7)
outside()
light((-1.2,-4.8,-2.61),(0,-1.35,-1.54),255,2.6,(1,.72,.49))
shot('Ranger-Port',(.85,-5.35,-3.04),(0,-1.92,-1.54),38,1440,1080,18,up=(0,0,1))

reset()
floor_hatch(0)
inside()
shot('Explorer-Closed',(.12,1.14,-2.72),(0,-1.26,-1.53),31,1440,1080,24,up=(0,0,1))

reset()
pair=ship(8)
opening(pair,1.)
mesh("Pressurized link",fitting("hall"))
outside()
inside()
light((-.5,.70,-7.82),(.43,.06,-4.88),37,1.8,(.68,.87,1))
shot('Endurance-Airlock',(-.31,.23,-8.12),(.08,-.08,-4.24),27,1440,1080,18)

# Keep the actual socket-to-socket transform from the open passage test.
pair=ship(7)
opening(pair,0.)
group=pair[0]
for part in ("frame","sleeve"):
    mesh(part,fitting(part)).parent=group
for sign in (1,-1):
    data=fitting("panel")
    data[:,0]*=sign
    data[:,2]=(data[:,2]+1.54)*sign-1.54
    data[:,[3,5]]*=sign
    mesh("Sealed floor",data).parent=group
group.rotation_euler=Matrix(((-1,0,0),(0,0,1),(0,1,0))).to_euler()
group.location=xyz((0,-1.51,-16.4))
light((6,8,-17),(0,0,-12),3900,7,(1,.83,.63))
light((3,-6,-12),(0,0,-11),1750,6,(.49,.69,1))
light((-7,3,-21),(0,0,-16),3600,7,(.53,.71,1))
shot("Ranger-Endurance",(15,3.7,-13.9),(0,-.45,-11),35,1600,1000,24)
