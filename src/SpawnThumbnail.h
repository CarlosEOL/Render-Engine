#pragma once
#include "SpawnCatalog.h"
#include "SuitInventoryPanel.h"
#include "FighterMesh.h"
#include "CargoMesh.h"
#include "LuxuryMesh.h"
#include "MiningMesh.h"
#include "MissionMesh.h"
#include "LightFleetMesh.h"
#include "StationMesh.h"
#include "DisplayProps.h"
#include "GearMods.h"
#include "GearArt.h"

namespace SpawnPanel {
inline constexpr int previewWidth=340,previewHeight=144;
inline std::vector<Gdiplus::ARGB>& Preview(int id){
    using S=SpawnCatalog;
    using V=glm::vec3;
    if(PickupMesh::IsItem(id) || SharedProp::IsId(id))return SuitPanel::ItemPreview(id);
    if(id==S::Practice)id=S::Ship;
    const int part=GearMods::FromCatalog(id);
    if(part<0 && (id<0?!S::IsShip(id) && !S::IsBaby(id):!Fleet::Known(id))){
        static std::vector<Gdiplus::ARGB> missing(previewWidth*previewHeight,0);
        return missing;
    }
    static std::array<std::vector<Gdiplus::ARGB>,GearMods::count> attachments;
    constexpr auto first=S::firstId;
    static std::array<std::vector<Gdiplus::ARGB>,int(Fleet::models.size())-first> cache;
    auto& pixels=part>=0?attachments.at(part):cache.at(id-first);
    if(pixels.empty()){
        // Exterior LOD only. Drop all triangles as soon as the preview is baked.
        std::vector<AstronautMesh::Vertex> mesh;
        int doors=0,ramp=0,end=0;
        if(part>=0 || id>=0){
            Fleet::Builder builder{mesh,true};
            if(part>=GearMods::rail){
                const auto kind=part==GearMods::rail?PickupMesh::Kind::Ridge:PickupMesh::Kind::Vector;
                const int model=PickupMesh::first+int(kind);
                PickupMesh::Wardrobe::Append(builder,kind,GearMods::Kit(model,GearMods::Bit(part)));
            }else if(part>=0)GearArt::Append(builder,part);
            else Fleet::Get(id).generate(builder);
        }else if(S::IsBaby(id)){
            using Style=AstronautMesh::Style;
            const auto suit=AstronautMesh::Build(false,id==S::BabyBoy?Style::Boy:Style::Girl);
            mesh.reserve(suit.indices.size());
            for(auto index:suit.indices)mesh.push_back(suit.vertices[index]);
        }else if(id==S::Fighter)FighterMesh::Append(mesh,doors,ramp,false);
        else if(S::IsCarrier(id)){
            CargoMesh::Append(mesh,doors,ramp,end,false,S::Variant(id));
            mesh.resize(end);
        }else if(id==S::Aurelia || id==S::Nocturne)LuxuryMesh::Append(mesh,doors,ramp,false,id==S::Nocturne);
        else if(id==S::Prospector || id==S::Borealis)MiningMesh::Append(mesh,doors,ramp,false,id==S::Borealis);
        else if(id==S::Ranger || id==S::Endurance)MissionMesh::Append(mesh,doors,ramp,false,id==S::Endurance);
        else if(Multiplayer::LightFleet(S::Variant(id))){
            LightFleetMesh::Append(mesh,doors,ramp,false,S::Variant(id),nullptr);
            if(S::Variant(id)==Multiplayer::LyraHull)mesh.resize(ramp);
        }
        else if(S::IsStation(id))StationMesh::Append(mesh,false,S::Variant(id));
        else ExplorerMesh::Append(mesh,doors,ramp,false);
        // Show the reels on the player-facing side and the cards above the rail.
        const auto front=glm::normalize(Fleet::Game(id)?(Fleet::GameIndex(id)==2?V(.58f,.26f,-1):V(-.64f,.88f,-1)):
                                       S::IsBaby(id)?V(-.34f,.12f,1):id==S::Endurance?V(-1,1.08f,.74f):
                                       S::IsStation(id)?V(-1,.74f,.74f):
                                       id<0?V(-1,.48f,.74f):V(-1,.38f,.76f));
        const auto right=glm::normalize(glm::cross(V(0,1,0),front));
        SuitPanel::Rasterize(pixels,mesh,glm::transpose(glm::mat3(right,glm::cross(right,front),front)),
                             previewWidth,previewHeight);
    }
    return pixels;
}
inline void Thumbnail(Gdiplus::Graphics& g,int id,const Gdiplus::RectF& bounds){
    if(PickupMesh::IsItem(id) || SharedProp::IsId(id)){
        SuitPanel::Thumbnail(g,id,bounds.X+(bounds.Width-bounds.Height)*.5f,bounds.Y,bounds.Height);
        return;
    }
    constexpr int w=previewWidth,h=previewHeight;
    auto& pixels=Preview(id);
    Gdiplus::Bitmap icon(w,h,4*w,PixelFormat32bppARGB,reinterpret_cast<BYTE*>(pixels.data()));
    g.DrawImage(&icon,bounds);
}
}
