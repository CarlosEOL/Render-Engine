#pragma once
#include "PickupGeometry.h"
#include "PistolWordmark.h"
#include <array>
#include <utility>

// Cosmetic prop variants only. These closed shells use the game's palm frame.
// All variants share one rest envelope, inventory icon and network ID per skin.
namespace PickupMesh::Wardrobe {
inline constexpr bool Supports(int model){
    return model>=first+int(Kind::Heritage) && model<=Id(Kind::Vector);
}
inline constexpr bool Long(Kind k){return k==Kind::Ridge || k==Kind::Vector;}
inline constexpr bool Modular(Kind k){return k==Kind::Vector || k==Kind::Night;}
struct Kit {
    int glass=0,utility=0;
    bool rail=false;
    int lit=0;
    constexpr bool Ready(Kind k) const {return Modular(k) || rail;}
};
inline constexpr Kit Default(Kind k){
    return k==Kind::Night?Kit{1,1}:k==Kind::Vector?Kit{3,3}:Kit{};
}

// Centre of the selected artwork, before the inventory rest rotation.
inline constexpr V ArtMark(Kind k,Kit kit){
    const float y=Long(k)?.168f:.137f;
    if(!kit.Ready(k))return {0,y,Long(k)?.008f:-.054f};
    if(kit.glass==2)return {0,y+.047f,.02f};
    if(kit.glass==3)return {0,y+.094f,.008f};
    return {0,y+(kit.glass?.041f:.016f),.008f};
}

// Both pistol silhouettes share a compact art-space correction. The
// palm stays at the origin and accessories follow the same transform.
inline constexpr V ArtScale(Kind kind){
    return Long(kind)?V(1):V(.51f,.60f,.68f);
}
inline constexpr V LightOrigin(Kind k,int index){
    const bool large=Long(k);
    return {(index?1.f:-1.f)*(large?.044f:.03f),large?.048f:.022f,(large?.442f:.205f)+.008f};
}
inline V ViewMark(Kind k,Kit kit){return ArtMark(k,kit)*ArtScale(k);}

// Loft rounded cross sections along the artwork. Wide planar faces carry
// the motifs while the rolled edges catch thin highlights in motion.
struct Contour {float along,halfWidth,low,high;};
inline void Shell(Fleet::Builder& b,const glm::mat3& frame,V origin,
                  std::initializer_list<Contour> profile,float radius,V color,int finish){
    const int segments=b.detail?5:2;
    const V axis=frame[2];
    auto point=[&](const Contour& p,int i){
        const int corner=i/(segments+1)%4,step=i%(segments+1);
        const float a=1.57079633f*float(step)/segments;
        const float u=std::cos(a),v=std::sin(a);
        const glm::vec2 turn=corner==0?glm::vec2(u,v):corner==1?glm::vec2(-v,u):
                             corner==2?glm::vec2(-u,-v):glm::vec2(v,-u);
        const float r=std::min({radius,p.halfWidth*.9f,(p.high-p.low)*.46f});
        const float x=(corner==0 || corner==3)?p.halfWidth-r:r-p.halfWidth;
        const float y=corner<2?p.high-r:p.low+r;
        return std::pair{origin+frame*V(x+r*turn.x,y+r*turn.y,p.along),frame*V(turn,0)};
    };
    for(auto row=profile.begin()+1;row!=profile.end();++row){
        const auto& a=row[-1];
        const auto& c=*row;
        auto edge=[&](int i){
            const auto [p,n]=point(a,i);
            const V q=point(c,i).first;
            const V normal=glm::normalize(n-axis*(glm::dot(n,q-p)/(c.along-a.along)));
            return std::array<V,3>{p,q,normal};
        };
        auto prev=edge(0);
        for(int j=1;j<=4*(segments+1);++j){
            const auto next=edge(j);
            b.vertex(prev[0],prev[2],color,finish); b.vertex(next[0],next[2],color,finish);
            b.vertex(next[1],next[2],color,finish); b.vertex(prev[0],prev[2],color,finish);
            b.vertex(next[1],next[2],color,finish); b.vertex(prev[1],prev[2],color,finish);
            if(row==profile.begin()+1)
                b.tri(origin+frame*V(0,.5f*(a.low+a.high),a.along),next[0],prev[0],color,finish);
            if(row==profile.end()-1)
                b.tri(origin+frame*V(0,.5f*(c.low+c.high),c.along),prev[1],next[1],color,finish);
            prev=next;
        }
    }
}

// A continuous arched border with a swept silhouette and a narrow enamel
// reveal. Each band has smooth normals around the loop and crisp bevels
// across it. The distant mesh keeps the opening and drops the trim.
inline void NightfallArch(Fleet::Builder& b,V center){
    using namespace Fleet;
    const V ink(.024f,.038f,.062f),blue(.068f,.105f,.145f),
            rim(.23f,.302f,.365f),turquoise(.024f,.45f,.49f);
    struct Band {float width,depth;V tint;};
    const Band profile[]={
        {-.0035f,-.84f,ink},{-.002f,-1.f,rim},{.002f,-1.f,blue},
        {.0035f,-.82f,ink},{.0035f,.49f,turquoise},{.0035f,.60f,ink},
        {.0035f,.82f,rim},{.002f,1.f,blue},{-.002f,1.f,ink},{-.0035f,.84f,ink}
    };
    const Band simple[]={{-.0035f,-1,blue},{.0035f,-1,ink},{.0035f,1,blue},{-.0035f,1,ink}};
    const auto bands=b.detail?profile:simple;
    const int count=b.detail?10:4,steps=b.detail?36:14;
    auto point=[&](V u,Band p){
        const float width=(.0255f+p.width)*(1-.12f*u.y);
        const float height=.022f+p.width;
        const float depth=.012f-.006f*u.y;
        const V pos(width*u.x,height*u.y,.009f*u.y+depth*p.depth);
        const V tangent(-width*u.y-(.0255f+p.width)*.12f*u.x*u.x,
                        height*u.x,(.009f-.006f*p.depth)*u.x);
        return std::pair{center+pos,tangent};
    };
    for(int j=0;j<count;++j){
        const Band a=bands[j],c=bands[(j+1)%count];
        auto edge=[&](int i){
            const auto u=Builder::circle(i,steps);
            const auto [p,t]=point(u,a);
            const auto [q,v]=point(u,c);
            return std::array<V,4>{p,q,glm::normalize(glm::cross(t,q-p)),glm::normalize(glm::cross(v,q-p))};
        };
        auto prev=edge(0);
        for(int i=1;i<=steps;++i){
            const auto next=edge(i);
            b.vertex(prev[0],prev[2],a.tint,Metal); b.vertex(next[0],next[2],a.tint,Metal);
            b.vertex(next[1],next[3],a.tint,Metal); b.vertex(prev[0],prev[2],a.tint,Metal);
            b.vertex(next[1],next[3],a.tint,Metal); b.vertex(prev[1],prev[3],a.tint,Metal);
            prev=next;
        }
    }
}

// The render cache groups these complete triangles once when it creates
// each LOD. The rest of the mesh always stays in the palm frame.
inline void AnimateShell(Fleet::Builder& b,size_t start){
    for(size_t i=start;i<b.vertices.size();++i)b.vertices[i].joint=1;
}

inline void Pistol(Fleet::Builder& b,bool modern){
    using namespace Fleet;
    const V x(1,0,0),z(0,0,1),black(.012f,.016f,.022f),steel(.38f,.42f,.45f),
        charcoal(.065f,.084f,.108f),satin(.246f,.281f,.32f),
        enamel=modern?V(.066f,.103f,.154f):V(.46f,.53f,.57f),
        inlay=modern?V(.043f,.58f,.62f):V(.863f,.497f,.176f),
        edge=modern?V(.186f,.238f,.30f):V(.645f,.7f,.73f),
        pad=modern?V(.046f,.062f,.079f):V(.32f,.084f,.024f),
        shadow=modern?black:V(.105f,.031f,.015f);
    const glm::mat3 hull(1);
    const int segments=b.detail?24:10;
    const auto pin=[&](V a,V axis,float radius,float depth,V color,int finish){
        b.tube(a,a+axis*depth,radius,color,finish,segments);
    };

    // Two contrasting silhouettes. Heritage has a rounded crown, Nightfall
    // has a clipped shoulder and a longer, stepped lower outline.
    const float nose=modern?.205f:.182f;
    Shell(b,hull,{},{{-.091f,.012f,.055f,.063f},{-.071f,.029f,.042f,.067f},
        {-.044f,.033f,.033f,.067f},{.041f,.033f,.03f,.067f},
        {.106f,.031f,.032f,.067f},{nose-.018f,.029f,.037f,.067f},
        {nose,.024f,.042f,.067f}},.007f,modern?charcoal:satin,Metal);
    const auto upper=b.vertices.size();
    Shell(b,hull,{},{{-.077f,.023f,.073f,.111f},{-.069f,.032f,.066f,.119f},
        {.15f,.032f,.066f,.119f},{.195f,.031f,.066f,.117f},
        {.206f,.029f,.068f,.113f},{.211f,.025f,.072f,.109f}},
        modern?.006f:.012f,enamel,Metal);
    pin({0,.091f,.207f},z,.019f,.006f,charcoal,Metal);
    pin({0,.091f,.213f},z,.013f,.001f,black,Matte);
    if(b.detail)b.ring({0,.091f,.213f},z,.016f,.0013f,edge,Polished);
    if(modern){
        Shell(b,hull,{},{{-.069f,.016f,.117f,.126f},{-.062f,.021f,.117f,.131f},
            {-.05f,.02f,.117f,.129f},{-.039f,.014f,.117f,.121f}},.004f,charcoal,Metal);
        Shell(b,hull,{},{{.173f,.004f,.116f,.119f},{.182f,.005f,.116f,.128f},
            {.191f,.004f,.116f,.128f},{.196f,.003f,.116f,.12f}},.002f,charcoal,Metal);
    }else{
        b.box({0,.123f,-.054f},{.023f,.008f,.014f},charcoal,Metal,.004f);
        b.box({0,.122f,.187f},{.005f,.007f,.008f},charcoal,Metal,.003f);
    }
    AnimateShell(b,upper);
    b.beam({0,.064f,-.061f},{0,.092f,-.087f},.011f,.011f,charcoal,Metal,.005f);
    pin({-.011f,.092f,-.087f},x,.009f,.022f,satin,Metal);
    const V bottom(0,.043f,.01f),down=glm::normalize(V(0,-1,-.326f));
    const glm::mat3 tilt(x,glm::cross(down,x),down);
    Shell(b,tilt,bottom,{{-.017f,.026f,-.045f,.043f},{.022f,.034f,-.043f,.036f},
        {.051f,.034f,-.039f,.032f},{.112f,.034f,-.041f,.037f},
        {.138f,.035f,-.045f,.04f}},.013f,modern?charcoal:satin,Metal);
    Shell(b,tilt,bottom,{{.135f,.035f,-.045f,.042f},{.14f,.038f,-.048f,.043f},
        {.15f,.038f,-.048f,.043f},{.153f,.032f,-.044f,.04f}},.008f,charcoal,Metal);
    // Curved open contour, with individual smooth cross sections at the corners.
    const V rim=modern?charcoal:satin;
    Shell(b,hull,{},{{.013f,.012f,-.014f,.001f},{.032f,.012f,-.014f,-.005f},
        {.074f,.012f,-.014f,-.005f},{.082f,.012f,-.012f,-.001f},
        {.088f,.012f,-.008f,.011f},{.094f,.013f,.006f,.032f},
        {.102f,.014f,.021f,.041f}},.0035f,rim,Metal);
    b.beam({0,.013f,.087f},{0,.042f,.092f},.012f,.006f,rim,Metal,.003f);
    b.beam({0,.038f,.049f},{0,.019f,.05f},.009f,.005f,modern?satin:inlay,Metal,.003f);
    b.beam({0,.022f,.05f},{0,.007f,.057f},.009f,.004f,modern?satin:inlay,Metal,.002f);
    for(float s:{-1.f,1.f}){
        const V out=x*s;
        const auto side=[&](float depth,float u,float v){return bottom+tilt*V(s*depth,u,v);};
        // Recessed panel with a dark piping reveal and a raised medallion.
        Shell(b,tilt,bottom+out*.031f,{{.014f,.002f,-.025f,.016f},
            {.023f,.008f,-.033f,.023f},{.116f,.008f,-.034f,.03f},
            {.13f,.004f,-.031f,.028f}},.0065f,shadow,Rubber);
        Shell(b,tilt,bottom+out*.036f,{{.018f,.0015f,-.022f,.012f},
            {.026f,.006f,-.03f,.02f},{.116f,.006f,-.031f,.027f},
            {.126f,.002f,-.028f,.026f}},.0055f,pad,modern?Leather:Wood);
        pin(side(.041f,-.003f,.07f),out,.014f,.003f,shadow,Matte);
        b.cone(side(.044f,-.003f,.07f),side(.05f,-.003f,.07f),.0135f,.0115f,inlay,Polished,segments);
        pin(side(.05f,-.003f,.07f),out,.009f,.003f,black,Paint);
        b.box({s*.032f,.054f,.006f},{.003f,.005f,.036f},charcoal,Metal,.002f);
        pin({s*.033f,.053f,-.026f},out,.0085f,.004f,satin,Metal);
        if(!b.detail)continue;
        for(float t:{.032f,.110f}){
            const float u=t<.05f?-.005f:0.f;
            pin(side(.0415f,u,t),out,.006f,.0015f,shadow,Rubber);
            pin(side(.043f,u,t),out,.0047f,.001f,edge,Metal);
            pin(side(.044f,u,t),out,.002f,.0005f,black,Matte);
        }
        for(int j=0;j<4;++j){
            const V a=side(.05325f,-.003f,.07f);
            // The emblem lives in the tangent plane of the panel.
            const auto flat=[&](V p){return p.y*tilt[1]+p.x*tilt[2];};
            b.tri(a,a+flat(Builder::circle(j,4))*.007f,a+flat(Builder::circle(j+1,4))*.0026f,inlay,Polished);
        }
        // Heritage has a quilted lattice, Nightfall has recessed herringbone.
        for(int i=0;i<12;++i){
            const float t=.041f+i*.0055f;
            for(float d:{-1.f,1.f}){
                const float u=-.003f+d*.017f;
                b.beam(side(.042f,u,t),side(.042f,-.003f+d*.011f,t+.004f),
                       .00048f,.00064f,shadow,Matte);
                if(!modern)b.beam(side(.042f,u,t+.004f),side(.042f,-.003f+d*.011f,t),
                       .00048f,.00053f,shadow,Matte);
            }
        }
        const auto trim=b.vertices.size();
        for(int i=0;i<(modern?12:8);++i){
            const float q=i<8?-.062f+.0058f*i:.124f+.0058f*(i-8);
            const V a(s*.0321f,.077f,q),c(s*.0321f,.108f,q+(modern?.017f:.009f));
            b.beam(a,c,.00065f,.00155f,charcoal,Metal);
            b.beam(a-z*.0015f,c-z*.0015f,.0007f,.00037f,edge,Polished);
        }
        b.beam({s*.031f,.068f,-.063f},{s*.031f,.068f,.148f},.00075f,.0011f,black,Matte);
        b.beam({s*.031f,.108f,-.003f},{s*.031f,.108f,.109f},.0013f,.00065f,inlay,Polished);
        AnimateShell(b,trim);
        pin({s*.034f,.052f,.034f},out,.0036f,.002f,edge,Polished);
        pin({s*.034f,.053f,-.026f},out,.004f,.0035f,charcoal,Metal);
        for(int j=0;j<3;++j)
            b.box({s*.031f,.052f,.112f+.009f*j},{.0009f,.003f,.0026f},j==0?inlay:charcoal,Metal,.0006f);
    }
}

inline void Append(Fleet::Builder& b,Kind k,Kit kit){
    const auto firstVertex=b.vertices.size();
    using namespace Fleet;
    const bool large=Long(k),modern=Modular(k);
    const V dark(.023f,.029f,.037f),graphite(.094f,.109f,.126f),steel(.42f,.465f,.485f),
        leather(.261f,.076f,.029f),satin(.21f,.237f,.26f),gold(.818f,.51f,.175f),
        accent=modern?V(.99f,.263f,.039f):gold, glow=modern?V(.085f,.94f,1.4f):V(1.2f,.68f,.17f);
    const V enamel=k==Kind::Heritage?steel:k==Kind::Night?graphite:k==Kind::Ridge?V(.49f,.356f,.188f):V(.092f,.158f,.148f);
    const V x(1,0,0),z(0,0,1);
    const int sides=b.detail?24:8;
    auto block=[&](V p,V half,V tint,int material=Metal,float bevel=.005f){
        b.box(p,half,tint,material,bevel);
    };
    auto span=[&](V a,V c,float w,float h,V tint,int mat=Metal){
        b.beam(a,c,w,h,tint,mat,.003f);
    };
    auto disk=[&](V p,V axis,float radius,float length,V color,int mat){
        b.tube(p,p+axis*length,radius,color,mat,sides);
    };
    if(!large)Pistol(b,modern);
    else{
        span({0,.055f,.008f},{0,-.083f,-.037f},.025f,.038f,dark,Rubber);
        span({0,-.085f,-.04f},{0,-.10f,-.045f},.03f,.043f,graphite);
        for(float s:{-1.f,1.f}){
            span({s*.026f,.035f,.006f},{s*.026f,-.08f,-.032f},.006f,.031f,
                 modern?graphite:leather,modern?Rubber:Wood);
            disk({s*.031f,-.022f,-.015f},s*x,.011f,.002f,accent,Metal);
            if(b.detail){
                for(int i=0;i<14;++i){
                    const float t=i*.007f;
                    span({s*.032f,.018f-t,-.024f-.32f*t},{s*.032f,.026f-t,.02f-.32f*t},
                         .0009f,.001f,modern?dark:V(.156f,.045f,.021f),Rubber);
                }
                for(float t:{0.f,1.f})disk({s*.032f,.019f-.084f*t,-.028f*t},s*x,.004f,.002f,satin,Metal);
            }
        }
        block({0,.054f,.056f},{.029f,.021f,.126f},modern?enamel:satin);
        span({0,-.009f,.006f},{0,-.009f,.082f},.014f,.005f,graphite);
        span({0,-.009f,.082f},{0,.042f,.102f},.014f,.005f,graphite);
        span({0,.044f,.047f},{0,.006f,.055f},.008f,.005f,satin);
        block({0,.102f,.035f},{.042f,.05f,.17f},enamel,Metal,.012f);
        block({0,.098f,.302f},{.039f,.045f,.13f},graphite,Metal,.014f);
        span({0,.104f,-.092f},{0,.079f,-.335f},.034f,.037f,graphite);
        span({0,.084f,-.33f},{0,-.06f,-.347f},.038f,.025f,dark,Rubber);
        span({0,-.046f,-.336f},{0,.059f,-.12f},.023f,.017f,enamel);
        block({0,.101f,-.228f},{.036f,.026f,.073f},enamel);
        span({0,.058f,.145f},{0,-.142f,.188f},.035f,.046f,dark,Matte);
        disk({0,.102f,.421f},z,.023f,.111f,dark,Metal);
        disk({0,.102f,.491f},z,.032f,.065f,graphite,Metal);
        disk({0,.102f,.556f},z,.018f,.001f,dark,Matte);
        for(float s:{-1.f,1.f}){
            block({s*.04f,.098f,.308f},{.005f,.029f,.106f},enamel);
            const auto inset=b.vertices.size();
            block({s*.043f,.108f,.042f},{.002f,.018f,.061f},dark,Matte);
            block({s*.045f,.108f,.058f},{.002f,.013f,.041f},satin);
            AnimateShell(b,inset);
            if(b.detail){
                for(int i=0;i<8;++i)block({s*.045f,.098f,.218f+i*.025f},{.002f,.011f,.008f},dark,Matte);
                for(int i=0;i<5;++i)block({s*.035f,-.043f,.123f+i*.02f},{.002f,.056f,.004f},graphite);
            }
        }
    }
    // Game-only silhouette swaps. No aiming or projectile behaviour.
    const float y=large?.168f:.137f;
    const auto top=b.vertices.size();
    const auto mark=ArtMark(k,kit);
    if(!kit.Ready(k) || !kit.glass){
        // A pair of illuminated enamel tabs above the plain shell.
        for(float s:{-1.f,1.f}){
            const auto tab=mark+x*(s*.014f);
            block(tab-V(0,.008f,0),{.005f,.011f,.006f},graphite,Metal,.002f);
            block(tab,{.003f,.002f,.007f},glow,Light,.001f);
        }
    }
    if(kit.Ready(k)){
        block({0,y-.008f,.046f},{.027f,.01f,large?.18f:.116f},dark);
        if(!modern)for(float s:{-1.f,1.f})block({s*(large?.043f:.034f),y-.032f,.021f},{.004f,.032f,.043f},satin);
        if(b.detail)for(int i=-4;i<6;++i)block({0,y+.002f,.04f+.02f*i},{.03f,.003f,.005f},satin);
        if(kit.glass){
            if(k==Kind::Night && kit.glass==1){
                Shell(b,glm::mat3(1),mark,{{-.037f,.016f,-.037f,-.029f},
                    {-.03f,.025f,-.038f,-.02f},{-.011f,.029f,-.038f,-.014f},
                    {.012f,.028f,-.038f,-.017f},{.034f,.022f,-.038f,-.023f},
                    {.047f,.014f,-.036f,-.031f}},.006f,graphite,Metal);
                if(b.detail)for(float side:{-1.f,1.f}){
                    const V p=mark+V(.028f*side,-.022f,-.005f);
                    disk(p,side*x,.006f,.002f,dark,Matte);
                    disk(p+side*x*.002f,side*x,.004f,.0008f,satin,Metal);
                    disk(p+side*x*.0028f,side*x,.002f,.0005f,V(.04f,.53f,.58f),Polished);
                }
            }else block({0,y+.012f,.02f},{.023f,.009f,.049f},graphite);
            if(kit.glass>=2){
                const V p(0,y+.047f,.02f);
                const float size=large?.154f:.103f;
                // Faceted open lattice with luminous bands around the ends.
                for(int j=0;j<8;++j){
                    const V rail=p+Fleet::Builder::circle(j,8)*.024f;
                    span(rail-z*(size-.032f),rail+z*(size-.032f),.003f,.006f,
                         j%2?graphite:enamel);
                }
                for(float s:{-1.f,1.f}){
                    b.ring(p+s*z*(size-.031f),z,.028f,.008f,dark,Metal);
                    b.ring(p+s*z*(size-.016f),z,.029f,.008f,accent,Metal);
                    b.ring(p+s*z*(size-.004f),z,.030f,.006f,graphite,Metal);
                    b.ring(p+s*z*size,z,.025f,.0018f,glow,Light);
                }
            }
            if(k==Kind::Night && kit.glass!=2)NightfallArch(b,mark);
            else if(kit.glass!=2){
                // Negative space forms the window. Only the corner tiles glow.
                for(float s:{-1.f,1.f}){
                    block(mark+V(.027f*s,0,0),{.004f,.023f,.019f},dark,Metal,.002f);
                    block(mark+V(0,.024f*s,0),{.031f,.004f,.019f},graphite,Metal,.002f);
                    for(float t:{-1.f,1.f}){
                        block(mark+V(.024f*s,.021f*t,0),{.004f,.004f,.020f},accent,Metal,.002f);
                        block(mark+V(.020f*s,.018f*t,0),{.003f,.002f,.021f},glow,Light,.001f);
                    }
                }
            }
        }
    }
    if(!large)AnimateShell(b,top);
    if(kit.Ready(k)){
        for(int i=0;i<2;++i)if(kit.utility&(1<<i)){
            const V p=LightOrigin(k,i)-z*.1f;
            const float r=i?.013f:.019f;
            disk(p,z,r,.097f,dark,Metal);
            disk(p+z*.089f,z,r+.003f,.009f,satin,Metal);
            const bool active=(kit.lit&(1<<i))!=0;
            const V tint=i?V(1.4f,.024f,.012f):V(.87f,1.f,1.13f);
            disk(p+z*.098f,z,r*.78f,.002f,active?tint:tint*.12f,active?Light:Metal);
        }
    }
    // The pistol medallion supplies contact in both LODs.
    if(large)for(float s:{-1.f,1.f})block({s*.056f,.052f,.137f},
        {.011f,.016f,.028f},satin,Metal,.006f);
    if(!large){
        const auto lettering=b.vertices.size();
        Wordmark::Append(b,modern);
        AnimateShell(b,lettering);
        const auto scale=ArtScale(k);
        for(auto i=firstVertex;i<b.vertices.size();++i){
            auto& vertex=b.vertices[i];
            vertex.position*=scale;
            vertex.normal=glm::normalize(vertex.normal/scale);
        }
    }
}
}
