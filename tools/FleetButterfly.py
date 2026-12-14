"""Aurora, a static, fantasy enamel inventory collectible for FleetArt.py."""
def butterfly():
    ink=(.012,.018,.041)
    silver=(.69,.83,.98)
    champagne=(.98,.58,.22)
    pool=(.04,.72,.85)
    enamel=(.041,.054,.074)
    # Layer ornamental silhouettes in the existing pickup's local frame.
    def plaque(path,h,depth,r,tint,mat=2):
        bm=bmesh.new()
        rows=[[bm.verts.new(Vector((x,y,z))*.001) for x,z in path] for y in (h-depth,h+depth)]
        for row in rows:
            bm.faces.new(row)
        for i in range(len(path)):
            bm.faces.new((rows[0][i-1],rows[0][i],rows[1][i],rows[1][i-1]))
        bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
        if r:
            bmesh.ops.bevel(bm,geom=list(bm.edges),offset=r*.001,segments=3,profile=.5,affect='EDGES',clamp_overlap=True)
        bmesh.ops.triangulate(bm,faces=list(bm.faces))
        bm.normal_update()
        for f in bm.faces:
            if f.calc_area()>1.e-12:
                for v in f.verts:
                    yield v.co.copy(),f.normal.copy(),tint,0,mat
        bm.free()
    def coin(x,z,r,h,tint,n=16):
        return plaque([(x+r*math.cos(math.tau*i/n),z+r*math.sin(math.tau*i/n)) for i in range(n)],h,.42,0,tint)
    profile=[(-17,12),(-18,128),(-14,155),(-5,179),(5,196),(11,173),(16,142),(16,34),(9,16)]
    yield from plaque(profile,0,4,1.3,silver,23)
    for face in (-1,1):
        yield from plaque([(-14,30),(-14,124),(-9,151),(3,181),(8,136),(9,48)],4.05*face,.32,.14,ink,23)
        for k in range(16):
            w=1-max(0,k-10)*.087
            x=-2+w*-.5
            z=42+k*7.6
            c=(.15+.38*k/15,.8-.57*k/15,.94)
            yield from plaque([(x-9*w,z),(x,z+4),(x+8*w,z+15),(x,z+6.5)],face*4.45,.12,0,c,23)
        for x,z in ((-8,36),(-6,79),(1,99),(-7,125),(3,140),(2,152)):
            yield from coin(x,z,.72,face*4.55,champagne,8)
    for side in (-1,1):
        def reflect(path):
            return [(x*side,z) for x,z in path]
        yield from plaque(reflect([(2,21),(4,-133),(9,-144),(32,-140),(33,-112),
                                   (28,-40),(32,17),(24,28),(11,28)]),0,9,2.6,ink,23)
        for face in (-1,1):
            yield from plaque(reflect([(5,13),(7,-131),(12,-139),(29,-136),(29,-113),
                                       (24,-38),(28,13)]),face*9.4,1,.58,champagne,23)
            yield from plaque(reflect([(7,10),(9,-130),(14,-137),(27,-133),(27,-115),
                                       (22,-38),(26,10)]),face*10.5,.93,.65,enamel,12)
            for i in range(7):
                z=-15-i*16
                yield from plaque(reflect([(10,z),(14,z-10),(22,z-14),(19,z-4)]),face*11.5,.48,.28,ink)
                yield from plaque(reflect([(12,z-2),(16,z-8),(21,z-11),(18,z-5)]),face*12,.18,0,
                                   (.075+i*.047,.82-i*.082,.94),23)
            for radius,h,c in ((12,11.5,ink),(10.5,12.2,champagne),(9.1,12.8,ink),(6,13.4,pool),(4.6,14,silver)):
                yield from coin(17*side,13,radius,h*face,c,28)
            for k in range(8):
                a=k*math.pi/4
                yield from coin(17*side+7.5*math.cos(a),13+7.5*math.sin(a),.58,face*13.25,champagne,8)
            yield from coin(18*side,-127,4.7,face*11.8,champagne)
            yield from coin(18*side,-127,3.4,face*12.36,ink)
            yield from coin(18*side,-127,2.0,face*12.9,pool)


def bake_butterfly():
    import io
    rows=list(butterfly())
    assert 0<len(rows)//3<20000
    raw=archive.read_bytes()
    assert raw[:4]==b"FAR2"
    pos=4
    for i in range(26):
        start=pos
        n,m=struct.unpack_from("<II",raw,pos)
        pos+=8+n*vertex.size+2*m
    buf=io.BytesIO()
    encode(buf,rows)
    tmp=work/"aurora.tmp"
    tmp.write_bytes(raw[:start]+buf.getvalue()+raw[pos:])
    tmp.replace(archive)
    print("Aurora triangles",len(rows)//3,flush=True)
