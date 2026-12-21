// Included inside StationMesh. The two cars share the same radial datum
// with the landing rings, retractable guards and walkable openings.
namespace Atrium {
using StationInterior::Label;
using StationInterior::mint;
using StationInterior::brass;
using ExplorerMesh::Cabin;
inline constexpr int sides=72;
inline constexpr float radius=float(HubLift::roomRadius);
inline constexpr V moss(.015f,.177f,.115f),leaf(.087f,.48f,.209f),jade(.037f,.216f,.223f);
inline constexpr V rose(.94f,.053f,.176f),apricot(1.f,.37f,.092f),lilac(.68f,.35f,.94f);

inline V Centre(int car,float y){
    const auto p=HubLift::centres[car];
    return {float(p.x),y,float(p.y)};
}
inline V Radial(float angle){return {std::sin(angle),0,std::cos(angle)};}

// A real annulus on each level. The command deck has two openings.
// Split it along a chord between the shafts and join each half to its
// own concentric lip. Both halves share the exact same chord vertices.
inline void Plate(Builder& b,float height,bool central,bool express,V colour,bool top=true){
    const V origin=up*height;
    auto rim=[&](int i){
        auto q=Builder::circle(i,sides);
        return origin+radius*V(q.x,0,i==sides/2?0.f:q.y);
    };
    constexpr int split=14;
    constexpr int chordSteps=12;
    const V corner=rim(split);
    auto chord=[&](int i){return V(corner.x,height,corner.z*(float(i)/chordSteps));};
    for(int car:{HubLift::central,HubLift::express}){
        if(!(car==HubLift::central?central:express))continue;
        const V centre=Centre(car,height);
        for(float sign:{-1.f,1.f}){
            auto inner=[&](int i){
                const auto q=Builder::circle(i,sides);
                return centre+float(HubLift::radii[car])*V(q.x,0,i==sides/2?0.f:q.y);
            };
            auto triangle=[&](V a,V c,V d){
                a.z*=sign;c.z*=sign;d.z*=sign;
                if((sign>0)==top)b.tri(a,c,d,colour,Cabin);
                else b.tri(a,d,c,colour,Cabin);
            };
            const bool left=central && express && car==HubLift::central;
            const bool right=central && express && car==HubLift::express;
            V last=left?chord(0):rim(0);
            int n=0;
            auto join=[&](V next){
                const int end=int(std::lround(std::atan2(next.z,next.x-centre.x)*sides/glm::two_pi<float>()));
                triangle(last,inner(n),next);
                while(n<end){
                    triangle(next,inner(n),inner(n+1));
                    ++n;
                }
                last=next;
            };
            if(left)for(int i=1;i<=chordSteps;++i)join(chord(i));
            for(int i=left?split+1:1;i<=(right?split:sides/2);++i)join(rim(i));
            if(right)for(int i=chordSteps-1;i>=0;--i)join(chord(i));
        }
    }
}

inline void Planter(Builder& b,V base,float r,int seed){
    const bool tall=seed==0;
    const float h=tall?.78f:.61f;
    Turn(b,base,up,tall?24:16,{
        {0,.004f,seal,Metal},{.77f*r,.004f,seal,Metal},{.77f*r,.075f,mint,Light},
        {.79f*r,.103f,brass,Fleet::Polished},{.83f*r,.153f,bone,Cabin},
        {r,h-.089f,brass,Metal},{r,h-.048f,jade,Cabin},{r*.93f,h,brass,Metal},
        {.85f*r,h,moss,Cabin},{.8f*r,h-.042f,moss,Cabin},{0,h-.042f}});
    const int stems=tall?18:10;
    for(int i=0;i<stems;++i){
        const auto ray=Radial(2.399963f*i+seed);
        const float k=std::sqrt((i+.5f)/stems);
        const auto foot=base+(h-.048f)*up+r*.51f*k*ray;
        const auto bud=foot+up*((tall?1.26f:.79f)*(1.f-.65f*k*k)+.057f*(i%3))
                           +ray*(r*k*.23f);
        b.tube(foot,bud,.013f,leaf,Fleet::Matte,5);
        // Fold the blades down the midrib. Alternate the leaves so the
        // outer crown spills over the bowl and the high stems stay visible.
        for(int j=0;j<3;++j){
            const V axis=Radial(2.399963f*i+seed+(j-1)*1.58f);
            const V a=glm::mix(foot,bud,.2f*j),tip=a+.33f*r*axis+(.17f+.046f*j)*up;
            const V v=.070f*glm::cross(up,axis),m=.5f*(a+tip)+up*.058f;
            b.quad(a,m+v,tip,m+up*.028f,j==1?moss:leaf,Fleet::Matte);
            b.quad(a,m+up*.028f,tip,m-v,j==1?leaf:moss,Fleet::Matte);
        }
        constexpr V colours[]={rose,apricot,bone,lilac};
        const V tint=colours[(i+seed)%4];
        const auto axes=Builder::axes(glm::normalize(up+(.5f+k)*ray));
        const int petals=i%3?6:8;
        for(int j=0;j<petals;++j){
            const V d=axes*Builder::circle(j,petals),t=glm::cross(axes[2],d);
            const float size=(tall?.139f:.11f)*(1.f-.075f*(i%3));
            const V mid=bud+size*(d*.59f+axes[2]*.43f),side=t*size*.34f;
            const V peak=bud+size*(d+axes[2]*.47f),fold=mid-.032f*axes[2];
            b.quad(bud,mid-side,peak,fold,tint*.75f,Fleet::Matte);
            b.quad(bud,fold,peak,mid+side,tint,Fleet::Matte);
        }
        b.cone(bud,bud+axes[2]*.068f,.039f,.023f,warm,Fleet::Light,6);
    }
}

// Short, continuous handrail arcs on either side of every cardinal gate.
// The moving leaves pass behind these uprights, on two smaller radii.
inline void Landing(Builder& b,int car,float y,V tone){
    const V p=Centre(car,y);
    const float r=float(HubLift::radii[car]),rail=r+.181f;
    const float half=std::asin((float(HubLift::gates[car])+.053f)/rail);
    Turn(b,p,up,sides,{
        {r+.36f,.006f,brass,Metal},{r+.31f,.006f,seal,Metal},{r+.1f,.006f,tone,Light},
        {r+.026f,.006f,seal,Metal},{r,0,iron,Metal},{r,-.37f,tone,Light},
        {r,-.409f,seal,Metal},{r,-.53f}});
    for(int face=0;face<4;++face){
        const float a=glm::half_pi<float>()*face;
        V last{};
        for(int i=0;i<=8;++i){
            const auto d=Radial(a+glm::mix(half,glm::half_pi<float>()-half,i/8.f));
            const auto point=p+rail*d;
            if(i%4==0){
                b.tube(point,point+1.118f*up,.049f,iron,Metal,8);
                b.tube(point+1.12f*up,point+1.165f*up,.05f,tone,Light,8);
            }
            if(i){
                b.beam(last+1.083f*up,point+1.083f*up,.041f,.038f,brass,Metal);
                b.beam(last+.25f*up,point+.25f*up,.036f,.025f,slate,Metal);
                b.quad(last+.44f*up,point+.44f*up,point+.469f*up,last+.469f*up,tone,Light);
            }
            last=point;
        }
    }
}
inline void Gallery(Builder& b,int floor,V tone,std::string_view name){
    const float y=float(HubLift::Height(floor));
    const V p=y*up;
    const bool crown=floor==3;
    if(crown){
        // A low parapet and a deep flared reveal connect the observation
        // gallery to the transparent outer band of the station tower.
        Turn(b,p,up,sides,{
            {42,-3,slate,Cabin},{radius,.72f,brass,Metal},{radius-.08f,.72f,tone,Light},
            {radius-.08f,.674f,slate,Cabin},{radius,0}});
        Turn(b,p,up,sides,{
            {0,7.1f,white,Light},{3.9f,7.1f,copper,Metal},{5.f,6.4f,iron,Cabin},
            {11.f,6.4f,tone,Light},{11.4f,6.4f,seal,Cabin},{16,6.4f,pearl,Cabin},
            {19.9f,4.32f,tone,Light},{20,4.32f,seal,Metal},{42,4,seal,Cabin}});
    }else{
        Turn(b,p,up,sides,{
            {radius,7.47f,slate,Cabin},{radius,6.f,tone,Light},{radius,5.86f,seal,Metal},
            {radius,4.21f,brass,Metal},{radius,4.15f,floor==1?jade:slate,Cabin},
            {radius,.82f,brass,Metal},{radius,.73f,seal,Cabin},
            {radius,.24f,tone,Light},{radius,.18f,iron,Cabin},{radius,0}});
    }
    Turn(b,p,up,sides,{
        {radius,.003f,seal,Metal},{17.6f,.003f,tone,Light},{17.52f,.003f,brass,Fleet::Polished},
        {17.42f,.003f,seal,Metal},{17.12f,.003f}});
    for(int i=0;i<16;++i){
        const auto d=Radial(i*glm::two_pi<float>()/16),x=glm::cross(d,up);
        const auto frame=Builder::axes(-d);
        const auto wall=p+d*radius;
        b.box(wall+up*(crown?2.44f:3.73f),{.087f,crown?1.84f:3.73f,.099f},iron,Metal,.03f,frame);
        b.box(wall-.107f*d+up*(crown?2.44f:3.73f),{.024f,crown?1.68f:3.36f,.01f},tone,Light,0,frame);
        if(i%4==0){
            // Wall-mounted signs avoid the central shafts. At the crown
            // the label sits beneath the glass and above the footlights.
            const auto at=p+d*19.46f+(crown?.72f:3.76f)*up;
            if(!crown){
                b.box(at+.29f*d,{3.72f,1.03f,.08f},seal,Metal,.074f,frame);
                Label(b,at+.19f*d,name,.54f,white,x);
                Label(b,at+.19f*d-.638f*up,floor==1?"02   BOTANICAL WALK":"03   FLIGHT CONTROL",.28f,tone,x);
            }
            Label(b,p+d*16.f+up*.011f,name,.51f,tone,-x,-d);
        }
        if(floor==1){
            // Deep wall pockets behind the promenade edge carry flowering
            // vines. Keep all foliage outside the camera clearance ring.
            const V vine=Radial((i+.5f)*glm::two_pi<float>()/16),side=glm::cross(up,vine);
            const V root=p+19.905f*vine;
            const auto tangent=Builder::axes(-vine);
            b.box(root+.34f*up,{1.85f,.34f,.078f},jade,Cabin,.048f,tangent);
            b.box(root+.681f*up,{1.85f,.05f,.086f},brass,Metal,.021f,tangent);
            for(int j=-4;j<=4;++j){
                const float h=1.25f+.79f*std::cos(1.1f*j+i);
                const V stem=root+side*(j*.34f)+.71f*up;
                const V head=stem+up*h+side*(.16f*std::sin(float(i+j)));
                b.beam(stem,head,.021f,.016f,leaf,Fleet::Matte);
                for(int k=0;k<4;++k){
                    const V a=glm::mix(stem,head,k*.22f);
                    const V t=up*.28f+side*(k%2?.245f:-.245f);
                    const auto v=.081f*up;
                    b.quad(a,a+.48f*t+v,a+t,a+.5f*t-v,k%2?leaf:moss,Fleet::Matte);
                }
                for(int k=0;k<6;++k){
                    const auto q=Builder::circle(k,6);
                    const V t=.193f*(side*q.x+up*q.y),v=glm::cross(vine,t)*.35f;
                    b.quad(head,head+.61f*t+v,head+t-.074f*vine,head+.61f*t-v,
                           (i+j)%3?lilac:rose,Fleet::Matte);
                }
                b.tube(head,head-.035f*vine,.053f,warm,Light,7);
            }
        }
    }
}

inline void Decks(Builder& b){
    const float garden=float(HubLift::promenade),command=float(HubLift::command);
    const float crown=float(HubLift::crown),roof=command+7.47f;
    const float r=float(HubLift::radii[HubLift::central]),fast=float(HubLift::radii[HubLift::express]);
    Plate(b,garden,true,false,iron);
    Plate(b,command-.53f,true,false,slate,false);
    Plate(b,command,true,true,iron);
    Plate(b,roof,false,true,slate,false);
    Plate(b,crown-.53f,false,true,seal,false);
    Plate(b,crown,false,true,iron);
    Gallery(b,1,mint,"PROMENADE");
    Gallery(b,2,warm,"COMMAND");
    Gallery(b,3,ice,"OBSERVATORY");
    for(int floor=0;floor<=3;++floor)for(int car:{HubLift::central,HubLift::express})
        if(HubLift::Serves(car,floor))Landing(b,car,float(HubLift::Height(floor)),car?ice:mint);
    // Bottom of the main well. The express well ends on the intact
    // promenade ceiling, with space beneath the car for its lower fairing.
    Turn(b,{},up,sides,{{r,-.53f,iron,Metal},{r,-1.7f,seal,Cabin},{0,-1.7f}});
    const V origin=Centre(HubLift::express,0);
    Turn(b,origin,up,sides,{{fast,crown-.53f,iron,Metal},{fast+.055f,crown-.6f,slate,Cabin},
                          {fast+.055f,roof+.07f,iron,Metal},{fast,roof}});
    for(int i=0;i<12;++i){
        const float y=roof+1.5f+i*4.86f;
        Turn(b,origin,up,sides,{
            {fast+.027f,y+.18f,seal,Metal},{fast+.027f,y+.095f,i%3?ice:white,Light},
            {fast+.027f,y,seal,Metal},{fast+.027f,y-.12f}});
    }
    for(int i=0;i<8;++i){
        const auto d=Radial((i+.5f)*glm::quarter_pi<float>());
        const auto p=origin+(fast+.016f)*d;
        b.beam(p+roof*up,p+(crown-.53f)*up,.079f,.009f,brass,Metal);
    }
    Label(b,origin+up*(command+.011f)+forward*3.67f,"CROWN EXPRESS",.29f,ice,{1,0,0},-forward);
    Label(b,origin+up*(crown+.011f)+forward*3.67f,"COMMAND",.36f,warm,{1,0,0},-forward);
}
} // namespace Atrium

inline void AtriumLift(Builder& b,bool express){
    using namespace Atrium;
    const float r=float(HubLift::radii[express]);
    const V tone=express?ice:mint;
    Turn(b,{},up,sides,{
        {0,-.38f,iron,Metal},{.77f*r,-.38f,seal,Metal},{r-.12f,-.17f,tone,Light},
        {r-.04f,-.12f,brass,Metal},{r-.015f,0,seal,Cabin},{r-.143f,0,tone,Light},
        {r-.182f,0,brass,Fleet::Polished},{r-.223f,0,slate,Cabin},{.69f*r,0,seal,Metal},
        {.68f*r,0,iron,Cabin},{.42f*r,0,brass,Fleet::Polished},{.41f*r,0,jade,Cabin},{0,0}});
    for(int j=0;j<8;++j){
        const V n=Radial(j*glm::quarter_pi<float>()),x=glm::cross(up,n);
        const V p=n*(.84f*r)+.01f*up;
        if(j%2==0){
            for(float s:{-1.f,1.f}){
                const auto wing=.19f*n+.26f*s*x;
                StationInterior::Inlay(b,p+wing*.5f,wing*.5f,s*.031f*n,tone);
            }
        }
        const V axis=Radial((j+.5f)*glm::quarter_pi<float>());
        StationInterior::Inlay(b,axis*(.57f*r)+.004f*up,glm::cross(up,axis)*.014f,axis*(.36f*r),brass,Metal);
    }
    if(express){
        Label(b,{0,.008f,0},"CROWN",.32f,white,{1,0,0},-forward);
    }else{
        for(int i=0;i<int(HubLift::pots.size());++i){
            const auto p=HubLift::pots[i];
            Planter(b,{float(p.x),0,float(p.y)},float(HubLift::PotRadius(i)),i);
        }
    }
}

inline glm::mat4 GatePose(bool express,int face,int side,float open){
    const float r=float(HubLift::radii[express]);
    const float angle=std::asin(float(HubLift::gates[express])*glm::clamp(open,0.f,1.f)/r);
    const float k=side>0?1.f:(r+.107f)/(r+.045f);
    return glm::scale(glm::rotate(glm::mat4(1),face*glm::half_pi<float>()+side*angle,up),V(side*k,1,k));
}

inline void AtriumGate(Builder& b,bool express){
    const float r=float(HubLift::radii[express]);
    const float sweep=std::asin((float(HubLift::gates[express])+.075f)/r);
    V last=forward*(r+.045f);
    for(int i=0;i<=8;++i){
        const V q=Atrium::Radial(i*sweep/8.f)*(r+.045f);
        if(i%4==0)b.tube(q+.196f*up,q+1.032f*up,.021f,pearl,Metal,6);
        if(i){
            b.beam(last+up, q+up,.018f,.035f,warm,Light);
            b.beam(last+.217f*up,q+.217f*up,.018f,.023f,copper,Metal);
            b.quad(last+.53f*up,q+.53f*up,q+.57f*up,last+.57f*up,ice,Light);
        }
        last=q;
    }
}
