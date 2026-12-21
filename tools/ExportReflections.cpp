// Export the production LOD and locate the continuous test patch within it.
// Keep all three corners per triangle, including split normals and paint seams.
#include "LightFleetMesh.h"
#include "LuxuryMesh.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

using FleetArt::Mesh;
static void writeHull(const char* name,const Mesh& hull,const Mesh& patch){
    static_assert(sizeof(AstronautMesh::Vertex)==44);
    const auto first=std::search(hull.begin(),hull.end(),patch.begin(),patch.end(),
        [](const auto& a,const auto& b){
            return a.position==b.position && a.normal==b.normal && a.material==b.material;
        });
    if(first==hull.end() || patch.empty() || (first-hull.begin())%3 || patch.size()%3 || hull.size()%3)
        throw std::runtime_error("Test patch missing from detailed ship");
    std::ofstream out(std::string("build/staged/checks/reflections/")+name+".raw",std::ios::binary);
    const uint32_t range[]={uint32_t(first-hull.begin()),uint32_t(patch.size())};
    out.write(reinterpret_cast<const char*>(range),sizeof(range));
    out.write(reinterpret_cast<const char*>(hull.data()),hull.size()*sizeof(hull.front()));
    out.close();
    if(!out)throw std::runtime_error("Failed to write reflection mesh");
    std::cout<<name<<" triangles "<<hull.size()/3<<" patch "<<patch.size()/3<<'\n';
}

int main(){
    if(!FleetArt::Load("assets/fleet/finish.bin"))return 1;
    int doors=0,ramp=0;
    Mesh hull,patch;
    ShipLandingGear::Parts gear;
    LuxuryMesh::Append(hull,doors,ramp,true,true,&gear);
    LuxuryMesh::Yacht yacht{{patch,true},true};
    yacht.forebody();
    writeHull("nocturne",hull,patch);
    hull.clear();
    patch.clear();
    gear={};
    CirrusMesh::Append(hull,doors,ramp,true,&gear);
    Fleet::Builder b{patch,true};
    CirrusMesh::Foil(b,1.f,false);
    writeHull("cirrus",hull,patch);
}
