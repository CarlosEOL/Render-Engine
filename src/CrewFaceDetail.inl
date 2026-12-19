// All coordinates are in the fitted face's bind frame. The skin is sampled
// before adding details so changes to the cheek, nose and jaw carry through.
struct FaceDetail {
    const Appearance::Look& look;
    V skin,hair;
    float eyeY,pupilX,browLift,noseLift,mouthY,mouthWidth;
    bool woman;

    void Tone(Vertex& v)const{
        const float injury=.01f*look[Appearance::Bruises];
        const bool pigment=look[Appearance::Blemishes]==4;
        if(!pigment && injury<=0)return;
        const auto& p=v.position;
        if(p.y>1.799f || p.y<1.644f)return;
        const float x=p.x,y=p.y-1.7f;
        const float ripple=.09f*std::sin(348*x+179*y)+.073f*std::sin(517*y-254*x)+
                           .045f*std::cos(669*x+421*y);
        auto spot=[&](float cx,float cy,float width,float height,float slope){
            const float u=(x-cx)/width,t=(y-cy-slope*(x-cx))/height;
            return u*u+t*t+ripple;
        };
        if(pigment){
            float d=std::min({spot(-.038f,.023f,.021f,.012f,-.45f),
                              spot(-.023f,.012f,.012f,.009f,.18f),
                              spot(.035f,-.017f,.011f,.021f,.45f),
                              spot(.018f,.073f,.015f,.011f,-.22f),
                              spot(.002f,.013f,.007f,.008f,.18f)});
            const float patch=1.f-glm::smoothstep(.72f,1.13f,d);
            const V pale=glm::mix(skin,V(.936f,.709f,.611f),.82f);
            const V shade=v.color/glm::max(skin,V(.04f));
            v.color=glm::mix(v.color,pale*shade,patch);
        }
        if(injury<=0)return;
        // Bruising begins under one eye. More severe hits spread across the
        // orbit, opposite cheek and lower jaw with a warmer diffuse margin.
        const float eye=eyeY-1.7f;
        const float orbit=spot(pupilX,eye-.009f,.024f,.013f,.19f);
        const float cheek=spot(-.04f,eye-.026f,.021f,.012f,-.31f);
        const float jaw=spot(.034f,-.032f,.018f,.013f,.36f);
        const float d=std::min({orbit,cheek+1.4f*(1.f-injury),jaw+2.8f*(1.f-injury)});
        const float stain=injury*(1.f-glm::smoothstep(.08f,.78f+1.12f*injury,d));
        const V edge=v.color*V(.89f,.43f,.36f);
        const V deep=v.color*V(.26f,.17f,.40f)+V(.013f,.004f,.015f);
        v.color=glm::mix(v.color,glm::mix(edge,deep,glm::smoothstep(.08f,.81f,stain)),stain);
    }

    struct Scar {
        glm::vec2 from,to;
        float width;
        glm::vec2 Point(float t)const{
            auto p=glm::mix(from,to,t);
            p.x+=.00061f*std::sin(8*t)+.00028f*std::sin(19*t);
            return p;
        }
    };
    Scar BrowScar()const{
        const float x=pupilX+.009f,y=1.762f+browLift+(woman?.003f:0.f);
        return {{x-.007f,std::max(eyeY+.008f,y-.012f)},{x+.006f,y+.014f},.0022f};
    }
    float BrowDensity(float x,float y)const{
        const int choice=look[Appearance::Scars];
        if(x<0 || (choice!=1 && choice!=4))return 1;
        const auto scar=BrowScar();
        const float t=(y-scar.from.y)/(scar.to.y-scar.from.y);
        if(t<=0 || t>=1)return 1;
        return glm::smoothstep(.0014f,.0038f,std::abs(x-scar.Point(t).x));
    }
    void Marks(Suit& g,const auto& surface,const auto& patch)const{
        const int scars=look[Appearance::Scars];
        const bool close=!g.distantLOD;
        auto line=[&](Scar scar){
            const auto delta=scar.to-scar.from;
            const auto across=glm::normalize(glm::vec2(delta.y,-delta.x));
            patch(close?7:3,close?23:6,[&](float u,float t){
                const float taper=std::sin(pi*t);
                const auto q=scar.Point(t)+u*scar.width*(.12f+.88f*taper)*across;
                const auto p=surface(q.x,q.y);
                const float ridge=std::exp(-16.f*(std::abs(u)-.38f)*(std::abs(u)-.38f));
                const float seam=1.f-glm::smoothstep(.0f,.34f,std::abs(u));
                const float fade=taper*(1.f-std::abs(u));
                const V tint=glm::mix(p.tint,V(.71f,.397f,.282f),.57f)*(.84f+.73f*ridge-.32f*seam);
                const V normal=glm::normalize(p.normal+V(across,0)*(.45f*u*ridge*taper));
                return g.vertex({q,p.z+.00021f+.00052f*taper*ridge},normal,
                                glm::mix(p.tint,tint,fade),skinFinish);
            });
        };
        if(scars==1 || scars==4)line(BrowScar());
        if(scars==2 || scars==4)line({{-.022f,1.698f},{-.052f,eyeY-.012f},.0026f});
        if(scars==3 || scars==4)line({{.009f,1.649f},{.027f,mouthY-.009f},.0023f});
        if(!close)return;
        const int option=look[Appearance::Blemishes];
        if(option!=2 && option!=3)return;
        const bool mole=option==2;
        auto mark=[&](float x,float y,float radius){
            const auto p=surface(x,y);
            const V centre(x,y,p.z+.00019f);
            const auto tangent=glm::normalize(glm::cross(Y,p.normal));
            const auto up=glm::cross(p.normal,tangent);
            const V tint=mole?p.tint*V(.153f,.079f,.061f):p.tint*V(1.104f,.426f,.385f);
            const float relief=radius*(mole?.19f:.24f);
            const auto start=g.vertex(centre+relief*p.normal,p.normal,tint,skinFinish);
            constexpr int sides=10;
            for(int ring=0;ring<2;++ring)for(int i=0;i<sides;++i){
                const float angle=2*pi*i/sides;
                const V dir=std::cos(angle)*tangent+std::sin(angle)*up;
                const V pos=centre+dir*radius*(ring?1.f:.62f)+p.normal*(ring?0.f:relief*.6f);
                const auto k=g.vertex(pos,glm::normalize(p.normal+dir*(ring?0.f:.23f)),ring?p.tint:tint,skinFinish);
                const auto next=i+1==sides?k+1-sides:k+1;
                if(!ring)g.mesh.indices.insert(g.mesh.indices.end(),{start,k,next});
                else g.mesh.indices.insert(g.mesh.indices.end(),{k-sides,k,next,k-sides,next,next-sides});
            }
        };
        if(mole){
            mark(-.042f,eyeY-.017f,.00183f);
            mark(mouthWidth+.005f,mouthY+.006f,.00138f);
            mark(.012f,1.661f,.00089f);
        }else for(V p:{V(-.036f,1.711f,.0026f),V(-.044f,1.703f,.0018f),V(-.041f,1.710f,.0014f),
                       V(.038f,1.719f,.0023f),V(.043f,1.716f,.0017f),V(.042f,1.707f,.0029f),
                       V(.018f,1.661f,.0024f),V(.012f,1.659f,.0013f),V(-.014f,1.666f,.0019f),
                       V(-.009f,1.777f,.0026f),V(-.015f,1.773f,.0014f),V(.016f,1.781f,.0021f)})
            mark(p.x,p.y,p.z);
    }

    // 8.25 gives the fitted scalp's fibre shading and rigid head attachment.
    // A loose lock below the ear would bend towards the shoulders.
    static unsigned Fibre(Suit& g,V p,V normal,V color){
        const auto k=g.vertex(p,normal,color,8);
        g.mesh.vertices[k].material=8.25f;
        return k;
    }
    void Moustache(Suit& g,const auto& surface,const auto& patch,const auto& lipLine)const{
        const int style=look[Appearance::FacialHair];
        if(style<2)return;
        const bool close=!g.distantLOD;
        patch(close?79:13,close?11:4,[&](float u,float t){
            const float x=(mouthWidth+.005f)*u,w=std::abs(u);
            const float lip=lipLine(glm::clamp(x/mouthWidth,-1.f,1.f));
            const float edge=lip+.006f-.011f*glm::smoothstep(.48f,1.f,w);
            const float height=(.0106f-.008f*w*w)*(.69f+.31f*glm::smoothstep(0.f,.2f,w));
            const float y=glm::mix(edge,std::max(edge+.001f,std::min(edge+height,1.705f+noseLift)),t);
            const auto p=surface(x,y);
            const float taper=glm::smoothstep(0.f,.10f,w)*(1.f-glm::smoothstep(.81f,1.f,w));
            const float sweep=std::sin(219.f*w+18.f*t+2.f*std::sin(38.f*w-4.f*t));
            const float depth=.00026f+taper*(.0019f+.0033f*std::sin(pi*t)+.00036f*sweep);
            const auto tint=hair*(.91f+.21f*sweep+.14f*std::cos(73*u+4*t));
            return Fibre(g,{x,y,p.z+depth},glm::normalize(p.normal+Y*(t-.5f)+.11f*sweep*X),
                         glm::mix(p.tint,tint,(.22f+.78f*taper)*(1.f-.34f*t*t)));
        });
    }
    void Beard(Suit& g,unsigned first,int rows,int columns)const{
        const int style=look[Appearance::FacialHair];
        if(!style || style==2)return;
        const bool stubble=style==1,goatee=style==3,full=style==5;
        std::array<unsigned,faceSegments> previous{},current{};
        for(int row=0;row<rows;++row){
            current.fill(0);
            for(int j=0;j<columns;++j){
                auto& v=g.mesh.vertices[first+row*columns+j];
                const V p=v.position;
                if(p.y<1.625f || p.y>1.74f || p.z<.009f)continue;
                const float x=std::abs(p.x),dy=p.y-mouthY,u=x/mouthWidth;
                const float chin=1.f-glm::smoothstep(.021f,.058f,x);
                const float outline=goatee?.006f:full?-.013f+.80f*x:-.017f+.69f*x;
                const float width=goatee?1.f-glm::smoothstep(.98f,1.28f,u):1.f;
                const float opening=glm::smoothstep(.92f,1.42f,u*u+dy*dy/.000184f);
                const float jaw=width*opening*(1.f-glm::smoothstep(outline-.005f,outline+.004f,dy));
                const float lip=stubble?(1.f-glm::smoothstep(.003f,.007f,std::abs(dy-.011f+.14f*x)))*
                    (1.f-glm::smoothstep(.017f,.031f,x)):0.f;
                const float weight=std::max(jaw,lip)*glm::smoothstep(.009f,.041f,p.z)*
                    glm::smoothstep(1.625f,1.642f,p.y);
                if(weight<=0)continue;
                const float wave=std::sin(2847*p.x+513*p.y+2.f*std::sin(416*p.x-219*p.y));
                const float grain=std::sin(1957*p.y-731*p.x);
                const V color=hair*(.80f+.22f*wave+.18f*grain);
                v.color=glm::mix(v.color,color,weight*(stubble?.42f+.18f*grain:.87f));
                if(stubble || g.distantLOD || weight<.045f)continue;
                const float fringe=glm::smoothstep(.014f,.039f,-dy)*chin;
                const float loft=weight*(full?.0064f:goatee?.0046f:.0027f)*(1+.09f*wave+.11f*grain);
                const V tip=p+loft*v.normal-Y*fringe*weight*(full?.011f:goatee?.004f:.001f);
                const V normal=glm::normalize(v.normal+.16f*wave*X+.09f*grain*Y);
                current[j]=Fibre(g,tip,normal,glm::mix(v.color,color,weight));
            }
            if(stubble || g.distantLOD)continue;
            for(int j=0;j<columns;++j){
                const int k=(j+1)%columns;
                const unsigned a=previous[j],b=current[j],c=previous[k],d=current[k];
                if(a && b && c)g.mesh.indices.insert(g.mesh.indices.end(),{a,b,c});
                if(c && b && d)g.mesh.indices.insert(g.mesh.indices.end(),{c,b,d});
            }
            previous=current;
        }
    }
};
