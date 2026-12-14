"""Fittings in the common ship frame. Imported by FleetArt inside Blender."""
from math import sin, cos, pi
from mathutils import Vector

gold = (.94,.55,.143)
teal = (.014,.22,.23)
claret = (.365,.023,.065)
china = (.95,.875,.72)
wood = (.23,.086,.037)
mint = (.43,.71,.21)
berry = (.75,.031,.063)


def turned(origin, profile, color, mat=6, sides=24, facets=False):
    x,y,z = origin
    for (h,r),(k,q) in zip(profile,profile[1:]):
        def edge(i):
            a = 2*pi*i/sides
            u,v = cos(a),sin(a)
            n = Vector(((k-h)*u,r-q,(k-h)*v)).normalized()
            return [(Vector((x+u*t,y+j,z+v*t)), n, color,0,mat) for j,t in ((h,r),(k,q))]
        for i in range(sides):
            a,b = edge(i)
            d,c = edge(i+1)
            for tri in ((a,b,c),(a,c,d)):
                normal = (tri[1][0]-tri[0][0]).cross(tri[2][0]-tri[0][0])
                if normal.length<1.e-10:
                    continue
                for p,n,*rest in tri:
                    yield p,normal.normalized() if facets else n,*rest


def amenities(tier):
    # Each shelf has a retaining lip and cradles for zero-gravity storage.
    premium = tier>=4
    night = tier==5
    trim = gold if premium else alloy
    body = (claret if night else teal) if premium else graphite
    def at(z,y,x=0):
        return Vector((2.71+z,.085+y,2.651-x) if premium else (-1.409+x,.14+y,-4.04+z))
    def box(z,y,x,w,h,d,c,m=6,cut=.004):
        yield from bevel(at(z,y,x),(w,h,d) if premium else (d,h,w),min(cut,h*.7,d*.7,w*.7),c,m)
    yield from box(0,-.022,0,.51,.022,.168 if premium else .106,body)
    if not premium:
        yield from box(0,.205,-.101,.51,.247,.021,graphite)
        yield from box(0,.425,-.015,.51,.027,.098,shell)
        yield from box(0,.394,.032,.453,.006,.013,lit,3)
        for s in (-1,1):
            yield from box(s*.486,.191,-.016,.024,.215,.09,shell)
    yield from box(0,.022,.157 if premium else .095,.51,.022,.009,trim,2)
    if not premium:
        # A single flask on Vesper, paired bottles on utility craft and
        # a thermos and two mugs on the long-haul carrier.
        for i in range(1 if tier==0 else 2):
            p = at(-.353+i*.157,0)
            color = (amber,teal,alloy,claret)[tier]
            yield from turned(p,[(0,0),(0,.046),(.015,.055),(.208,.055),(.253,.031),(.27,.031),(.27,0)],color,9)
            yield from turned(p,[(.258,.032),(.28,.034),(.285,.031),(.285,0)],alloy,2)
            for j in range(3):
                yield from turned(p,[(.057+j*.018,.056),(.065+j*.018,.056)],shell if j<2 else lit,6)
            yield from turned(p,[(0,.062),(.04,.062),(.043,.055)],alloy,2)
        for i in range(2 if tier<2 else 3):
            z=.026+.146*i
            c=(amber,berry,mint)[i]
            yield from box(z,.112,0,.06,.112,.026,c,9,.012)
            for y in (.012,.223):
                yield from box(z,y,0,.062,.008,.029,alloy,2)
            yield from box(z,.145,.027,.041,.035,.002,china)
            for j in range(4):
                yield from box(z,.056+j*.009,.027,.033-j*.004,.002,.002,graphite)
        if tier==3 or tier==1:
            for i in range(2 if tier==3 else 1):
                p=at(.022+i*.147,.234)
                yield from box(.022+i*.147,.229,0,.072,.006,.07,alloy,2)
                yield from turned(p,[(0,.042),(.096,.045),(.102,.043),(.102,.039),(.085,.039),(.085,0)],china,6)
                yield from turned(p,[(.086,0),(.086,.039)],wood)
        return

    # Inlaid tray with a fitted ring around the decanter and two cups.
    yield from box(0,.006,0,.485,.006,.145,wood,15)
    p=at(-.331,.012)
    yield from turned(p,[(0,.086),(.009,.086),(.012,.079)],gold,19)
    yield from turned(p,[(.012,.066),(.037,.082),(.174,.082),(.201,.07),(.228,.029),
                         (.322,.029),(.334,.034),(.34,.034),(.34,0)],body,9,16,night)
    for y,r in ((.044,.083),(.163,.083),(.314,.03)):
        yield from turned(p,[(y,r),(y+.009,r)],gold,19)
    yield from turned(p,[(.34,.023),(.367,.046),(.394,.029),(.394,0)],gold,19,10,True)
    for i in range(2):
        p=at(-.137,.013,-.074+i*.145)
        yield from turned(p,[(0,.064),(.008,.064),(.013,.051)],gold,19)
        yield from turned(p,[(.013,.034),(.039,.045),(.09,.05),(.098,.05),(.098,.046),(.081,.046)],china,6)
        yield from turned(p,[(.082,0),(.082,.046)],wood)
        yield from turned(p,[(.09,.051),(.096,.051)],gold,19)
    # Nocturne has a presentation case of pralines. The day suite has a
    # tiered dessert stand with individually filled macarons.
    if night:
        yield from box(.212,.033,0,.207,.021,.125,gold,19)
        yield from box(.212,.057,0,.198,.007,.118,claret,17)
        for i in range(5):
            for j in range(3):
                z,x=.057+.077*i,-.07+.07*j
                yield from box(z,.087,x,.031,.024,.029,wood if (i+j)%2 else china,6,.016)
                yield from box(z,.111,x,.02,.002,.003,gold,19)
    else:
        p=at(.208,.012)
        yield from turned(p,[(0,.072),(.028,.018),(.216,.009),(.232,.017),(.248,0)],gold,19)
        for y,r,count in ((.053,.14,8),(.159,.102,5)):
            yield from turned(p,[(y,0),(y,r),(y+.008,r),(y+.008,0)],china)
            yield from turned(p,[(y,r+.001),(y+.005,r+.001)],gold,19)
            for i in range(count):
                a=2*pi*i/count
                origin=p+Vector(((r-.04)*cos(a),y+.008,(r-.04)*sin(a)))
                for j in range(3):
                    h=j*.012
                    yield from turned(origin,[(h,.024),(h+.004,.029),(h+.009,.029),(h+.013,.024),(h+.013,0)],
                                      china if j==1 else (mint,berry,wood)[i%3],6,12)


def cabin():
    for i in range(5):
        z=-3.49+i*1.3
        yield from bevel((0,1.529,z),(.72,.041,.047),.018,graphite,6)
        for s in (-1,1):
            yield from bevel((s*.907,1.52,z),(.237,.054,.048),.016,shell,6)
            yield from bevel((s*.878,1.465,z),(.151,.009,.017),.006,lit,3)
            yield from bevel((s*1.229,1.387,z),(.23,.058,.052),.021,alloy,2,-s*.69)
            yield from bevel((s*1.255,1.305,z),(.101,.026,.06),.012,amber,6,-s*.69)
    for s in (-1,1):
        # Strakes and ceramic service panels on the roof's outer seams.
        for i in range(5):
            z=-4.1+i*1.3
            yield from bevel((s*1.206,1.826,z),(.137,.029,.592),.023,graphite,2)
            yield from bevel((s*1.206,1.854,z),(.114,.023,.563),.019,shell,9)
            for k in range(4):
                yield from bevel((s*1.206,1.878,z-.394+k*.079),(.082,.009,.021),.007,alloy,2)
            yield from bevel((s*1.206,1.877,z+.435),(.098,.006,.035),.004,amber,9)
        yield from bevel((s*.872,1.527,-1.05),(.031,.03,3.59),.019,alloy,2)
