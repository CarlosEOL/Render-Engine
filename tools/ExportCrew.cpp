// Compile with src/AstronautMesh.cpp and /DFLEET_ART_SOURCE for Blender input.
// Compile without that flag to export the actual run-time meshes for preview.
#include "AstronautMesh.h"
#include <fstream>
#include <iostream>
#include <string>

int main(){
    using namespace AstronautMesh;
    for(unsigned i=0;i<std::size(styles);++i){
        const auto mesh=Build(true,Style(i));
        std::ofstream out("build/dock/player"+std::to_string(i)+".raw",std::ios::binary);
        std::ofstream sleeves("build/dock/sleeve"+std::to_string(i)+".bin",std::ios::binary);
        sleeves.write(reinterpret_cast<const char*>(mesh.sleeveCount.data()),8);
        for(auto id:mesh.indices)out.write(reinterpret_cast<const char*>(&mesh.vertices.at(id)),sizeof(Vertex));
        if(!out || !sleeves)return 1;
        std::cout<<styles[i]<<"  "<<mesh.indices.size()/3<<" triangles\n";
#ifndef FLEET_ART_SOURCE
        if(mesh.indices.size()>10800*3 || mesh.indices.size()<7500*3)return 2;
#endif
    }
}
