"""Interior views in game metres, including the rotor's local gravity."""
reset()
opening(ship(8),0)

def room(module, name, distance):
    angle=-(module+.5)*math.pi/6
    def spot(lane,h,z):
        a=angle+z/27
        return ((27-h)*math.cos(a),9.1+lane,(27-h)*math.sin(a))
    for z in (-5.5,-2,1,4.4,7.5):
        light(spot(0,2.79,z),spot(0,.24,z),89,2.2,(1,.88,.74))
    light(spot(.1,1.91,-2.5),spot(1.18,1.24,0),25,1.55,(.63,.83,1))
    a=angle-distance/27
    shot(name,spot(-.24,1.55,-distance),spot(.18,1.39,.34),18,1280,800,16,up=(-math.cos(a),0,-math.sin(a)))

room(1,"Endurance-Galley",3.2)
room(2,"Endurance-Crew",3.1)
room(0,"Endurance-Observation",5.15)
for x in (3,6,9,12,15,18,21,23):
    light((x,9.97,0),(x,8.26,0),34,1.5,(.7,.88,1))
shot("Endurance-Spoke",(3.6,9.17,-.15),(14,9.1,.12),19,1280,800,14)
reset()
opening(ship(9),0)
plate=np.fromfile(work/'sky-platform.raw',dtype='<f4').reshape(-1,11)
plate[:,[0,2]]=(plate[:,[0,2]]+[0,2.5])*(.8/.98)+[0,-6]
mesh("Closed lower landing",plate.copy())
plate[:,1]+=1.02
mesh("Sky car ascending",plate)
plate[:,1]+=12.65-9.22
mesh("Closed upper landing",plate)
crew=np.fromfile(work/'sky-platform.raw',dtype='<f4').reshape(-1,11)
crew[:,[0,2]]=(crew[:,[0,2]]+[0,2.5])*(.962/.98)-[0,2.5]
mesh("Crew landing",crew)
for z in (-8,-4):
    light((0,11.28,z),(0,8.27,-6),186,2.15)
for x in (-4,4):
    light((x,11.28,-6),(x,8.44,-6),196,2,(.66,.81,1))
shot("Meridian-Lift",(.64,9.71,-9.22),(0,9.65,-6),18,1280,800,16)
