// The lining, binding and exposed skin share one closed cross-section.
// Only raised seams and straps need separate geometry. Both use the same
// pattern before FitBody applies the wearer's proportions.
struct FittedBodice {
    bool woman;
    int top;
    static constexpr int rows=37;

    float Hem(float x)const{
        const float centre=1.f-glm::smoothstep(0.f,.47f,std::abs(x));
        return top==Appearance::BikiniTop?1.268f+.008f*centre:1.242f+.009f*x*x;
    }
    float Neckline(float x,float z)const{
        const float side=std::abs(x);
        const float front=glm::smoothstep(-.07f,.49f,z);
        const float apex=1.f-glm::smoothstep(.49f,1.f,side);
        if(top==Appearance::Leotard){
            const float scoop=glm::smoothstep(0.f,.62f,side);
            return glm::mix(1.354f+.079f*scoop*apex,
                            1.422f+.071f*scoop*apex,front);
        }
        if(top==Appearance::BikiniTop){
            // Taper both front panels toward the strap tabs.
            const float tip=1.f-std::abs(side-.48f)/.54f;
            return glm::mix(1.306f+.01f*side,1.352f+.111f*tip,front);
        }
        const float curve=glm::smoothstep(0.f,.52f,side);
        return glm::mix(1.312f+.024f*side,1.371f+.079f*curve*apex,front);
    }
    V Surface(float x,float z,float y,float ease)const{
        struct Ring {float y,width,depth,centre;};
        static constexpr Ring section[]={
            {1.034f,.157f,.106f,0},{1.060f,.16f,.11f,0},
            {1.121f,.152f,.107f,.007f},{1.17f,.15f,.106f,.01f},
            {1.219f,.158f,.11f,.006f},{1.27f,.169f,.115f,-.001f},
            {1.312f,.18f,.122f,-.009f},{1.356f,.185f,.126f,-.013f},
            {1.402f,.187f,.123f,-.015f},{1.452f,.184f,.112f,-.015f},
            {1.485f,.182f,.101f,-.014f},{1.506f,.18f,.094f,-.014f},
            {1.531f,.132f,.085f,-.012f},{1.546f,.09f,.084f,-.01f}
        };
        int k=1;
        while(k+1<int(std::size(section)) && y>section[k].y)++k;
        const auto& lo=section[k-1];const auto& hi=section[k];
        const float t=(y-lo.y)/(hi.y-lo.y);
        const float fit=woman?.871f+.024f*glm::smoothstep(1.21f,1.36f,y)
            +.072f*glm::smoothstep(1.51f,1.55f,y)+.098f*(1.f-glm::smoothstep(1.035f,1.17f,y)):1.f;
        const float depth=woman?1.f-.065f*glm::smoothstep(1.087f,1.16f,y):1.f;
        const float front=std::max(0.f,z);
        const float chest=glm::smoothstep(1.23f,1.353f,y)*(1.f-glm::smoothstep(1.353f,1.49f,y));
        const float rise=chest*front*(woman?.034f:.015f)*(1.f-.17f*std::cos(6*x));
        V p((glm::mix(lo.width,hi.width,t)*fit+ease)*x,y,
            glm::mix(lo.centre,hi.centre,t)+(glm::mix(lo.depth,hi.depth,t)*depth+ease)*z+rise);
        const float side=std::abs(p.x);
        p.y-=.012f*glm::smoothstep(.113f,.18f,side)*glm::smoothstep(1.434f,1.515f,y);
        const float ridge=(y-1.520f-.13f*side)/.010f,hollow=(y-1.533f)/.013f;
        p.z+=front*(.0032f*std::exp(-ridge*ridge)*glm::smoothstep(.009f,.038f,side)
                    -.0039f*std::exp(-hollow*hollow-2100*side*side));
        return p;
    }

    V Point(int row,float x,float z)const{
        const float lo=Hem(x),hi=Neckline(x,z);
        const bool full=top==Appearance::Leotard;
        // Closely spaced rings turn the elastic back into the lining.
        // The leotard continues across the waist to the matching seat.
        float y,ease=0;
        if(row<=8)y=glm::mix(1.034f,lo-.008f,row/8.f);
        else if(row<=12){
            constexpr float edge[]={-.0015f,.0005f,.004f,.009f};
            y=lo+edge[row-9];
            if(!full && row>=10)ease=row==11?.005f:.003f;
        }else if(row<=22){
            y=glm::mix(lo+.012f,hi-.009f,(row-13)/9.f);
            ease=.003f;
        }else if(row<=27){
            constexpr float edge[]={-.006f,-.003f,-.0007f,.0008f,.006f};
            constexpr float roll[]={.0038f,.0051f,.0035f,.0004f,0};
            y=hi+edge[row-23];
            ease=roll[row-23];
        }else if(row<=34)y=glm::mix(hi+.006f,1.506f,(row-27)/7.f);
        else y=row==35?1.531f:1.546f;
        if(full && row<=12)ease=.003f*glm::smoothstep(1.034f,1.081f,y);
        return Surface(x,z,y,ease);
    }
    void Finish(Vertex& v,int row,V skin,UniformColors c)const{
        const bool full=top==Appearance::Leotard;
        if((!full && row<10) || row>=26){
            v.material=27.f;
            v.color=skin*(row==9 || row==26?.79f:row==8 || row==27?.95f:1.f);
            return;
        }
        const V piping=top==Appearance::BikiniTop?ivory:glm::mix(c.cloth,c.trim,.55f);
        const float inset=std::abs(v.position.x)-.12f+.023f*glm::smoothstep(1.21f,1.42f,v.position.y);
        const float side=glm::smoothstep(.0f,.044f,inset)*glm::smoothstep(1.065f,1.21f,v.position.y);
        v.color=glm::mix(c.cloth,c.shade,side*.65f);
        if(!full && row<=13)v.color=row==11?piping:glm::mix(c.shade,c.cloth,.27f);
        if(row>=23)v.color=row==24?piping:c.shade;
    }

    void Details(Suit& g,UniformColors c)const{
        g.joint=Body;
        const bool swim=top==Appearance::BikiniTop,full=top==Appearance::Leotard;
        for(float s:{-1.f,1.f}){
            // Carry one rounded tape from the front panel across the shoulder
            // to the back. Interpolate the angle around the shoulder cap,
            // keeping the width in metres as the body narrows at the neck.
            const auto strap=[&](float t,float a,float scale){
                const float u=s*std::cos(a)*scale;
                const float meridian=(full?.59f:swim?.48f:.54f)+u*(full?.109f:swim?.031f:.047f);
                const float along=std::abs(t);
                const float angle=-std::acos(meridian)*std::sin(.5f*pi*glm::clamp(t*2.f,-1.f,1.f));
                const float x=s*std::cos(angle),z=std::sin(angle);
                const float shoulder=1.535f-u*(full?.006f:swim?.0018f:.0027f);
                const float end=Neckline(x,z)-.009f;
                const float y=along<=.5f?glm::mix(shoulder,1.504f,4*along*along):
                                            glm::mix(1.504f,end,2*along-1.f);
                const float loft=.0036f+.0019f*scale*std::sin(a);
                const float slope=glm::smoothstep(1.498f,1.53f,y);
                return Surface(x,z,y,loft*(1-.49f*slope))+Y*(slope*loft);
            };
            const int steps=g.distantLOD?14:40,sides=g.distantLOD?4:10;
            const auto start=g.mesh.vertices.size();
            g.loft(steps+1,sides,c.cloth,Fabric,[&](int i,int,float a){
                return strap(2.f*i/steps-1.f,a,1.f);
            },false);
            for(int i=0;i<=steps;++i)for(int j:{0,sides/2})
                g.mesh.vertices[start+i*sides+j].color=swim?ivory:c.shade;
            if(g.distantLOD)continue;
            if(!full){
                // Metal strap adjusters, with a small gap between the rails.
                for(float t:{-.75f,-.706f})g.loft(2,10,c.trim,Metal,[&](int i,int,float a){
                    return strap(t+.022f*i,a,1.22f);
                });
            }
            // Cup seams and the long waist insets follow the same meridians
            // as the main cloth, so the body sliders affect both together.
            ClothPanel(g,2,20,swim?ivory:glm::mix(c.shade,c.cloth,.24f),Fabric,[&](float u,float t){
                const float x=s*(full?.71f-.126f*t:swim?.134f+.341f*t:.193f+.356f*t*t)
                    +(u-.5f)*(full?.037f:.021f);
                const float z=std::sqrt(1.f-x*x);
                const float y=glm::mix(full?1.061f:Hem(x)+.014f,Neckline(x,z)-.008f,t);
                return Surface(x,z,y,.004f+.001f*std::sin(pi*u));
            });
        }
        if(!full){
            const V bridge=Surface(0,1,swim?1.307f:1.32f,.004f);
            g.oval(bridge,{.009f,.008f,.004f},c.trim,8,5,Metal);
        }
    }
};
