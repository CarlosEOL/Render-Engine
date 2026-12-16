#include "SpawnCatalog.h"
#include "PickupView.h"
#include "HeldMotion.h"
#include "MeleeMotion.h"
#include "SurfaceFleet.h"
#include "GearMods.h"
#include "GearArt.h"
#include "VehiclePhysics.h"
#include <array>
#include <cmath>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
void Check(bool ok,const char* label,const char* what){
    if(!ok)throw std::runtime_error(std::string(label)+"  "+what);
}

void CheckGearMods(){
    using namespace GearMods;
    constexpr int model=PickupView::pulse;
    constexpr const char* label="Cosmetic inventory";
    static_assert(Bit(0)==Bit(rail)); // Same wire bit, different item families.
    static_assert(FromCatalog(CatalogId(0)+1)==-1 && FromCatalog(CatalogId(count-1)-1)==-1);
    Bag bag;
    Set mask=0;
    Check(!bag.Toggle(model,mask,0) && !mask && bag==Bag{},label,"Empty bag created an item");
    bag.stock[0]=bag.stock[2]=1;
    Check(bag.Toggle(model,mask,0) && bag.Toggle(model,mask,2) && mask==(Bit(0)|Bit(2)) &&
          bag==Bag{},label,"Independent sockets did not keep both cosmetics");
    for(int invalid:{-1,1,rail,count}){
        Check(!bag.Toggle(model,mask,invalid) && mask==(Bit(0)|Bit(2)) && bag==Bag{},
              label,"Rejected replacement changed the bag or installed set");
    }
    bag.stock[1]=1;
    Check(bag.Toggle(model,mask,1) && mask==(Bit(1)|Bit(2)) && bag.stock[0]==1 &&
          !bag.stock[1] && !bag.stock[2],label,"Replacement failed to refund the previous cosmetic");
    Check(bag.Toggle(model,mask,1) && mask==Bit(2) && bag.stock[1]==1,
          label,"Removal affected another socket");
    bag.Return(model,mask);
    Bag expected;
    expected.stock[0]=expected.stock[1]=expected.stock[2]=1;
    Check(bag==expected,label,"Shared bit credited an unrelated item family");

    std::array<bool,count> supported{};
    for(int id=-1;id<=int(Fleet::models.size());++id){
        const auto defaults=Default(id);
        Check(Visible(id,defaults)==defaults,label,"Invalid default appearance");
        if(PickupMesh::Wardrobe::Supports(id)){
            const auto original=PickupMesh::Wardrobe::Default(PickupMesh::Kind(id-PickupMesh::first));
            const auto decoded=Kit(id,defaults);
            Check(original.glass==decoded.glass && original.utility==decoded.utility &&
                  original.rail==decoded.rail,label,"Default appearance did not round-trip");
        }else if(id==butterfly){
            Set selected=defaults;
            Bag empty;
            for(int i=skinFirst;i<count;++i){
                Check(empty.Toggle(id,selected,i) && selected==Bit(i) && SkinIndex(selected)==i-skinFirst &&
                      empty==Bag{},parts[i].name,"Finish changed inventory or selected two skins");
                supported[i]=true;
            }
            empty.Return(id,selected);
            Check(empty==Bag{} && !empty.Toggle(id,selected,rail),label,"Skin leaked into pouch");
            for(int raw=0;raw<256;++raw){
                const Set clean=Visible(id,Set(raw));
                Check(clean && !(clean&(clean-1)) && clean==Visible(id,clean),label,"Invalid finish mask");
            }
            continue;
        }else Check(!defaults,label,"Unexpected default on a plain item");

        Bag full;
        full.stock.fill(1);
        auto pouch=full;
        Set installed=0,allowed=0;
        for(int i=0;i<count;++i){
            const auto before=pouch;
            const auto prior=installed;
            const bool changed=pouch.Toggle(id,installed,i);
            if(!Compatible(id,i)){
                Check(!changed && installed==prior && pouch==before,parts[i].name,"Incompatible slot mutated");
                continue;
            }
            Check(changed && Installed(installed,i) && !pouch.stock[i] && !(allowed&Bit(i)),
                  parts[i].name,"Missing or aliased cosmetic in model layout");
            allowed|=Bit(i);
            supported[i]=true;
        }
        Check(bool(allowed)==PickupView::Supported(id),label,"Unexpected model eligibility");
        pouch.Return(id,installed);
        Check(pouch==full,label,"Model swap duplicated or lost a cosmetic");
        if(Compatible(id,rail)){
            // Cosmetic sets that require two items must debit and refund both atomically.
            Bag partial;
            Set appearance=0;
            partial.stock[reflex]=1;
            const auto initial=partial;
            Check(!partial.Toggle(id,appearance,reflex) && !appearance && partial==initial,
                  label,"Missing prerequisite consumed stock");
            partial.stock[rail]=1;
            const auto complete=partial;
            Check(partial.Toggle(id,appearance,reflex) && appearance==(Bit(rail)|Bit(reflex)) &&
                  partial==Bag{},label,"Grouped purchase did not debit both items");
            Check(partial.Toggle(id,appearance,rail) && !appearance && partial==complete,
                  label,"Grouped removal lost or duplicated items");
        }
        // Exhaust the replicated byte, including unknown bits and conflicting sockets.
        for(int raw=0;raw<256;++raw){
            const auto clean=Visible(id,Set(raw));
            Check(!(clean&~(raw&allowed)) && Visible(id,clean)==clean,label,"Invalid mask normalization");
            if(!PickupMesh::Wardrobe::Supports(id)){
                const auto decoded=Kit(id,Set(raw));
                Check(!decoded.glass && !decoded.utility && !decoded.rail,label,"Shared bit crossed item families");
            }
            unsigned requested=0,occupied=0;
            for(int i=0;i<count;++i)if(Compatible(id,i) && Installed(Set(raw),i)){
                const unsigned socket=1u<<parts[i].socket;
                requested|=socket;
                if(!Installed(clean,i))continue;
                Check(!(occupied&socket),parts[i].name,"Two cosmetics occupy one socket");
                occupied|=socket;
            }
            Check(requested==occupied,label,"Normalization dropped a valid socket");
        }
    }
    for(int i=0;i<count;++i)
        Check(supported[i] && FromCatalog(CatalogId(i))==(i<skinFirst?i:-1),parts[i].name,"Unreachable cosmetic registry entry");
    std::cout<<count<<" cosmetics passed inventory, compatibility and mask checks\n";
}

void CheckGearEffects(){
    using namespace GearMods;
    constexpr const char* label="Cosmetic effects";
    // Independent wire expectations. Decorative flags mute their glow, while
    // the two utility flags light up an otherwise dark installed part.
    constexpr std::array<Set,count> flags{0x10,0x20,0x40,0x80,0,0,0,0,0x40,0x80};
    for(int id=-1;id<=int(Fleet::models.size());++id){
        const auto defaults=Default(id);
        Check(Normalize(id,defaults)==defaults && !Kit(id,defaults).lit,label,"Unexpected effect at spawn");
        for(int raw=0;raw<256;++raw){
            const Set geometry=Visible(id,Set(raw));
            const Set clean=Normalize(id,Set(raw));
            Set expected=geometry;
            for(int part=0;part<count;++part){
                const bool fitted=flags[part] && Compatible(id,part) && Installed(geometry,part);
                const bool active=fitted && (bool(raw&flags[part])==(part>=rail));
                if(fitted)expected|=Set(raw&flags[part]);
                Check(Enabled(id,clean,part)==active,parts[part].name,"Incorrect replicated effect state");
                Set changed=clean;
                Check(ToggleEffect(id,changed,part)==fitted && changed==(clean^(fitted?flags[part]:0)),
                      parts[part].name,"Toggle affected another socket or an absent part");
                if(fitted)Check(Enabled(id,changed,part)!=active && ToggleEffect(id,changed,part) && changed==clean,
                                parts[part].name,"Effect did not round-trip");
            }
            Check(clean==expected && Normalize(id,clean)==clean && Visible(id,clean)==geometry,
                  label,"Normalization lost a valid effect or kept a stale flag");
            const auto kit=Kit(id,clean);
            Check(kit.lit==(kit.utility&(raw>>6)),label,"Utility light channels crossed");
        }

        for(int part=0;part<count;++part)if(flags[part] && Compatible(id,part)){
            const auto name=parts[part].name;
            Bag bag;
            bag.stock.fill(2);
            const auto full=bag;
            std::array<Set,2> slots{};
            for(auto& mask:slots)Check(bag.Toggle(id,mask,part) && Enabled(id,mask,part)==(part<rail),
                                       name,"Incorrect effect after installation");
            const auto fitted=bag;
            const auto initial=slots[1];
            Check(ToggleEffect(id,slots[0],part) && slots[0]!=initial && slots[1]==initial && bag==fitted,
                  name,"Switch changed stock or the other mount");
            Check(bag.Toggle(id,slots[0],part) && !(slots[0]&flags[part]) && !Enabled(id,slots[0],part) &&
                  !ToggleEffect(id,slots[0],part),name,"Removed part retained a switch");
            Check(bag.Toggle(id,slots[0],part) && slots[0]==initial && bag==fitted,
                  name,"Reinstallation did not restore defaults");
            for(auto mask:slots)bag.Return(id,mask);
            Check(bag==full,name,"Toggling effects duplicated or lost inventory");
        }
    }
    std::cout<<"Cosmetic effect masks, independent mounts and reset checks passed\n";
}

void CheckMesh(const Fleet::Vehicle& item){
    constexpr float tolerance=.001001f; // One millimetre plus float rounding.
    std::vector<AstronautMesh::Vertex> vertices;
    size_t full=0;
    for(bool detail:{true,false}){
        Fleet::Builder builder{vertices,detail};
        const size_t start=vertices.size();
        item.generate(builder);
        const auto count=vertices.size()-start;
        Check(count>0 && count%3==0,item.label,"Expected triangles");
        Check(count<20000u*3,item.label,"Pickup triangle budget exceeded");
        if(detail)full=count;
        else Check(count<full,item.label,"Distant mesh did not reduce triangle count");
        glm::vec3 lo(1e6f),hi(-1e6f);
        bool normals=true,finite=true;
        for(size_t i=start;i<vertices.size();++i){
            const auto& v=vertices[i];
            normals &= std::abs(glm::length(v.normal)-1.f)<.001f;
            finite &= std::isfinite(glm::length(v.position));
            lo=glm::min(lo,v.position);
            hi=glm::max(hi,v.position);
        }
        for(size_t i=start;i+2<vertices.size();i+=3){
            const auto& a=vertices[i];
            const auto& b=vertices[i+1];
            const auto& c=vertices[i+2];
            const auto face=glm::cross(b.position-a.position,c.position-a.position);
            normals &= glm::dot(face,a.normal+b.normal+c.normal)>0;
        }
        Check(normals,item.label,detail?"Invalid near mesh normals":"Invalid far mesh normals");
        const auto half=item.halfSize;
        if(!finite || std::abs(lo.y)>tolerance || hi.y>2*half.y+tolerance ||
           glm::max(-lo.x,hi.x)>half.x+tolerance || glm::max(-lo.z,hi.z)>half.z+tolerance){
            std::cerr<<item.label<<(detail?" near":" far")<<" mesh outside resting bounds (mm)";
            for(auto p:{lo,hi})std::cerr<<"  "<<1000*p.x<<", "<<1000*p.y<<", "<<1000*p.z;
            std::cerr<<'\n';
            throw std::runtime_error("Invalid pickup bounds");
        }
    }
}

void CheckDrop(int id,const Fleet::Vehicle& item){
    constexpr double radius=6371000.;
    const auto surface=[](glm::dvec3){return radius;};
    const glm::dvec3 ground(0,radius,0);
    VehiclePhysics::State prop;
    prop.Spawn(id,ground+glm::dvec3(0,.5,0),glm::dmat3(1),glm::dvec3(item.halfSize));
    Check(glm::distance(prop.half,glm::dvec3(item.halfSize))<.001,
          item.label,"Collision bounds disagree with mesh envelope");
    Check(prop.mass==PickupMesh::massKg[id-PickupMesh::first] && prop.mass>0 && prop.mass<3,
          item.label,"Unexpected pickup mass");
    for(double g:{1.62,9.81}){
        auto falling=prop;
        falling.Advance(.2,g,{},true,surface);
        Check(!falling.grounded && std::abs(falling.velocity.y+.2*g)<1e-7 &&
              falling.position.y<prop.position.y,item.label,"Incorrect free fall");
        for(int i=0;i<120;++i)falling.Advance(1./60,g,{},true,surface);
        Check(falling.grounded && glm::distance(falling.position,ground)<.001 &&
              glm::length(falling.velocity)<.001,item.label,"Did not settle on solid ground");
        falling.Advance(.25,g,{1,1},false,surface);
        Check(falling.grounded && glm::distance(falling.position,ground)<.001,
              item.label,"Pickup drifted under driving input");
    }
}
}

void CheckFinishes(){
    using namespace PickupMesh;
    std::vector<AstronautMesh::Vertex> vertices;
    int variants=0;
    for(auto k:{Kind::Pulse,Kind::Arc,Kind::Miner}){
        const auto id=Id(k);
        for(int bits=0;bits<256;++bits){
            const auto mask=GearMods::Visible(id,GearMods::Set(bits));
            if(mask!=bits)continue;
            vertices.clear();
            Fleet::Builder b{vertices,true};
            AppendEquipment(vertices,k,true);
            for(int part=0;part<GearMods::rail;++part)
                if(GearMods::Installed(mask,part))GearArt::Append(b,part,GearMods::Enabled(id,mask,part));
            Check(vertices.size()<60000,Fleet::models[id].label,"Customized equipment exceeded triangle budget");
        }
    }
    for(int id=Id(Kind::Heritage);id<end;++id){
        if(!Wardrobe::Supports(id) && id!=GearMods::butterfly)continue;
        const auto k=Kind(id-first);
        const auto bind=mount(k);
        const auto label=Fleet::models[id].label;
        for(int bits=0;bits<256;++bits){
            const auto mask=GearMods::Visible(id,GearMods::Set(bits));
            if(mask!=bits)continue;
            ++variants;
            for(bool detail:{true,false}){
                vertices.clear();
                Fleet::Builder b{vertices,detail};
                if(id==GearMods::butterfly)MeleeArt::Append(b,k,GearMods::SkinIndex(mask));
                else Wardrobe::Append(b,k,GearMods::Kit(id,mask));
                Check(vertices.size()<60000,label,"Customized pickup exceeded triangle budget");
                bool metal=false;
                for(const auto& v:vertices){
                    const V p=bind.rest()*v.position+bind.origin-V(0,bind.half.y,0);
                    Check(glm::all(glm::lessThanEqual(glm::abs(p),bind.half+V(.001f))),
                        label,"Cosmetic outside resting envelope");
                    Check(std::abs(glm::length(v.normal)-1.f)<.001f && std::isfinite(glm::length(v.color)),
                        label,"Invalid shading input");
                    metal|=v.material==float(Fleet::Metal) || v.material==float(Fleet::Polished);
                }
                Check(metal,label,"Missing reflective material");
                if(Wardrobe::Supports(id)){
                    size_t moving=0;
                    for(size_t i=0;i<vertices.size();i+=3){
                        const auto joint=vertices[i].joint;
                        Check((joint==0 || joint==1) && vertices[i+1].joint==joint &&
                              vertices[i+2].joint==joint,label,"Animation split a triangle");
                        if(joint==1)moving+=3;
                    }
                    Check(moving && moving<vertices.size(),label,"Missing fixed or moving mesh");
                }
            }
        }
    }
    std::cout<<variants<<" prop finishes checked at both detail levels\n";
}

void CheckHandling(){
    using namespace PickupMesh;
    HeldMotion::Motor step,split;
    const V goal(.25f,.16f,.32f);
    step.Drive(goal,38.f,.1f);
    for(int i=0;i<12;++i)split.Drive(goal,38.f,1.f/120.f);
    Check(glm::distance(step.value,split.value)<1e-5f && glm::distance(step.velocity,split.velocity)<1e-4f,
          "Held IK","Damping depends on frame rate");
    HeldMotion light,heavy;
    light.Bind(Id(Kind::Stick),9.81f);heavy.Bind(Id(Kind::Axe),9.81f);
    Check(light.frequency>heavy.frequency && heavy.weight>light.weight,"Held IK","Mass has no effect");
    heavy.BeginFrame(.04f);
    heavy.Bind(Id(Kind::Axe),0);
    Check(heavy.weight==0,"Held IK","Weight persisted in free fall");
    heavy.primary.velocity=V(3);
    heavy.BeginFrame(.04f);
    heavy.Bind(Id(Kind::Rod),9.81f);
    Check(heavy.primary.velocity==V(0),"Held IK","Momentum carried across an item change");
    for(float phase:{-.1f,0.f,1.f,1.1f})
        Check(Handling::ShellMotion(phase)==0 && Handling::Reaction(phase)==glm::vec2(0),
              "Prop clip","Nonzero displacement at rest");
    Check(Handling::ShellMotion(.14f)>.99f && Handling::Reaction(.23f).y>.99f,
          "Prop clip","Missing motion at peak");
    for(int i=1;i<=100;++i){
        const float t=i*.01f;
        const auto shell=Handling::ShellMotion(t);
        Check(shell>=0 && shell<=1 && std::abs(shell-Handling::ShellMotion(t-.01f))<.15f &&
              glm::distance(Handling::Reaction(t),Handling::Reaction(t-.01f))<.16f,
              "Prop clip","Discontinuous motion");
    }
    for(int j=0;j<int(AstronautMesh::Style::Count);++j){
        const float size=AstronautMesh::Scale(AstronautMesh::Style(j));
        for(int model=Id(Kind::Rod);model<=end;++model){
            const auto id=ForSize(model,size<1.f);
            const auto kind=Kind(id-first);
            const char* label=id==end?"Fallback":Fleet::models[id].label;
            Check(kind!=Kind::Novelty || size==1.f,label,"Unexpected junior appearance");
            HeldMotion motion;
            const auto start=Handling::Sample(kind,0);
            float travel=0,lean=0;
            auto prior=start.torso;
            for(int n=0;n<=100;++n){
                auto f=Handling::Sample(kind,.01f*n);
                motion.BeginFrame(.01f*Handling::Duration(kind));
                motion.Bind(id==end?Id(Kind::Rod):id,9.81f);
                auto driven=f;
                motion.DriveClip(driven);
                Check(std::abs(glm::determinant(glm::mat3(driven.turn))-1)<1e-4f &&
                      std::isfinite(glm::length(driven.hand)),"Held IK","Nonfinite or stretched prop");
                if(f.socket!=0)Check(glm::distance(driven.other,driven.hand+V(driven.turn[2])*f.socket)<1e-5f,
                    label,"Secondary palm lost its socket during a turn");
                Check(glm::distance(f.torso,prior)<.1f,label,"Abrupt torso motion");
                prior=f.torso;
                lean=glm::max(lean,glm::distance(f.torso,start.torso));
                const float reach=glm::distance(f.hand,V(-.29f,1.48f,0));
                Check(reach<.634f && reach>.09f,label,"Primary hand outside skeleton");
                if(f.both){
                    const float other=glm::distance(f.other,V(.29f,1.48f,0));
                    Check(other<.634f && other>.09f,label,"Second hand outside skeleton");
                }
                Check(std::abs(glm::determinant(glm::mat3(f.turn))-1.f)<.001f,label,"Non-rigid pose");
                travel=glm::max(travel,glm::distance(f.hand,start.hand));
                if(n==100)Check(glm::distance(f.hand,start.hand)<.0001f &&
                    glm::distance(f.other,start.other)<.0001f &&
                    glm::distance(f.torso,start.torso)<.0001f &&
                    glm::distance(f.turn[0],start.turn[0])<.0001f,label,"Motion did not return to idle");
            }
            if(kind>=Kind::Rapier && kind<=Kind::Axe)Check(lean>.05f,label,"No torso animation");
            Check(travel>.05f && Handling::Duration(kind)>0.f,label,"Stationary prop");
        }
    }
}

void CheckPickups(){
    CheckFinishes();
    CheckHandling();
    CheckGearMods();
    CheckGearEffects();
    {
        const glm::vec3 forward(0,0,1);
        for(float lateral:{-.28f,.23f}){
            const glm::vec3 arm(lateral,.16f,.37f);
            const float depth=PickupView::Extension(arm,forward,.6342f);
            Check(depth>0 && std::abs(glm::length(arm+forward*depth)-.6342f)<1e-5f,
                  "Held IK","Focus pose stretched or underextended an arm");
        }
        Check(std::isfinite(PickupView::Extension({.7f,0,.2f},forward,.6342f)),
              "Held IK","Unreachable target produced an invalid pose");
        for(float height:{-.20f,.20f,.52f,.59f}){
            const glm::vec3 left(-.26f,height,.25f),right(.23f,height,.29f);
            const auto shift=PickupView::ReachShift(left,right,.632f);
            const auto longest=std::max(glm::length(left+shift),glm::length(right+shift));
            Check(longest<=.63201f && (height<.5f?shift==glm::vec3(0):longest>.63199f),
                  "Suit","Shared glove contact lost at high camera pitch");
        }
    }
    for(int model:{PickupView::pulse,PickupView::arc,PickupMesh::Id(PickupMesh::Kind::Heritage),
                   PickupMesh::Id(PickupMesh::Kind::Night)}){
        PickupView view;
        view.pressed=model;
        view.Advance(model,true,.07f);
        Check(view.Focus()>0 && view.Focus()<1,"Suit","Missing ready-to-focus transition");
        view.Advance(model,true,.14f);
        Check(view.Focus()==1 && view.Fov(65)<65 && view.Magnification()==(model==PickupView::arc?2.f:1.15f),
              "Suit","Wrong focused view");
        view.pressed=-1;
        view.Advance(model,true,.15f);
        Check(!view.Raised() && view.Fov(65)==65,"Suit","Release changed the base field of view");
        view.pressed=model;
        view.Advance(model,true,.2f);
        view.Advance(model,false,.01f);
        Check(!view.Raised(),"Suit","Menu kept held focus");
        view.pressed=model;
        view.Advance(model,true,.2f);
        view.Advance(PickupMesh::first+int(PickupMesh::Kind::Miner),true,.01f);
        Check(!view.Raised() && view.item<0,"Suit","Focus carried into a different tool");
    }
    static_assert(PickupMesh::first==8 && Formula::end==Fleet::firstGame &&
                  Fleet::firstGame+Fleet::gameCount==Fleet::models.size());
    Check(Fleet::models[Fleet::changingPod].kind==Fleet::Kind::Station &&
          Fleet::InsidePod({0,.94,0}) && !Fleet::InsidePod({0,.94,-1.3}),"Changing pod","Invalid entrance");
    static_assert(!PickupMesh::IsItem(-1) && !PickupMesh::IsItem(7) && !PickupMesh::IsItem(PickupMesh::end));
    constexpr std::string_view queries[]={
        "access blue","access green","access orange","mineral quartz","ore copper",
        "crystal amethyst","sci-fi pulse","sci-fi arc","tool miner","utility knife",
        "1911 heritage","1911 nightfall","ridge","vector",
        "stun rod","rapier","longsword","spear","iron axe","wooden stick",
        "pink novelty","boxing gloves","boxing wraps","butterfly knife","stun gun","foam baton",
        "prism pistol","nova carbine","echo cannon","shock charge","cling bomb","flashbang",
        "prism magazine","nova magazine","echo magazine"
    };
    static_assert(std::size(queries)==int(PickupMesh::Kind::Count));
    SpawnCatalog catalog;
    catalog.AddShips(true);
    for(int id=0;id<int(Fleet::models.size());++id){
        const auto& model=Fleet::models[id];
        catalog.Add(id,model.label,model.tags);
    }
    auto games=catalog;
    for(unsigned char ch:std::string_view("casino"))games.Type(ch);
    Check(games.hits.size()==3,"casino","Missing or extra game stations");
    for(int hit:games.hits){
        const int id=games.entries[hit].id;
        Check(Fleet::Game(id) && Fleet::Fixed(id),"casino","Not a fixed game station");
        const auto& model=Fleet::models[id];
        for(bool detailed:{false,true}){
            std::vector<AstronautMesh::Vertex> mesh;
            Fleet::Builder builder{mesh,detailed};
            model.generate(builder);
            Check(!mesh.empty(),model.label,"Missing game geometry");
            for(const auto& vertex:mesh){
                const auto p=vertex.position,h=model.halfSize;
                Check(std::abs(p.x)<=h.x+.001f && std::abs(p.z)<=h.z+.001f &&
                      p.y>=-.001f && p.y<=2*h.y+.001f,model.label,"Game exceeds placement bounds");
            }
        }
    }
    for(unsigned char ch:std::string_view("#PICKUP"))catalog.Type(ch);
    Check(catalog.hits.size()==std::size(queries),"#pickup","Missing or extra entries");
    for(int id=PickupMesh::first;id<PickupMesh::end;++id){
        const auto& item=Fleet::models[id];
        static_assert(sizeof(SuitInventory)==4);
        SuitInventory suit;
        const auto kind=PickupMesh::Kind(id-PickupMesh::first);
        const int slot=kind==PickupMesh::Kind::Sheath || kind<=PickupMesh::Kind::Command || PickupMesh::Burst(id)?4:
                       kind<=PickupMesh::Kind::Amethyst || PickupMesh::Magazine(id)?2:0;
        int hand=id;
        Check(!suit.Exchange((slot+2)%6,hand) && hand==id,item.label,"Wrong mount accepted");
        Check(suit.Available(hand)==slot && suit.Exchange(slot,hand) && hand==-1,item.label,"Stow failed");
        hand=id;
        Check(suit.Available(hand)==slot+1 && suit.Exchange(slot+1,hand) && suit.Available(id)==-1,
              item.label,"Full pair accepted another item");
        Check(suit.Exchange(slot,hand) && hand==id && suit.Item(slot)==-1 && suit.Item(slot+1)==id,
              item.label,"Retrieve failed");
        Check(!suit.Exchange(-1,hand) && !suit.Exchange(SuitInventory::count,hand) && hand==id,
              item.label,"Out-of-range mount consumed item");
        const int alt=PickupMesh::first+(slot==0?int(PickupMesh::Kind::Pulse):
                                       slot==2?int(PickupMesh::Kind::Quartz):int(PickupMesh::Kind::Crew));
        hand=alt==id?alt+1:alt;
        const int replacement=hand;
        Check(suit.Exchange(slot+1,hand) && hand==id && suit.Item(slot+1)==replacement,
              item.label,"Swap lost or duplicated gear");
        Check(!suit.Move(slot,slot+1) && !suit.Move(slot+1,slot+2) &&
              suit.Move(slot+1,slot) && suit.Item(slot)==replacement && suit.Item(slot+1)==-1 &&
              suit.Exchange(slot+1,hand) && suit.Move(slot,slot+1) &&
              suit.Item(slot)==id && suit.Item(slot+1)==replacement,item.label,"Paired mount drag failed");
        Check(PickupMesh::IsItem(id) && item.kind==Fleet::Kind::Prop,item.label,"Invalid pickup ID or category");
        catalog.query="#pickup ";
        for(unsigned char ch:queries[id-PickupMesh::first])catalog.Type(ch);
        Check(catalog.hits.size()==1 && catalog.Selected()==id,item.label,"Search returned incorrect ID");
        CheckMesh(item);
        CheckDrop(id,item);
    }
    std::cout<<std::size(queries)<<" pickups passed inventory, search, mesh and drop checks\n";
}
