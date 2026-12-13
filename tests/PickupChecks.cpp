#include "SpawnCatalog.h"
#include "SurfaceFleet.h"
#include "VehiclePhysics.h"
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

void CheckPickups(){
    static_assert(PickupMesh::first==8 && PickupMesh::end==Fleet::models.size());
    static_assert(!PickupMesh::IsItem(-1) && !PickupMesh::IsItem(7) && !PickupMesh::IsItem(PickupMesh::end));
    constexpr std::string_view queries[]={
        "access blue","access green","access orange","mineral quartz","ore copper",
        "crystal amethyst","sci-fi pulse","sci-fi arc","tool miner","utility knife"
    };
    static_assert(std::size(queries)==int(PickupMesh::Kind::Count));
    SpawnCatalog catalog;
    catalog.AddShips(true);
    for(int id=0;id<int(Fleet::models.size());++id){
        const auto& model=Fleet::models[id];
        catalog.Add(id,model.label,model.tags);
    }
    for(unsigned char ch:std::string_view("#PICKUP"))catalog.Type(ch);
    Check(catalog.hits.size()==std::size(queries),"#pickup","Missing or extra entries");
    for(int id=PickupMesh::first;id<PickupMesh::end;++id){
        const auto& item=Fleet::models[id];
        static_assert(sizeof(SuitInventory)==4);
        SuitInventory suit;
        const auto kind=PickupMesh::Kind(id-PickupMesh::first);
        const int slot=kind==PickupMesh::Kind::Sheath || kind<=PickupMesh::Kind::Command?4:
                       kind<=PickupMesh::Kind::Amethyst?2:0;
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
