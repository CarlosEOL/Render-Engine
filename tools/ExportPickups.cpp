// Feed the game's unmounted, unembellished high LODs to Blender.
#include "SurfaceFleet.h"
#include <fstream>
#include <iomanip>

int main(){
    using namespace PickupMesh;
    std::ofstream out("build/dock/pickups.txt");
    out<<std::setprecision(9);
    for(int id=first;id<end;++id){
        const auto k=Kind(id-first);
        std::vector<AstronautMesh::Vertex> mesh;
        Fleet::Builder b{mesh,true};
        if(k>=Kind::Rod)MeleeArt::Append(b,k);
        else if(k>=Kind::Heritage)Wardrobe::Append(b,k,Wardrobe::Default(k));
        else if(k<Kind::Pulse)AppendCollectible(mesh,k,true);
        else AppendEquipment(mesh,k,true);
        out<<"# "<<Fleet::models[id].label<<'\n';
        for(const auto& v:mesh)
            out<<v.position.x<<' '<<v.position.y<<' '<<v.position.z<<' '
               <<v.normal.x<<' '<<v.normal.y<<' '<<v.normal.z<<' '<<v.color.x<<' '<<v.color.y<<' '<<v.color.z<<' '<<v.joint<<' '<<v.material<<'\n';
    }
    return !out;
}
