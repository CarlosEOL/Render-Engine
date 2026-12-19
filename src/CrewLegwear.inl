// Inside CrewWardrobe.inl. Keep the original, connected knee and hip
// surface. Cut the colour boundaries before applying the body sliders.
struct CivilianLegwear {
    Suit& g;
    const Appearance::Look& look;
    struct Leg {size_t first,count,index,indices;};
    Leg legs[2]{};

    CivilianLegwear(Suit& model,const Appearance::Look& appearance):g(model),look(appearance){}
    bool Active()const{
        return (g.style==Style::Woman || g.style==Style::Man) && look[Appearance::Mode] && look.Valid();
    }
    bool CustomFeet()const{
        if(!Active())return false;
        if(look[Appearance::Footwear])return true;
        const auto bottom=look[Appearance::Bottom];
        return !look[Appearance::Hosiery] && ((!bottom && look[Appearance::Top]==Appearance::Leotard) ||
               bottom==Appearance::BikiniBottom || bottom==Appearance::GString);
    }
    void Record(int side,int rows,int columns){
        const auto count=size_t(rows)*(columns+1),indices=size_t(rows-1)*columns*6;
        legs[side]={g.mesh.vertices.size()-count,count,g.mesh.indices.size()-indices,indices};
    }

    void BareFoot(int i,V skin){
        // Transverse sections from the back of the heel to the ball.
        // Keep the heel pad and forefoot planted under the same ankle pivot
        // used by the walking, seated and rest poses.
        struct Section {float z,width,sole,top;};
        static constexpr Section profile[]={
            {-.071f,.008f,.024f,.060f},{-.065f,.022f,.007f,.093f},
            {-.052f,.032f,0,.138f},{-.032f,.038f,0,.160f},
            {-.012f,.041f,.003f,.168f},{.008f,.042f,.006f,.167f},
            {.028f,.041f,.008f,.156f},{.048f,.039f,.006f,.136f},
            {.068f,.039f,.003f,.101f},{.088f,.044f,.001f,.073f},
            {.108f,.050f,0,.051f},{.123f,.051f,0,.038f},
            {.134f,.046f,.004f,.028f},{.139f,.037f,.009f,.021f}
        };
        const float side=i?-1.f:1.f,scale=g.style==Style::Woman?.94f:1.f;
        const auto foot=[&](float x,float y,float z){
            return V(side*.145f+scale*(x+side*.138f*z),y,scale*(z-side*.138f*x));
        };
        g.joint=BootX+i;
        // Clockwise around +Z gives outward normals under loft's cross
        // product. Mirror the anatomical offsets only, keeping that winding.
        g.loft(int(std::size(profile)),g.distantLOD?10:20,skin,27,[&](int k,int,float a){
            const auto& r=profile[k];
            const float u=std::cos(a),h=std::max(0.f,(.71f-std::sin(a))/1.71f);
            const float inner=glm::smoothstep(-.72f,.82f,-side*u);
            const float arch=glm::smoothstep(-.022f,.034f,r.z)*(1.f-glm::smoothstep(.034f,.10f,r.z));
            const float y=glm::mix(r.sole+.021f*inner*arch,r.top,h);
            const float ankle=1.f-glm::smoothstep(.006f,.045f,std::abs(r.z+.005f));
            const float bone=1.f-glm::smoothstep(0.f,.032f,std::abs(y-.076f-.015f*inner));
            const float width=r.width+.005f*ankle*bone-.005f*inner*arch;
            return foot(u*width,y,r.z);
        });
        // Five individually rounded toes. The broad medial toe points
        // forward, the smaller outer toes follow the taper of the ball.
        struct Toe {float center,radius,tip;};
        static constexpr Toe toes[]={
            {-.035f,.014f,.192f},{-.010f,.0107f,.187f},{.010f,.0096f,.178f},
            {.027f,.0083f,.166f},{.042f,.0074f,.153f}
        };
        struct Pad {float t,width,sole,top;};
        static constexpr Pad pads[]={
            {0,.84f,.32f,2.23f},{.24f,1.f,.09f,2.35f},{.44f,.98f,.14f,2.14f},
            {.57f,.89f,.12f,1.94f},{.71f,.94f,0,1.94f},{.84f,.90f,0,1.84f},
            {.95f,.66f,.20f,1.62f},{1,.19f,.61f,1.15f}
        };
        static constexpr int farRows[]={0,2,4,6,7};
        for(const auto& toe:toes){
            g.loft(g.distantLOD?int(std::size(farRows)):int(std::size(pads)),g.distantLOD?6:12,skin,27,
                   [&](int k,int,float a){
                const auto& p=pads[g.distantLOD?farRows[k]:k];
                const float x=side*toe.center*(.86f+.14f*p.t)+toe.radius*p.width*std::cos(a);
                const float h=std::max(0.f,(.79f-std::sin(a))/1.79f);
                return foot(x,toe.radius*glm::mix(p.sole,p.top,h),glm::mix(.112f,toe.tip,p.t));
            });
        }
    }

    // A fitted pump built from transverse sections. The sole rises clear
    // of the deck between the forefoot and the separate tapered heel.
    void Pump(int i,V leather,V lining,V trim){
        struct Section {float z,width,sole,top;};
        static constexpr Section profile[]={
            {-.073f,.011f,.087f,.127f},{-.067f,.027f,.079f,.141f},
            {-.052f,.040f,.078f,.149f},{-.030f,.046f,.078f,.164f},
            {-.004f,.046f,.075f,.175f},{.022f,.044f,.060f,.167f},
            {.047f,.039f,.036f,.134f},{.071f,.042f,.013f,.093f},
            {.093f,.048f,0,.063f},{.111f,.052f,0,.056f},
            {.137f,.050f,0,.049f},{.155f,.040f,.002f,.042f},
            {.177f,.022f,.006f,.033f},{.192f,.005f,.011f,.022f}
        };
        const float side=i?-1.f:1.f,scale=g.style==Style::Woman?.94f:1.f;
        const auto foot=[&](float x,float y,float z){
            return V(side*.145f+scale*(x+side*.138f*z),y,scale*(z-side*.138f*x));
        };
        g.joint=BootX+i;
        const int sides=g.distantLOD?10:20;
        const auto first=g.mesh.vertices.size();
        g.loft(int(std::size(profile)),sides,leather,Matte,[&](int k,int,float a){
            const auto& r=profile[k];
            const float h=std::max(0.f,(.42f-std::sin(a))/1.42f);
            const float taper=glm::smoothstep(.102f,.192f,r.z);
            return foot(r.width*std::cos(a)-side*.012f*taper,glm::mix(r.sole,r.top,h),r.z);
        });
        // The foot and the vamp share a surface through the opening.
        // A narrow contrasting welt traces the sole around the toe.
        for(size_t k=0;k<std::size(profile);++k)for(int j=0;j<sides;++j){
            auto& v=g.mesh.vertices[first+k*sides+j];
            const float arc=-std::sin(2*pi*j/sides);
            if(arc<-.42f)v.color=seal;
            else if(arc<-.28f)v.color=glm::mix(leather,trim,.43f);
            else if(k>=3 && k<=8 && arc>(k==3 || k==8?.8f:.30f)){
                v.color=lining;
                v.material=look[Appearance::Hosiery]?float(Fabric):27.f;
            }
        }
        // Make both the tip and the sole land at y=0 in the boot frame.
        struct HeelRing {float z,radius,y;};
        static constexpr HeelRing heel[]={
            {-.039f,.009f,0},{-.039f,.009f,.006f},{-.039f,.006f,.009f},
            {-.041f,.008f,.048f},{-.044f,.014f,.068f},{-.045f,.024f,.081f}
        };
        const int facets=g.distantLOD?6:10;
        const auto start=g.mesh.vertices.size();
        g.loft(int(std::size(heel)),facets,leather,Matte,[&](int k,int,float a){
            const auto& r=heel[k];
            return foot(r.radius*std::cos(a),r.y,r.z+r.radius*std::sin(a));
        });
        for(int j=0;j<facets;++j){
            g.mesh.vertices[start+j].color=seal;
            g.mesh.vertices[start+facets+j].color=trim;
        }
    }

    void Finish(){
        if(!Active())return;
        const int bottom=look[Appearance::Bottom],top=look[Appearance::Top];
        const bool hosiery=look[Appearance::Hosiery]!=0;
        const bool onePiece=top==Appearance::Leotard && (!bottom || bottom>=Appearance::Briefs);
        const bool bareLeg=onePiece || bottom>=Appearance::Briefs || (hosiery && (!bottom || bottom>=4));
        if(!bareLeg && !CustomFeet())return;
        const auto palette=Uniform(look,false);
        const V skin=CrewSkin(g.style==Style::Woman,look);
        const bool dyed=look[Appearance::FabricColor]!=0;
        const V cloth=dyed || top>=Appearance::Brassiere?palette.cloth:
            bottom==Appearance::BikiniBottom?V(.025f,.314f,.371f):
            bottom==Appearance::GString?V(.227f,.039f,.099f):V(.045f,.072f,.141f);
        const V welt=glm::mix(cloth,palette.trim,.48f);
        const V stocking=glm::mix(V(.018f,.014f,.026f),cloth,.063f);
        const V leather=glm::mix(seal,cloth,dyed?.58f:.20f);
        if(CustomFeet())for(int i=0;i<2;++i){
            if(look[Appearance::Footwear])Pump(i,leather,hosiery?stocking:skin,palette.trim);
            else BareFoot(i,skin);
        }
        if(!bareLeg)return;

        const bool bikini=!onePiece && bottom==Appearance::BikiniBottom;
        const bool stringCut=!onePiece && bottom==Appearance::GString;
        // The lining covers the saddle on every cut. Rise and leg opening
        // follow the two halves of the pelvis all the way to the side seam.
        const auto edge=[&](V p){
            const float side=glm::smoothstep(.036f,.183f,std::abs(p.x));
            const float rise=onePiece?.834f+.093f*side:bikini?.828f+.091f*side:
                             stringCut?.837f+.099f*side:.810f+.063f*side;
            const float waist=onePiece?1.25f:stringCut?.955f+.006f*side:
                              bikini?.967f+.009f*side:1.004f;
            const float panel=std::min(p.y-rise,waist-p.y);
            return hosiery?std::max(.759f-p.y,panel):panel;
        };
        const auto tint=[&](Vertex& v,bool fabric,bool piping){
            const V p=v.position;
            // Fractional material codes carry the knee and hip blends.
            if(v.material==float(Fabric) || v.material==27.f)v.material=fabric?float(Fabric):27.f;
            if(!fabric){v.color=skin;return;}
            if(p.y<.79f){
                const float rib=.5f+.5f*std::cos(378.f*p.x+141.f*p.z);
                const float seam=glm::smoothstep(.040f,.077f,-p.z);
                v.color=stocking*(1.f+.085f*rib-.25f*seam);
                if(p.y>.703f)v.color*=1.7f+.45f*std::cos(335.f*p.y);
                if(piping)v.color=glm::mix(stocking,welt,.38f);
                return;
            }
            const float x=std::abs(p.x);
            const bool band=!onePiece && p.y>(stringCut?.939f:bikini?.953f:.973f);
            const float diagonal=.036f+std::max(0.f,p.y-.855f)*(p.z>0?1.08f:.43f);
            const bool inset=stringCut && !band && x>diagonal;
            v.color=band || inset?glm::mix(cloth,seal,.44f):cloth;
            if(piping)v.color=welt;
        };

        for(const auto& leg:legs){
            auto& mesh=g.mesh;
            for(size_t i=leg.first;i<leg.first+leg.count;++i){
                auto& v=mesh.vertices[i];
                tint(v,edge(v.position)>=0,false);
            }
            // Split only triangles crossing a cut. Duplicate the boundary
            // colours, preserving identical positions and motion on both
            // sides so a moving hip cannot pull the fabric off the body.
            for(size_t k=leg.index;k<leg.index+leg.indices;k+=3){
                const unsigned id[]={mesh.indices[k],mesh.indices[k+1],mesh.indices[k+2]};
                const float d[]={edge(mesh.vertices[id[0]].position),edge(mesh.vertices[id[1]].position),
                                 edge(mesh.vertices[id[2]].position)};
                const bool in[]={d[0]>=0,d[1]>=0,d[2]>=0};
                if(in[0]==in[1] && in[1]==in[2])continue;
                const int a=in[0]==in[1]?2:in[1]==in[2]?0:1,b=(a+1)%3,c=(a+2)%3;
                const auto cut=[&](int j){
                    // Adjacent triangles must choose the same joint at an
                    // exact midpoint even when winding reverses this edge.
                    const int lo=id[a]<id[j]?a:j,hi=lo==a?j:a;
                    const auto u=mesh.vertices[id[lo]],v=mesh.vertices[id[hi]];
                    const float t=d[lo]/(d[lo]-d[hi]);
                    auto seam=t<.5f?u:v;
                    seam.position=glm::mix(u.position,v.position,t);
                    seam.normal=glm::normalize(glm::mix(u.normal,v.normal,t));
                    const auto index=unsigned(mesh.vertices.size());
                    tint(seam,in[a],true);
                    mesh.vertices.push_back(seam);
                    tint(seam,!in[a],true);
                    mesh.vertices.push_back(seam);
                    return index;
                };
                const auto x=cut(b),y=cut(c);
                mesh.indices[k]=id[a];mesh.indices[k+1]=x;mesh.indices[k+2]=y;
                mesh.indices.insert(mesh.indices.end(),{id[b],id[c],y+1,id[b],y+1,x+1});
            }
        }
    }
};
