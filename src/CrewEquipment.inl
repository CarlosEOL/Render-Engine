// Parts use the same +Z forward, metre-scale bind pose as the baked suit.
// Every vertex belongs to exactly one joint, including the visor and face.
namespace {
constexpr int skinFinish=27,eyeFinish=28,clearVisor=29;

void CrewFace(Suit& g,bool woman,bool detail,bool helmet=true){
    const V skin=woman?V(.63f,.335f,.231f):V(.45f,.218f,.136f);
    const V hair=woman?V(.107f,.04f,.019f):V(.042f,.02f,.012f);
    // Padded communications cowl. Its rolled edge seats behind the jaw
    // and around the temples without crossing the forehead.
    if(helmet)g.oval({0,1.751f,-.024f},{.127f,.152f,woman?.083f:.096f},V(.021f,.029f,.042f),detail?20:8,detail?10:5,Fabric);
    if(!detail){
        g.oval({0,1.748f,.009f},{.078f,.108f,.104f},skin,8,6,skinFinish);
        g.oval({0,1.813f,.012f},{.083f,.055f,.092f},hair,8,5,Matte);
        for(float s:{-1.f,1.f})g.oval({s*.032f,1.749f,.103f},{.017f,.006f,.008f},hair,5,4,Matte);
        return;
    }
    // Height, half width, front depth, rear depth and nose projection. The
    // orbit, cheek and jaw are part of one continuous surface, so the seal
    // stays behind the face as the head turns independently from the body.
    struct Section{float y,x,z,rear,nose;};
    constexpr Section rows[]={
        {1.631f,.009f,.086f,.058f,0}, {1.633f,.021f,.096f,.038f,0},
        {1.637f,.033f,.102f,.012f,0}, {1.644f,.044f,.104f,-.012f,0},
        {1.652f,.052f,.104f,-.035f,0}, {1.660f,.058f,.102f,-.048f,0},
        {1.666f,.061f,.100f,-.056f,0}, {1.671f,.062f,.0996f,-.062f,0},
        {1.676f,.063f,.100f,-.066f,0}, {1.683f,.064f,.101f,-.071f,0},
        {1.689f,.065f,.102f,-.075f,0}, {1.695f,.066f,.102f,-.0785f,0},
        {1.701f,.067f,.1016f,-.081f,.001f}, {1.703f,.0676f,.1015f,-.082f,.003f},
        {1.705f,.068f,.1014f,-.083f,.007f}, {1.707f,.0685f,.1013f,-.0835f,.013f},
        {1.709f,.069f,.1011f,-.084f,.019f}, {1.712f,.070f,.101f,-.0845f,.024f},
        {1.715f,.071f,.1009f,-.085f,.025f}, {1.718f,.072f,.1007f,-.086f,.024f},
        {1.722f,.073f,.1004f,-.087f,.021f}, {1.727f,.074f,.1f,-.088f,.018f},
        {1.733f,.075f,.099f,-.089f,.015f}, {1.739f,.075f,.0985f,-.09f,.013f},
        {1.745f,.075f,.098f,-.091f,.011f}, {1.750f,.075f,.098f,-.092f,.009f},
        {1.755f,.075f,.099f,-.092f,.006f}, {1.760f,.076f,.101f,-.092f,.004f},
        {1.765f,.076f,.103f,-.092f,.002f}, {1.770f,.076f,.104f,-.092f,.001f},
        {1.777f,.076f,.104f,-.091f,0}, {1.79f,.075f,.101f,-.089f,0},
        {1.805f,.072f,.095f,-.087f,0}, {1.829f,.062f,.075f,-.077f,0},
        {1.845f,.045f,.054f,-.057f,0}, {1.856f,.014f,.023f,-.022f,0}};
    const float scale=woman?.95f:1.f;
    auto gauss=[](float a){return std::exp(-a*a);};
    auto height=[&](int i){
        const float y=rows[i].y;
        return y+(woman?.007f:.002f)*(1.f-glm::smoothstep(1.631f,1.675f,y));
    };
    auto width=[&](int i){
        const float jaw=1.f-glm::smoothstep(woman?1.662f:1.651f,1.725f,rows[i].y);
        return scale*rows[i].x*(1.f+(woman?-.16f:.033f)*jaw);
    };
    const float pupilX=woman?.0307f:.0324f,eyeY=1.746f;
    auto cheekPlane=[&](float u,float d,float y){
        return glm::mix(d,std::sqrt(std::max(0.f,1-u*u*u*u)),.43f*gauss((y-1.735f)/.055f));
    };
    // Work in metres on one continuous surface. The soft tissue under
    // the eyes follows the cheekbones down to the corners of the mouth.
    auto profile=[&](int i,float x){
        const auto& p=rows[i];
        const float u=x/width(i),d=std::sqrt(std::max(0.f,1-u*u)),y=height(i);
        const float ax=std::abs(x);
        const float cheek=gauss((ax-(woman?.035f:.043f))/.023f)*gauss((y-1.723f)/.022f);
        const float orbit=gauss((ax-pupilX)/.018f)*gauss((y-eyeY)/.010f);
        const float ridge=gauss((ax-.027f)/.025f)*gauss((y-1.761f)/.0075f);
        const float tip=gauss((y-1.714f)/.006f);
        const float bridge=gauss(x/((woman?.0096f:.0105f)+.0016f*tip))*p.nose*(woman?.782f:1.f);
        const float wing=gauss((ax-(woman?.0122f:.0131f))/.0052f)*gauss((y-1.710f)/.0057f);
        const float philtrum=gauss((ax-.0046f)/.0028f)*gauss((y-1.696f)/.006f);
        const float muzzle=gauss(x/.022f)*gauss((y-1.686f)/.012f);
        const float chin=woman?-.0036f*gauss(x/.027f)*gauss((y-1.670f)/.009f)
                              :.002f*gauss(x/.020f)*gauss((y-1.651f)/.012f);
        const float hollow=gauss((ax-.046f)/.013f)*gauss((y-1.688f)/.023f);
        const float plane=cheekPlane(u,d,y);
        return (p.z+p.rear)*.5f+(p.z-p.rear)*.5f*plane+
            d*((woman?.0058f:.0052f)*cheek-.0036f*orbit+(woman?.0022f:.0041f)*ridge+
               bridge+.0067f*wing+.0012f*philtrum+(woman?.0026f:.0038f)*muzzle+
               chin-(woman?.00055f:.0031f)*hollow);
    };
    auto face=[&](float x,float y){
        int i=1;
        while(i+1<int(std::size(rows)) && height(i)<y)++i;
        float t=(y-height(i-1))/(height(i)-height(i-1));
        return glm::mix(profile(i-1,x),profile(i,x),t);
    };
    // The female jaw and throat share a continuous surface. From the
    // collar, the front turns back down under the chin while the sides
    // keep rising toward the ears. A horizontal slice cannot do both.
    struct NeckRing{float frontY,frontZ,sideY,sideX,sideZ,rearZ;};
    constexpr NeckRing neck[]={
        {1.568f,.052f,1.568f,.060f,-.012f,-.078f},
        {1.588f,.046f,1.588f,.052f,-.013f,-.070f},
        {1.603f,.042f,1.603f,.046f,-.013f,-.066f},
        {1.618f,.039f,1.618f,.042f,-.012f,-.063f},
        {1.630f,.040f,1.632f,.040f,-.011f,-.061f},
        {1.639f,.044f,1.642f,.040f,-.008f,-.060f},
        {1.644f,.050f,1.649f,.041f,-.004f,-.060f},
        {1.645f,.058f,1.654f,.042f, .000f,-.060f},
        {1.644f,.067f,1.658f,.043f, .004f,-.061f},
        {1.642f,.078f,1.661f,.044f, .008f,-.062f},
        {1.643f,.086f,1.664f,.0455f,.011f,-.063f},
        {1.647f,.092f,1.667f,.047f, .013f,-.0635f},
        {1.653f,.095f,1.670f,.0485f,.015f,-.064f},
        {1.660f,.096f,1.672f,.0495f,.016f,-.0645f},
        {1.667f,.095f,1.674f,.0505f,.017f,-.065f}
    };
    // Sweep the jaw angle up toward the ear. Leave the mouth and the
    // eye patches on their original sampling plane.
    auto jawPoint=[&](V p){
        if(woman){
            const float lift=glm::smoothstep(1.61f,1.665f,p.y)*(1.f-glm::smoothstep(1.677f,1.722f,p.y));
            p.y+=.014f*lift*(1.f-glm::smoothstep(-.034f,.078f,p.z));
        }
        return p;
    };
    constexpr int jawEnd=8; // rejoin the shared face below the lower lip
    const int extra=woman?int(std::size(neck))-jawEnd:0;
    const int faceRows=int(std::size(rows))+extra;
    const unsigned faceBegin=unsigned(g.mesh.vertices.size());
    constexpr int columns=96;
    g.loft(faceRows,columns,skin,skinFinish,[&](int i,int,float a){
        a+=.56f*std::cos(a);
        const float u=std::cos(a),z=std::sin(a);
        if(woman && i<int(std::size(neck))){
            const auto& r=neck[i];
            const float front=std::max(z,0.f);
            const float y=glm::mix(r.sideY,r.frontY,front*front);
            const float band=gauss((std::abs(u)-.55f-5.0f*(y-1.596f))/.155f)*
                             gauss((y-1.618f)/.028f)*front;
            const float depth=z>0?cheekPlane(u,z,y)*(r.frontZ-r.sideZ):z*(r.sideZ-r.rearZ);
            return jawPoint({(r.sideX+.0027f*band)*u,y,r.sideZ+depth+.002f*z*band});
        }
        i-=extra;
        const auto& p=rows[i];
        const float x=width(i)*u;
        return jawPoint({x,height(i),z>0?profile(i,x):(p.z+p.rear)*.5f+(p.z-p.rear)*.5f*z});
    });
    // Diffuse the cheek normals over adjoining meridians, keeping the
    // bridge, nose and nostrils sharp. This softens bands at the jaw.
    for(int j=0;j<columns;++j){
        V previous=g.mesh.vertices[faceBegin+j].normal;
        for(int i=1;i+1<faceRows;++i){
            const auto index=faceBegin+i*columns+j;
            auto& v=g.mesh.vertices[index];
            const V n=v.normal;
            const float strength=glm::smoothstep(.012f,.03f,std::abs(v.position.x));
            v.normal=glm::normalize(n+.73f*strength*(previous+g.mesh.vertices[index+columns].normal));
            previous=n;
        }
    }
    for(size_t i=faceBegin;i<g.mesh.vertices.size();++i){
        auto& v=g.mesh.vertices[i];
        const auto& p=v.position;
        if(woman && i<faceBegin+std::size(neck)*columns){
            const float throat=1.f-glm::smoothstep(.042f,.084f,p.z);
            const float shadow=.12f+.28f*gauss((p.y-1.647f)/.021f)+.16f*gauss((p.y-1.594f)/.008f);
            v.color*=1.f-throat*shadow*(1.f-glm::smoothstep(1.648f,1.676f,p.y));
        }
        if(p.z<.04f)continue;
        float x=std::abs(p.x),y=p.y;
        // Round the shading across the sharply curving underside of the
        // tip, keeping two small occluded areas around the nostrils.
        const float tip=gauss(x/.016f)*gauss((y-1.708f)/.0056f);
        v.normal=glm::normalize(v.normal+Z*(.64f*tip));
        const float nostril=gauss((x-.009f)/.0036f)*gauss((y-1.706f-.28f*(x-.009f))/.00165f);
        const float orbit=gauss((x-pupilX)/.019f)*gauss((y-1.751f)/.009f);
        const float blush=gauss((x-.042f)/.020f)*gauss((y-1.720f)/.014f);
        const float underLip=gauss(x/.014f)*gauss((y-1.673f)/.0035f);
        const float fold=gauss((x-.018f+.37f*(y-1.704f))/.0038f)*gauss((y-1.697f)/.012f);
        const float stubble=(1.f-glm::smoothstep(1.652f,1.688f+.35f*x,y))*(1.f-.8f*gauss(x/.019f)*gauss((y-1.68f)/.012f));
        const float corner=gauss((x-.025f)/.0033f)*gauss((y-1.687f)/.0027f);
        v.color*=(1.f-.83f*nostril-.23f*orbit-.17f*underLip-.07f*fold-.19f*corner)
                 *(V(1)+blush*V(.072f,-.09f,-.056f)+tip*V(.052f,-.03f,-.027f));
        if(!woman)v.color*=V(1)-stubble*V(.36f,.24f,.16f)*glm::smoothstep(.04f,.061f,p.z);
    }
    if(helmet){
        g.cylinder({0,1.595f,0},{0,1.699f,0},.056f,seal,16,Fabric);
        g.oval({0,1.629f,.012f},{.083f,.031f,.061f},seal,18,9,Fabric);
    }else if(!woman){
        const auto first=g.mesh.vertices.size();
        g.loft(9,40,skin,skinFinish,[&](int i,int,float a){
            constexpr float radius[]={.069f,.065f,.062f,.058f,.056f,.055f,.055f,.057f,.052f};
            const float t=i/8.f;
            const float tendon=gauss((std::abs(std::cos(a))-.43f-.72f*t)/.16f)*std::max(0.f,std::sin(a));
            const float r=radius[i]+.0036f*tendon;
            return V(r*std::cos(a),1.56f+i*.018f,1.08f*r*std::sin(a)-.009f-.009f*t);
        });
        for(auto i=first;i<g.mesh.vertices.size();++i){
            auto& v=g.mesh.vertices[i];
            const float y=v.position.y;
            v.color*=.91f-.34f*glm::smoothstep(1.610f,1.666f,y)-.25f*(1.f-glm::smoothstep(1.59f,1.608f,y));
        }
    }
    // Sweep one asymmetric fringe back toward the bun. The close crop
    // uses a receding temple and a finer taper around the hairline.
    const unsigned cap=unsigned(g.mesh.vertices.size());
    constexpr int sections=15,strands=96;
    g.loft(sections,strands,hair,Matte,[&](int i,int,float a){
        const float x=std::cos(a),z=std::sin(a);
        const float temple=glm::smoothstep(.025f,woman?.59f:.69f,z);
        const float part=gauss((x+.48f)/.17f);
        const float crown=glm::smoothstep(-.73f,.015f,z);
        float line=1.687f+.065f*crown;
        if(woman){
            line+=temple*(.047f+.007f*part-.016f*x-.008f*gauss((x-.24f)/.52f));
            line-=gauss((z-.235f)/.115f)*.031f;
        }else{
            line+=temple*(.054f-.005f*gauss(x/.28f)+.0009f*std::sin(13*a));
            line-=gauss((z-.25f)/.09f)*.012f;
        }
        const float t=std::max(i-1,0)/float(sections-2);
        const float y=glm::mix(line,1.856f,std::sin(t*1.57f));
        int row=1;
        while(row+1<int(std::size(rows)) && rows[row].y<y)++row;
        auto scalp=[&](int n){
            const auto& r=rows[n];
            return V(width(n)*x,r.y,z>0?profile(n,width(n)*x):(r.z+r.rear)*.5f+(r.z-r.rear)*.5f*z);
        };
        V p=glm::mix(scalp(row-1),scalp(row),(y-rows[row-1].y)/(rows[row].y-rows[row-1].y));
        const float volume=.5f+.5f*std::sin(22*a+5*t+1.2f*std::sin(9*a+t));
        const float sweep=temple*(1.f-part)*std::sin(t*pi)*(1.f-t);
        const auto normal=glm::normalize(V(x,2.6f*t*t,z));
        const float thick=woman?.003f+.005f*t+.0023f*volume*(1.f-t)+.009f*sweep
                               :.0015f+.004f*t+.0014f*volume;
        p+=normal*(i?thick:-.002f);
        if(woman)p.x+=.004f*sweep;
        if(i==sections-1)p.y=woman?1.866f:1.864f;
        return p;
    },false);
    for(int i=0;i<sections;++i)for(int j=0;j<strands;++j){
        auto& v=g.mesh.vertices[cap+i*strands+j];
        float a=2*pi*j/strands,t=float(i)/(sections-1);
        float wave=22*a+5*t+1.2f*std::sin(9*a+t);
        if(woman)v.color*=.84f+.22f*std::sin(wave-12*t)+.105f*std::cos(3.1f*wave)+.39f*std::sin(pi*t);
        else v.color=glm::mix(.36f*skin,hair*(.98f+.16f*std::cos(3.1f*wave)),glm::smoothstep(0.f,.27f,t));
    }
    const unsigned apex=g.vertex({0,woman?1.867f:1.865f,0},Y,hair,Matte);
    const unsigned rimStart=cap+(sections-1)*strands;
    for(int j=0;j<strands;++j)
        g.mesh.indices.insert(g.mesh.indices.end(),{apex,rimStart+(j+1)%strands,rimStart+j});
    // Small surface patches follow the same sampled face as the head. Keep
    // a single material per patch so GL and DX12 agree along the eyelids.
    auto surfaceNormal=[&](float x,float y){
        constexpr float e=.0007f;
        return glm::normalize(V(face(x-e,y)-face(x+e,y),face(x,y-e)-face(x,y+e),2*e));
    };
    auto patch=[&](int nx,int ny,auto sample){
        for(int i=0;i<nx;++i)for(int j=0;j<ny;++j){
            const unsigned d=sample(2.f*i/(nx-1)-1.f,float(j)/(ny-1));
            if(i && j)g.mesh.indices.insert(g.mesh.indices.end(),{d-ny-1,d-1,d,d-ny-1,d,d-ny});
        }
    };
    // Each lip has a separate roll, meeting at a shaded line between
    // the corners. A subtle dip breaks up the bow of the upper lip.
    patch(41,21,[&](float u,float t){
        const float x=(woman?.0246f:.026f)*u,v=2.f*t-1.f;
        const float bow=gauss((std::abs(u)-.24f)/.18f);
        const float edge=std::pow(1.002f-u*u,.73f);
        const float seam=1.683f+(woman?.0036f:.0046f)*u*u+.00045f*bow-.00048f*u;
        const float y=seam+v*edge*(v>0?.0056f+.0016f*bow:.008f);
        const float roll=std::sin(std::abs(v)*pi);
        const float z=.00052f+edge*(woman?.77f:.93f)*
            (.0017f*(1-v*v)+(v>0?.0025f:.0031f)*roll);
        const V lip=woman?skin*V(.92f,.389f,.457f):skin*V(.90f,.62f,.65f);
        const float crease=gauss(v/.104f);
        V color=lip*((v>0?.78f:1.02f)-.59f*crease+.09f*roll);
        const float blend=glm::smoothstep(.69f,1.02f,std::max(std::abs(v),std::abs(u)));
        color=glm::mix(color,skin*(1.f-.31f*crease),blend);
        const float slope=std::sin(2*pi*std::abs(v)-.5f*pi)*(v>0?.56f:-.47f);
        const V n=glm::normalize(surfaceNormal(x,y)+Y*(slope*edge*(1-blend))+.08f*x/.025f*X);
        return g.vertex({x,y,face(x,y)+z},n,color,skinFinish);
    });
    for(float s:{-1.f,1.f}){
        const float center=s*pupilX,halfWidth=woman?.0151f:.0156f;
        // An off-centre peak to the upper lid and a flatter lower arc
        // reveal part of the iris. Both lids meet the same corneal edge.
        auto eye=[&](float u,float t,int lid){
            const float x=center+halfWidth*u,out=u*s;
            const float span=std::pow(1.003f-u*u,woman?.74f:.86f);
            const float line=eyeY+out*(woman?.00120f:.00098f);
            const float upper=span*(woman?.00458f:.00423f)*(1.f-(woman?.20f:.32f)*out);
            const float lower=span*(woman?.00434f:.00398f)*(1.f+.19f*out);
            const float edge=lid<0?0.f:lid>0?1.f:t;
            const float distance=lid<0?1-t:lid>0?t:0.f;
            const float y=line+glm::mix(-lower,upper,edge)+
                          lid*distance*(.0006f+span*(lid>0?.0067f:.0046f));
            const float dx=x-center+.00044f*s,dy=y-eyeY-.00054f,r=std::hypot(dx,dy);
            const V cornea=glm::normalize(V(dx/.011f,dy/.011f,1.f));
            const float h=.00067f+.0024f*span;
            if(!lid){
                const V iris=woman?V(.041f,.213f,.175f):V(.245f,.109f,.035f);
                const float spoke=std::sin(17.f*std::atan2(dy,dx)+r*1800.f);
                V color=iris*(1.14f-88.f*dy+.13f*spoke);
                color+=V(.067f,.031f,.007f)*gauss((r-.0034f)/.00065f);
                color=glm::mix(V(.003f,.002f,.004f),color,glm::smoothstep(.00270f,.00342f,r));
                color*=1.f-.77f*glm::smoothstep(.00488f,.00605f,r);
                const V sclera=V(.76f,.729f,.68f)*(.48f+.51f*span);
                color=glm::mix(color,sclera,glm::smoothstep(.006f,.00665f,r));
                color=glm::mix(color,skin*V(.82f,.46f,.48f),1.f-glm::smoothstep(-1.f,-.70f,out));
                color*=.92f-.54f*glm::smoothstep(.59f,1.f,t);
                const float bulge=.00142f*span*4*t*(1-t);
                return g.vertex({x,y,face(x,y)+h+bulge},cornea,color,eyeFinish);
            }
            const float fold=gauss((distance-.58f)/.113f);
            const float rim=gauss((distance-.21f)/.22f);
            const float z=glm::mix(h,.00051f,distance)+span*(rim*.00084f-fold*.00034f);
            V color=skin*(.85f+.14f*distance-(lid>0?.26f:.076f)*fold);
            if(lid>0){
                const float lashes=1.f-glm::smoothstep(.12f,(woman?.40f:.28f)+.10f*out,distance);
                color=glm::mix(color,.44f*hair,lashes*glm::smoothstep(-1.f,-.4f,out));
            }else color*=1.f-.32f*gauss(distance/.14f)-.10f*rim;
            const V n=glm::normalize(surfaceNormal(x,y)+float(lid)*Y*span*(.30f*rim-.16f*fold));
            return g.vertex({x,y,face(x,y)+z},n,color,skinFinish);
        };
        patch(41,19,[&](float u,float t){return eye(u,t,0);});
        for(int lid:{-1,1})patch(41,8,[&](float u,float t){return eye(u,t,lid);});
        // Follow the brow ridge. The inner ends are full and feathered,
        // thinning to fine tails as the bone turns around the temple.
        patch(37,7,[&](float u,float v){
            const float t=(1+s*u)*.5f;
            const float x=(.0115f+t*.046f)*s*scale;
            const float raised=std::sin(pi*t)*(.57f+.80f*t);
            const float w=(woman?.0025f:.0033f)*(.87f+.26f*raised-.8f*t*t);
            const float y=1.7569f+(woman?.002f:0.f)+(woman?.0049f:.0042f)*raised+
                          .00155f*(1-t)-.00068f*s*t+(2*v-1)*w;
            const float taper=glm::smoothstep(0.f,.105f,t)*(1.f-glm::smoothstep(.91f,1.f,t));
            const float fibre=.84f+.14f*std::sin(141*t-6*v);
            const float density=taper*glm::smoothstep(0.f,.24f,std::min(v,1-v));
            const V color=glm::mix(.89f*skin,hair*fibre,density);
            return g.vertex({x,y,face(x,y)+.00054f+.00079f*density},surfaceNormal(x,y),color,skinFinish);
        });
        // Turn the outer ear rim inward to form the helix, a secondary
        // ridge and the recessed bowl, all in one connected surface.
        const auto earStart=g.mesh.vertices.size();
        constexpr int earSides=24;
        constexpr float radius[]={.80f,.95f,1.f,.95f,.81f,.68f,.51f,.38f,.26f,.14f};
        constexpr float relief[]={-.013f,-.004f,.002f,.006f,.008f,.004f,.005f,.003f,.001f,0.f};
        g.loft(int(std::size(radius)),earSides,skin,skinFinish,[&](int k,int,float a){
            const float up=radius[k]*std::sin(a),forward=radius[k]*std::cos(a)*s;
            const float z=.004f+.015f*forward*(1.f+.16f*up)-.005f*up;
            // Tuck in the outer rim but keep the recessed bowl clear of
            // the temple so the scalp cannot show through its centre.
            const float inset=woman?.002f*radius[k]-.0026f*glm::smoothstep(5.f,9.f,float(k)):0.f;
            return V(s*scale*(.075f+relief[k]-.26f*z+.003f*up-inset),1.727f+.029f*scale*up,z);
        });
        for(auto k=earStart;k<g.mesh.vertices.size();++k){
            auto& v=g.mesh.vertices[k];
            const float depth=glm::smoothstep(4.f,9.f,float((k-earStart)/earSides));
            v.color*=glm::mix(V(1.f,.92f,.89f),V(.56f,.39f,.35f),depth);
        }
        if(helmet){
            g.oval({s*.112f,1.734f,.012f},{.029f,.078f,.067f},graphite,10,6,Matte);
            g.oval({s*.095f,1.734f,.031f},{.017f,.067f,.053f},seal,10,6,Fabric);
        }
    }
}

// The shell starts at the perimeter of the window and ends at the rear
// pole. A matching removable lens spans the opening. No opaque sphere or
// painted substitute for the crew member sits directly behind the glass.
void CrewHelmet(Suit& g,bool woman,bool detail,bool lens){
    const V center(0,1.755f,0),radii(.176f,.181f,.183f);
    const int sides=detail?40:12;
    auto section=[&](float a,float t,float lift){
        const float x=std::cos(a),y=std::sin(a);
        const float edge=.76f+.248f*x*x+.285f*x*x*y*y;
        const float angle=t<0?edge*(1+t):glm::mix(edge,pi,t);
        const V n(std::sin(angle)*x,std::sin(angle)*y,std::cos(angle));
        V p=center+(radii+lift)*n;
        // Turn the inner padding down beneath the chin. The shell and
        // the removable visor still meet on the original rim.
        if(woman && lift<0)p.y+=.58f*lift*glm::smoothstep(.28f,.98f,-y);
        return p;
    };
    if(lens){
        const int n=detail?6:2;
        g.loft(n,sides,{.24f,.151f,.058f},clearVisor,[&](int i,int,float a){
            return section(a,(i+1.f)/n-1,.003f);
        },false);
        auto pole=g.vertex(center+Z*(radii.z+.003f),Z,{.24f,.151f,.058f},clearVisor);
        for(int j=0;j<sides;++j)g.mesh.indices.insert(g.mesh.indices.end(),{pole,unsigned(j),unsigned((j+1)%sides)});
        for(auto& v:g.mesh.vertices)v.normal=glm::normalize((v.position-center)/(radii*radii));
        return;
    }
    const int n=detail?9:4;
    g.loft(n,sides,white,Metal,[&](int i,int,float a){return section(a,float(i)/n,0);},false);
    auto pole=g.vertex(center-Z*radii.z,-Z,white,Metal);
    const unsigned last=(n-1)*sides;
    for(int j=0;j<sides;++j)g.mesh.indices.insert(g.mesh.indices.end(),{pole,last+(j+1)%sides,last+j});
    for(auto& v:g.mesh.vertices)v.normal=glm::normalize((v.position-center)/(radii*radii));
    g.loft(3,sides,seal,Matte,[&](int i,int,float a){
        return section(a,i==2?.052f:0.f,i==0?-.022f:i==1?.008f:0.f);
    },false);
    if(detail){
        g.loft(2,sides,gold,Metal,[&](int i,int,float a){return section(a,.009f*i,.009f-.001f*i);},false);
        g.loft(2,sides,graphite,Fabric,[&](int i,int,float a){
            // Keep the lower liner outside the cheek contour.
            float depth=.048f-(woman?.016f:0.f)*glm::smoothstep(.25f,.74f,-std::sin(a));
            return section(a,0,-.022f-depth*i);
        },false);
        g.box({0,1.719f,-.181f},{.083f,.033f,.019f},.008f,graphite);
        g.box({0,1.719f,-.193f},{.066f,.008f,.005f},.002f,cyan,Lamp);
    }
    for(float s:{-1.f,1.f}){
        V pivot(s*.159f,1.74f,.012f);
        if(detail){
            g.cylinder(pivot,pivot+X*(.026f*s),.056f,graphite,12);
            g.cylinder(pivot+X*(.025f*s),pivot+X*(.033f*s),.041f,ivory,12);
        }
        g.box({s*.15f,1.831f,.047f},{.052f,.054f,.118f},.012f,grey,Metal);
        V lamp(s*.15f,1.831f,.106f);
        if(detail)g.cylinder(lamp,lamp+Z*.017f,.019f,graphite,14);
        else lamp.z-=.017f;
        g.cylinder(lamp+.016f*Z,lamp+.021f*Z,.014f,white,12,Headlamp);
        if(detail)g.cylinder(pivot+X*(.032f*s),pivot+X*(.038f*s),.023f,woman?blue:red,12);
    }
    CrewFace(g,woman,detail);
}
}

Mesh Wearable(bool detailed,Style style,Part part){
    Suit g(style);
    if(style!=Style::Man && style!=Style::Woman)return {};
    const bool woman=style==Style::Woman;
    g.distantLOD=!detailed;
    g.joint=Head;
    if(part==Part::UnderHelmet || part==Part::Glazing){
        CrewHelmet(g,woman,detailed,part==Part::Glazing);
    }else if(part==Part::Survey){
        // Twin rangefinders on a rubberised instrument bridge.
        g.box({0,1.899f,.1f},{.139f,.054f,.079f},.012f,ivory);
        for(float s:{-1.f,1.f}){
            V p(.036f*s,1.899f,.135f);
            g.cylinder(p,p+.022f*Z,.024f,graphite,16);
            g.cylinder(p+.021f*Z,p+.024f*Z,.016f,blue,14);
            g.cylinder(p+.024f*Z,p+.025f*Z,.006f,cyan,10,Lamp);
        }
    }else if(part==Part::Elite){
        g.box({0,1.894f,.109f},{.189f,.046f,.094f},.015f,graphite,Metal);
        g.box({0,1.895f,.156f},{.159f,.009f,.009f},.002f,gold,Metal);
        for(float s:{-1.f,1.f}){
            g.box({s*.187f,1.74f,.005f},{.029f,.125f,.085f},.012f,graphite,Metal);
            for(int i=-1;i<=1;++i)g.box({s*.202f,1.74f+i*.022f,.005f},{.006f,.009f,.057f},0,i?gold:cyan,i?Metal:Lamp);
        }
    }else if(part==Part::Insignia){
        g.joint=Body;
        V p(-.173f,1.448f,.188f);
        g.cylinder(p-.01f*Z,p+.006f*Z,.026f,gold,16);
        g.cylinder(p+.005f*Z,p+.009f*Z,.021f,blue,16);
        g.cylinder(p+.008f*Z,p+.011f*Z,.011f,gold,6);
    }else{
        const bool heavy=part==Part::HeavyX || part==Part::HeavyNegX;
        const float s=part==Part::ScoutX || part==Part::HeavyX?1.f:-1.f;
        g.joint=s>0?ArmX:ArmNegX;
        // The armour follows the shoulder, clear of the wrist and chest
        // sockets. Taper the outer edge of the heavy plate over the deltoid.
        const float fit=woman?.91f:1.f;
        const V mount(.29f*s,1.48f,0);
        const V panel=mount+V(.132f*s*fit,0,0);
        g.box(panel,{.04f,heavy?.195f:.114f,heavy?.178f:.118f},.016f,heavy?graphite:grey,Metal);
        g.box(panel+V(.022f*s,0,0),{.014f,.083f,.083f},.007f,ivory);
        g.box(panel+V(.03f*s,0,0),{.006f,.012f,.059f},0,cyan,Lamp);
        if(heavy){
            g.box(mount+V(.066f*s,.089f,0),{.144f*fit,.056f,.183f},.018f,grey,Metal);
            for(float y:{-.062f,-.079f})
                g.box(panel+V(.02f*s,y,0),{.009f,.009f,.118f},0,red,Metal);
        }
    }
    return std::move(g.mesh);
}

Mesh BuildCrew(bool detailed,Style style){
    auto mesh=Build(detailed,style);
    if(style!=Style::Man && style!=Style::Woman)return mesh;
    // The legacy bake has a closed shell behind its lens. Replace that
    // joint alone, retaining the authored sleeve split and index order.
    std::erase_if(mesh.indices,[&](unsigned i){return mesh.vertices[i].joint==float(Head);});
    // The baked shell decimates each band independently. Match the cloth
    // underlay to the sleeve, and bridge the collar with a continuous seal.
    for(auto& v:mesh.vertices){
        const int joint=int(v.joint);
        bool collar=joint==Body && v.position.y>1.55f && std::hypot(v.position.x,v.position.z)<.17f;
        bool sleeve=(joint==ArmX || joint==ArmNegX) && v.position.y<1.423f && v.position.y>1.26f;
        if(!collar && !sleeve)continue;
        if((v.color.x>.56f && v.color.y<.14f) || (v.color.x<.06f && v.color.y>.24f && v.color.z>.28f))
            v.color=collar?graphite:white;
    }
    if(detailed){
        Suit c(style);
        // Roll the upper seal inward until it seats behind the helmet.
        // Cover the old faceted socket without a flat cap across the neck.
        c.loft(9,44,graphite,Matte,[](int i,int,float angle){
            constexpr float r[]={.147f,.166f,.169f,.173f,.174f,.170f,.149f,.123f,.102f};
            constexpr float y[]={1.536f,1.55f,1.572f,1.582f,1.598f,1.604f,1.612f,1.628f,1.65f};
            return V(r[i]*std::cos(angle),y[i],r[i]*std::sin(angle));
        },false);
        c.cylinder({0,1.565f,0},{0,1.58f,0},.175f,rim,44,Metal);
        c.cylinder({0,1.59f,0},{0,1.596f,0},.175f,grey,44,Metal);
        for(float s:{-1.f,1.f}){
            c.joint=s>0?ArmX:ArmNegX;
            const V shoulder(.29f*s,1.48f,0),elbow(.34f*s,1.16f,0);
            const auto axis=glm::normalize(shoulder-elbow);
            const auto across=glm::cross(axis,Z);
            const float size=style==Style::Woman?.855f:1.f;
            // A continuous woven cuff covers the old decimated stripes.
            c.loft(5,20,ivory,Fabric,[&](int i,int,float a){
                const float height[]={-.215f,-.211f,-.165f,-.092f,-.088f};
                const float radius[]={.078f,.100f,.103f,.107f,.087f};
                return shoulder+axis*height[i]+size*radius[i]*(across*std::cos(a)+1.08f*Z*std::sin(a));
            },false);
            c.cylinder(shoulder-.154f*axis,shoulder-.13f*axis,.115f*size,graphite,20,Matte);
        }
        for(unsigned i:c.mesh.indices)mesh.indices.push_back(unsigned(mesh.vertices.size())+i);
        mesh.vertices.insert(mesh.vertices.end(),c.mesh.vertices.begin(),c.mesh.vertices.end());
    }
    auto head=Wearable(detailed,style,Part::UnderHelmet);
    for(unsigned i:head.indices)mesh.indices.push_back(unsigned(mesh.vertices.size())+i);
    mesh.vertices.insert(mesh.vertices.end(),head.vertices.begin(),head.vertices.end());
    return mesh;
}

// The pod shows the fitted thermal layer on its own. Use the pressure
// suit's joint order and vertical landmarks, but bring the limbs in to
// their natural resting width without the rigid arm and hip bearings.
Mesh BuildUnderlayer(Style style,int* baseIndexCount){
    if(style!=Style::Man && style!=Style::Woman)return {};
    Suit g(style);
    const bool woman=style==Style::Woman;
    const V knit(.088f,.153f,.212f),stretch(.025f,.043f,.073f),storm(.048f,.081f,.122f);
    const V trim=woman?V(.046f,.664f,.673f):V(.99f,.341f,.061f);
    const V yoke(.55f,.61f,.64f);
    struct Ring{float y,x,rx,rz,z=0;};
    // A narrow contrast tape follows the edge of the yoke. Its contour,
    // including the centre dip, is sewn into the same surface as the knit.
    constexpr Ring torso[]={
        {1.034f,0,.157f,.107f},{1.041f,0,.171f,.117f},{1.045f,0,.171f,.117f},
        {1.087f,0,.166f,.114f},{1.092f,0,.166f,.114f},{1.096f,0,.158f,.109f},
        {1.108f,0,.16f,.111f,.003f},{1.13f,0,.157f,.111f,.007f},
        {1.174f,0,.155f,.109f,.01f},{1.223f,0,.16f,.111f,.006f},
        {1.276f,0,.172f,.117f,-.001f},{1.321f,0,.181f,.122f,-.008f},
        {1.36f,0,.186f,.126f,-.012f},{1.395f,0,.188f,.126f,-.014f},
        {1.415f,0,.188f,.124f,-.015f},{1.42f,0,.188f,.123f,-.015f},
        {1.437f,0,.187f,.12f,-.016f},{1.441f,0,.187f,.119f,-.016f},
        {1.476f,0,.186f,.109f,-.015f},{1.506f,0,.181f,.095f,-.014f},
        {1.531f,0,.132f,.085f,-.012f},{1.546f,0,.09f,.084f,-.01f},
        {1.552f,0,.085f,.083f,-.011f},{1.557f,0,.082f,.082f,-.012f},
        {1.579f,0,.076f,.075f,-.012f},{1.584f,0,.075f,.074f,-.011f},
        {1.594f,0,.074f,.072f,-.01f},{1.597f,0,.07f,.07f,-.01f}};
    constexpr int width=64;
    g.loft(int(std::size(torso)),width,knit,Fabric,[&](int i,int,float a){
        const auto& p=torso[i];
        // Concentrate angular samples near the quarter zip.
        a+=.58f*std::cos(a);
        float x=std::cos(a),z=std::sin(a);
        const float fit=woman?.871f+.024f*glm::smoothstep(1.21f,1.36f,p.y)
                       +.072f*glm::smoothstep(1.51f,1.55f,p.y)
                       +.098f*(1.f-glm::smoothstep(1.035f,1.17f,p.y)):1.f;
        // Keep the back and abdomen on separate curves. Shape the chest
        // around the actual seam height so the zip runs over a smooth arc.
        const float dip=glm::smoothstep(1.23f,1.415f,p.y)*(1.f-glm::smoothstep(1.44f,1.53f,p.y));
        const float y=p.y-.028f*dip*z*z;
        const float chest=glm::smoothstep(1.23f,1.353f,y)*(1.f-glm::smoothstep(1.353f,1.49f,y));
        const float rise=chest*std::max(0.f,z)*(woman?.034f:.015f)*(1.f-.17f*std::cos(6*x));
        const float depth=woman?.935f+.065f*(1.f-glm::smoothstep(1.087f,1.16f,p.y)):1.f;
        const float fold=i==6?.0035f*std::cos(5*a):0.f;
        return V((p.rx*fit+fold)*x,y,p.z+(p.rz+fold)*z*depth+rise);
    });
    for(int i=0;i<int(std::size(torso));++i)for(int j=0;j<width;++j){
        auto& v=g.mesh.vertices[i*width+j];
        const float y=torso[i].y,x=std::abs(v.position.x);
        if(x>torso[i].rx*(woman?.587f:.695f))v.color=storm;
        if(i<=4)v.color=i==2 || i==3?graphite:seal;
        if(i==6)v.color*=.78f;
        if(i==15 || i==16 || i==25 || i==26)v.color=trim;
        else if(i>=17)v.color=i<=21?yoke:stretch;
        if(v.position.z>0 && x<.005f && y>=1.1f)v.color=seal;
    }
    // Closure and rubberised waist tab.
    const auto collar=glm::normalize(V(0,1,-.31f));
    g.box({0,1.565f,woman?.064f:.068f},{.014f,.035f,.008f},.003f,rim,Metal,
          glm::mat3(X,collar,glm::cross(X,collar)));
    g.box({0,1.066f,.115f},{.081f,.032f,.01f},.004f,storm,Matte);
    g.box({0,1.066f,.12f},{.035f,.009f,.002f},0,rim,Metal);
    g.joint=Head;
    CrewFace(g,woman,true,false);

    for(int i=0;i<2;++i){
        const float s=i?-1.f:1.f,arm=woman?.89f:1.f,leg=woman?.94f:1.f;
        const float shoulder=woman?.157f:.176f;
        const float elbow=woman?.209f:.222f;
        const float wrist=woman?.245f:.249f;
        // One uninterrupted sleeve covers both joints. Bend the elbows
        // slightly and let the hands rest just ahead of the thighs.
        const Ring sleeve[]={
            {.913f,wrist,.033f,.037f,.053f},{.917f,wrist,.034f,.038f,.052f},
            {.941f,wrist-.002f,.035f,.039f,.046f},{.945f,wrist-.002f,.035f,.039f,.045f},
            {.958f,wrist-.003f,.035f,.039f,.042f},{.962f,wrist-.003f,.034f,.038f,.04f},
            {.977f,wrist-.005f,.035f,.04f,.034f},{1.041f,elbow+.017f,.043f,.047f,.01f},
            {1.098f,elbow+.007f,.048f,.051f,-.01f},{1.139f,elbow+.002f,.045f,.048f,-.024f},
            {1.156f,elbow,.042f,.047f,-.032f},{1.17f,elbow,.042f,.048f,-.034f},
            {1.2f,elbow-.001f,.043f,.051f,-.027f},{1.266f,elbow-.009f,.052f,.063f,-.017f},
            {1.319f,elbow-.016f,.054f,.067f,-.015f},{1.355f,shoulder+.025f,.053f,.065f,-.018f},
            {1.36f,shoulder+.025f,.054f,.065f,-.018f},{1.38f,shoulder+.02f,.056f,.07f,-.018f},
            {1.385f,shoulder+.019f,.057f,.071f,-.018f},{1.427f,shoulder+.009f,.065f,.078f,-.019f},
            {1.454f,shoulder,.068f,.081f,-.019f},{1.483f,shoulder-.007f,.064f,.075f,-.018f},
            {1.507f,shoulder-.02f,.051f,.058f,-.016f},{1.524f,shoulder-.039f,.032f,.036f,-.015f},
            {1.532f,shoulder-.061f,.013f,.022f,-.013f}};
        auto first=g.mesh.vertices.size();
        g.joint=ArmX+2*i;
        g.loft(int(std::size(sleeve)),24,knit,Fabric,[&](int k,int,float a){
            const auto& r=sleeve[k];
            return V(s*r.x+arm*r.rx*std::cos(a),r.y,r.z+arm*r.rz*std::sin(a));
        });
        for(int k=0;k<int(std::size(sleeve));++k)for(int j=0;j<24;++j){
            auto& v=g.mesh.vertices[first+k*24+j];
            if(k<=11)v.joint=float(ForearmX+2*i);
            if(k<6)v.color=k==3 || k==4?trim:seal;
            else if(k==16 || k==17)v.color=i==0?trim:stretch;
            else if(k>=21)v.color=yoke;
            else if(k>=18)v.color=grey;
            else if(v.position.x*s<sleeve[k].x)v.color=stretch;
            else if(k<13)v.color=storm;
        }
        // Soft gloves. Rotate the palm so the separate fingers and bent
        // thumb read in silhouette, with the little finger nearest the hip.
        auto glove=[&](std::initializer_list<Ring> rings,V color){
            g.joint=ForearmX+2*i;
            g.loft(int(rings.size()),12,color,Fabric,[&](int k,int,float a){
                const auto& p=rings.begin()[k];
                const float x=s*p.x+p.rx*std::cos(a),z=p.z+p.rz*std::sin(a);
                return V(s*wrist+arm*(.924f*x-.383f*s*z),p.y,.075f+arm*(.383f*s*x+.924f*z));
            });
        };
        glove({{.804f,0,.013f,.028f,.019f},{.828f,.003f,.019f,.043f,.018f},
               {.851f,.005f,.022f,.046f,.014f},{.882f,.002f,.024f,.042f,.004f},
               {.904f,0,.023f,.032f,-.012f},{.922f,0,.023f,.028f,-.022f}},graphite);
        for(int finger=0;finger<4;++finger){
            constexpr float ends[]={.754f,.734f,.725f,.735f};
            const float z=-.015f+.021f*finger,t=ends[finger]+(woman?.007f:0.f);
            const float curl=.04f-.005f*finger;
            glove({{t,-curl,.004f,.005f,z*1.09f},{t+.006f,-curl+.003f,.008f,.008f,z*1.09f},
                   {t+.023f,-curl*.52f,.0085f,.009f,z*1.08f},{.792f,-.006f,.009f,.009f,z*1.04f},
                   {.811f,0,.01f,.01f,z},{.831f,.004f,.011f,.011f,z}},storm);
        }
        glove({{.802f,-.027f,.006f,.007f,.069f},{.816f,-.026f,.011f,.012f,.071f},
               {.839f,-.023f,.012f,.014f,.064f},{.859f,-.017f,.016f,.017f,.049f},
               {.882f,-.005f,.017f,.016f,.027f}},graphite);

        // Form the seat and trouser legs from one cut. The inside seam
        // opens at the saddle, then each leg describes half of the pelvis.
        // No spherical joint or extra cap is exposed at the hip or knee.
        constexpr Ring trouser[]={
            {.115f,.145f,.038f,.049f},{.17f,.144f,.04f,.049f},
            {.184f,.144f,.042f,.053f},{.196f,.144f,.041f,.05f},
            {.209f,.143f,.042f,.053f},{.257f,.139f,.046f,.056f,-.006f},
            {.331f,.13f,.056f,.069f,-.014f},{.379f,.124f,.059f,.071f,-.012f},
            {.426f,.119f,.056f,.064f,0},{.458f,.116f,.053f,.061f,.009f},
            {.489f,.113f,.053f,.061f,.016f},{.511f,.112f,.055f,.064f,.02f},
            {.532f,.111f,.056f,.062f,.02f},{.548f,.11f,.057f,.062f,.015f},
            {.566f,.109f,.06f,.067f,.013f},{.584f,.108f,.063f,.072f,.012f},
            {.644f,.104f,.071f,.084f,.01f},{.704f,.101f,.078f,.093f,.007f},
            {.765f,.097f,.084f,.1f,.002f},{.821f,.093f,.088f,.106f,-.005f},
            {.866f,.091f,.091f,.111f,-.012f},
            {.878f,0,.183f,.115f,-.014f},{.895f,0,.183f,.121f,-.016f},
            {.917f,0,.183f,.127f,-.016f},{.945f,0,.181f,.129f,-.013f},
            {.978f,0,.177f,.125f,-.006f},{1.017f,0,.169f,.116f,-.001f},
            {1.041f,0,.162f,.111f},{1.06f,0,.151f,.105f}};
        constexpr int saddle=20,n=32;
        auto pantPoint=[&](int row,int j){
            const Ring& r=trouser[row];
            const float a=pi*(2.f*j/n-1.f);
            const float spread=woman?1.f+.046f*glm::smoothstep(.52f,.867f,r.y)
                                      *(1.f-glm::smoothstep(.93f,1.045f,r.y)):1.f;
            if(row>saddle){
                // Open the two inner seams gradually into a single hip
                // ellipse. Both sides meet along the same front/back arc.
                const float join=glm::smoothstep(.866f,.94f,r.y);
                const float side=std::cos(.5f*a);
                const float x=(j==0 || j==n)?0.f:r.rx*spread*glm::mix(side*side,side,join);
                const float depth=std::sin(a*glm::mix(1.f,.5f,std::sqrt(join)));
                return V(s*x,r.y,r.z+s*r.rz*depth);
            }
            const float flex=glm::smoothstep(.19f,.49f,r.y)*(1.f-glm::smoothstep(.52f,.86f,r.y));
            const float fit=glm::mix(leg,1.f,glm::smoothstep(.49f,.82f,r.y));
            const float knee=flex*glm::smoothstep(.43f,.51f,r.y)*(1.f-glm::smoothstep(.51f,.57f,r.y));
            const float front=std::max(0.f,s*std::sin(a));
            return V(s*spread*(r.x+r.rx*fit*std::cos(a)),r.y,
                     r.z+r.rz*fit*s*std::sin(a)+.009f*flex*(1.f-s)+.008f*knee*front*front*front);
        };
        for(int k=0;k<int(std::size(trouser));++k){
            g.joint=(k<11?ShinX:k<=saddle?ThighX:Body)+(k<=saddle?2*i:0);
            for(int j=0;j<=n;++j){
                const auto p=pantPoint(k,j);
                V along=pantPoint(std::min(k+1,int(std::size(trouser))-1),j)-pantPoint(std::max(k-1,0),j);
                V across=pantPoint(k,j+1)-pantPoint(k,j-1);
                if(k==saddle && (j==0 || j==n))along=Y;
                if(k>saddle && (j==0 || j==n))across=s*(j==0?X:-X);
                const float outward=s*p.x/(trouser[k].x+trouser[k].rx);
                V color=stretch;
                if(k>=9 && k<=12 && p.z>.02f)color=storm;
                const V panel=k<9 || (k>=15 && k<=17)?knit:storm;
                color=glm::mix(color,panel,glm::smoothstep(.68f,.8f,outward));
                if(k>=15 && k<=saddle && j==n/2)color=trim;
                if(k==3 || k==13)color*=.65f;
                const unsigned d=g.vertex(p,glm::normalize(glm::cross(along,across)),color,Fabric);
                if(k && j)g.mesh.indices.insert(g.mesh.indices.end(),{d-n-2,d-1,d-n-1,d-n-1,d-1,d});
            }
        }

        // A gently splayed toe box with layers of rubber, contrasting
        // midsole, knitted vamp and three instep straps in the shoe surface.
        constexpr Ring shoe[]={
            {0,0,.054f,.137f,.055f},{.008f,0,.059f,.145f,.055f},
            {.019f,0,.059f,.145f,.055f},{.022f,0,.059f,.145f,.055f},
            {.031f,0,.058f,.144f,.055f},{.034f,0,.056f,.142f,.054f},
            {.05f,0,.055f,.139f,.053f},{.064f,0,.053f,.129f,.048f},
            {.072f,0,.052f,.111f,.037f},{.079f,0,.051f,.106f,.032f},
            {.086f,0,.05f,.093f,.024f},{.093f,0,.049f,.088f,.021f},
            {.101f,0,.048f,.077f,.012f},{.108f,0,.047f,.072f,.01f},
            {.12f,0,.046f,.062f},{.15f,0,.045f,.057f},
            {.154f,0,.045f,.057f},{.164f,0,.046f,.058f},{.167f,0,.043f,.054f}};
        g.joint=BootX+i;
        first=g.mesh.vertices.size();
        g.loft(int(std::size(shoe)),24,seal,Fabric,[&](int k,int,float a){
            const auto& r=shoe[k];
            const float z=leg*(r.z+r.rz*std::sin(a));
            const float x=leg*r.rx*std::cos(a)*(1.f+.26f*std::sin(a)*std::sin(a));
            return V(s*.145f+x+s*.138f*z,r.y,z-.138f*s*x);
        });
        for(int k=0;k<int(std::size(shoe));++k)for(int j=0;j<24;++j){
            auto& v=g.mesh.vertices[first+k*24+j];
            if(k<3)v.material=Matte;
            else if(k<=4)v.color=yoke;
            else if(k>=16)v.color=trim;
            else if(k>=7)v.color=knit;
            if(k>=8 && k<=13 && j>=4 && j<=8)v.color=(k&1)?grey:seal;
        }
    }
    // The bun is the last index range. All other cuts share the same
    // head and clothing without drawing the bun under the new strands.
    if(baseIndexCount)*baseIndexCount=int(g.mesh.indices.size());
    if(woman){
        g.joint=Head;
        const V hair(.107f,.04f,.019f);
        g.oval({0,1.772f,-.107f},{.055f,.053f,.048f},hair,24,14,Matte);
        g.oval({0,1.772f,-.105f},{.056f,.009f,.047f},hair*.53f,24,8,Matte);
    }
    return std::move(g.mesh);
}
