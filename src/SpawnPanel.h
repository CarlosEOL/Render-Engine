#pragma once
#include "SpawnCatalog.h"
#include "Multiplayer.h"
#include "SuitInventoryPanel.h"
#include "SpawnThumbnail.h"
#include "ChatPanel.h"

namespace SpawnPanel {
using namespace Gdiplus;
using SuitPanel::Box;
using SuitPanel::Text;
using SuitPanel::Round;
using SuitPanel::cyan;
using SuitPanel::white;
using SuitPanel::sub;
using SuitPanel::quiet;
using Catalog=SpawnCatalog;
inline const Color line(48,69,88),gold(255,197,105),ink(7,29,37);
inline constexpr const wchar_t* labels[]={L"All models",L"Spacecraft",L"Stations",L"Vehicles",L"Props",L"Equipment",L"Companions",L"Favorites"};
static_assert(std::size(labels)==Catalog::GroupCount);

// Tile hits are indices into the filtered list. Controls occupy a separate range.
enum Control { Nothing=-1, Close=-2, Clear=-3, Reset=-4, Maker=-5, Role=-6,
               Previous=-7, Next=-8, Search=-9, GroupBase=-10 };
inline constexpr int GroupHit(int group){return GroupBase-group;}
inline constexpr int StarBase=-100;
inline constexpr int StarHit(int index){return StarBase-index;}
struct Layout {
    int columns,rows,x,y,w,h;
    float width,height;
    Layout(int availableW,int availableH,int dpi){
        const float scale=std::min({std::max(1.f,dpi/96.f),.95f*availableW/820,.92f*availableH/490});
        columns=std::clamp(int((.95f*availableW/scale-220)/200),3,5);
        rows=std::clamp(int((.92f*availableH/scale-222)/134),2,4);
        width=220.f+200*columns;height=222.f+134*rows;
        w=int(std::round(width*scale));h=int(std::round(height*scale));
        x=(availableW-w)/2;y=(availableH-h)/2;
    }
    RectF Tile(int slot)const{return {202.f+200*(slot%columns),128.f+134*(slot/columns),190,124};}
    RectF Category(int i)const{return {13,126.f+(rows==2?33.f:40.f)*i,161,rows==2?32.f:38.f};}
    RectF Button(int action)const{
        switch(action){
        case Close:return {width-56,19,34,34};
        case Clear:return {width-112,19,36,34};
        case Reset:return {width-97,84,69,32};
        case Maker:return {202,84,178,32};
        case Role:return {390,84,161,32};
        case Previous:return {width-183,84,32,32};
        case Next:return {width-145,84,32,32};
        case Search:{
            const float left=std::max(265.f,width-594);
            return {left,16,width-left-74,40};
        }
        default:return {};
        }
    }
    int Hit(double mouseX,double mouseY,const Catalog& catalog)const{
        if(w<1 || h<1)return Nothing;
        const PointF p(float((mouseX-x)*width/w),float((mouseY-y)*height/h));
        for(int i=0;i<Catalog::GroupCount;++i)if(Category(i).Contains(p))return GroupHit(i);
        for(int action=Close;action>=Search;--action){
            if(action==Clear && catalog.query.empty())continue;
            if(Button(action).Contains(p))return action;
        }
        const int first=catalog.topRow*columns;
        for(int i=0;i<columns*rows && first+i<int(catalog.hits.size());++i){
            const auto tile=Tile(i);
            if(tile.Contains(p))
                return p.X>=tile.GetRight()-32 && p.Y<tile.Y+32?StarHit(first+i):first+i;
        }
        return Nothing;
    }
};

using ChatPanel::Wide;
inline void Icon(Graphics& g,int group,float x,float y,Color color,bool filled=false){
    const auto state=g.Save();
    g.TranslateTransform(x,y);
    Pen pen(color,1.65f);
    pen.SetLineJoin(LineJoinRound);
    if(group==Catalog::All){
        for(int i=0;i<4;++i)g.DrawRectangle(&pen,2+10*(i%2),2+10*(i/2),6,6);
    }else if(group==Catalog::Ships){
        const Point p[]={{10,1},{19,17},{10,13},{1,17}};
        g.DrawPolygon(&pen,p,4);g.DrawLine(&pen,10,13,10,7);
    }else if(group==Catalog::Stations){
        g.DrawEllipse(&pen,3,3,14,14);g.DrawEllipse(&pen,7,7,6,6);
        g.DrawLine(&pen,1,10,7,10);g.DrawLine(&pen,13,10,19,10);
        g.DrawLine(&pen,10,1,10,7);g.DrawLine(&pen,10,13,10,19);
    }else if(group==Catalog::Vehicles){
        const Point p[]={{1,13},{1,9},{5,8},{8,4},{14,4},{17,9},{19,10},{19,13}};
        g.DrawLines(&pen,p,8);g.DrawLine(&pen,7,14,13,14);
        g.DrawEllipse(&pen,2,12,5,5);g.DrawEllipse(&pen,13,12,5,5);
    }else if(group==Catalog::Props){
        const Point p[]={{10,1},{18,5},{18,15},{10,19},{2,15},{2,5}};
        g.DrawPolygon(&pen,p,6);g.DrawLine(&pen,2,5,10,9);
        g.DrawLine(&pen,10,9,18,5);g.DrawLine(&pen,10,9,10,19);
    }else if(group==Catalog::Gear){
        g.DrawRectangle(&pen,2,6,16,11);g.DrawRectangle(&pen,7,3,6,3);
        g.DrawLine(&pen,2,10,18,10);g.DrawLine(&pen,10,10,10,13);
    }else if(group==Catalog::Companions){
        g.DrawEllipse(&pen,3,2,7,7);g.DrawEllipse(&pen,13,7,5,5);
        g.DrawArc(&pen,1,11,11,12,180,180);g.DrawArc(&pen,12,14,7,7,180,180);
    }else{
        const Point p[]={{10,1},{13,7},{19,8},{14,12},{16,19},{10,15},{4,19},{6,12},{1,8},{7,7}};
        if(filled){SolidBrush brush(color);g.FillPolygon(&brush,p,10);}
        else g.DrawPolygon(&pen,p,10);
    }
    g.Restore(state);
}

inline void Paint(Graphics& g,const Layout& l,const Catalog& catalog,int hot,int pressed,
                  int ground,int space,int stations,bool held){
    const float w=l.width,h=l.height;
    const int n=int(catalog.hits.size()),first=catalog.topRow*l.columns;
    const int end=std::min(n,first+l.columns*l.rows);
    const int selected=hot>=0 && hot<n?hot:catalog.cursor;
    g.ScaleTransform(l.w/w,l.h/h);
    LinearGradientBrush bg(PointF(0,0),PointF(w,h),Color(235,16,32,48),Color(229,6,13,25));
    Round(g,{1,1,w-2,h-2},18,bg,Color(86,117,140));
    Pen divider(line,1);
    g.DrawLine(&divider,1.f,72.f,w-1,72.f);
    g.DrawLine(&divider,187.f,73.f,187.f,h-95);
    g.DrawLine(&divider,1.f,h-95,w-1,h-95);
    Box(g,{21,17,38,38},10,Color(21,68,79));
    Icon(g,Catalog::Props,30,26,cyan);
    Text(g,L"Spawn menu",72,35,184,26,white);
    const auto search=l.Button(Search);
    const float searchX=search.X;
    Box(g,search,10,Color(6,17,30),hot==Search || !held?cyan:line);
    Pen lens(sub,1.8f);
    g.DrawEllipse(&lens,searchX+15,28.f,12.f,12.f);
    g.DrawLine(&lens,searchX+25,38.f,searchX+31,44.f);
    Text(g,catalog.query.empty()?L"Click or type to search models, makers or #tags":Wide(catalog.query)+L"|",
         searchX+43,35,w-searchX-165,16,catalog.query.empty()?quiet:white,StringAlignmentNear,false);
    const auto button=[&](int id,bool enabled=true){
        auto rect=l.Button(id);
        const bool hover=enabled && hot==id;
        Box(g,rect,8,hover?Color(28,66,81):Color(21,37,54),hover?cyan:line);
        return rect;
    };
    for(int id:{Close,Clear}){
        if(id==Clear && catalog.query.empty())continue;
        const auto r=l.Button(id);
        if(id==Close || hot==id)button(id);
        Pen cross(hot==id?white:sub,1.7f);
        const float x=r.X+r.Width*.5f;
        g.DrawLine(&cross,x-5,31.f,x+5,41.f);g.DrawLine(&cross,x-5,41.f,x+5,31.f);
    }
    Text(g,L"COLLECTIONS",24,100,150,12,quiet);
    for(int i=0;i<Catalog::GroupCount;++i){
        const RectF r=l.Category(i);
        const bool on=i==catalog.group,hover=hot==GroupHit(i);
        if(on || hover)Box(g,r,8,on?Color(20,66,77):Color(27,47,65));
        const auto color=on?cyan:hover?white:sub;
        Icon(g,i,r.X+10,r.Y+9,color);
        Text(g,labels[i],r.X+40,r.Y+18,94,15,color);
        const auto count=std::count_if(catalog.entries.begin(),catalog.entries.end(),[i,&catalog](const auto& e){
            return catalog.Includes(e,Catalog::Group(i));
        });
        Text(g,std::to_wstring(count),r.X+130,r.Y+19,20,13,on?cyan:quiet,StringAlignmentFar);
    }
    if(l.rows>=3){
        const auto count=[&](const wchar_t* name,int used,unsigned limit,float y){
            Text(g,name,24,y,99,12,quiet);
            Text(g,std::to_wstring(used)+L" / "+std::to_wstring(limit),114,y,49,13,
                 used>=int(limit)?white:cyan,StringAlignmentFar);
        };
        count(L"GROUND SHIPS",ground,Multiplayer::GroundShipLimit,h-158);
        count(L"SPACE SHIPS",space,Multiplayer::SpaceShipLimit,h-137);
        count(L"STATION PARTS",stations,Multiplayer::StationLimit,h-116);
    }
    for(int id:{Maker,Role}){
        const auto r=button(id);
        const auto& value=id==Maker?catalog.maker:catalog.role;
        Text(g,value.empty()?(id==Maker?L"All makers":L"All classes"):Wide(value),
             r.X+13,99,r.Width-43,14,value.empty()?sub:cyan);
        Pen p(sub,1.4f);
        const auto x=r.X+r.Width-18;
        g.DrawLine(&p,x-3,96.f,x+1,100.f);g.DrawLine(&p,x+1,100.f,x-3,104.f);
    }
    Text(g,n?std::to_wstring(first+1)+L"\u2013"+std::to_wstring(end)+L" of "+std::to_wstring(n):L"0 results",
         558,100,w-752,14,sub,StringAlignmentFar);
    for(int id:{Previous,Next}){
        const bool enabled=id==Previous?first>0:end<n;
        const auto r=button(id,enabled);
        Pen arrow(enabled?white:Color(64,84,103),1.8f);
        const float x=r.X+16,d=id==Previous?1.f:-1.f;
        g.DrawLine(&arrow,x-5,100+2*d,x,100-3*d);g.DrawLine(&arrow,x,100-3*d,x+5,100+2*d);
    }
    const auto reset=button(Reset);
    Text(g,L"Reset",reset.X,99,reset.Width,14,sub,StringAlignmentCenter);
    for(int i=first;i<end;++i){
        const auto& item=catalog.entries[catalog.hits[i]];
        const RectF r=l.Tile(i-first);
        const bool active=i==selected;
        LinearGradientBrush tile(PointF(r.X,r.Y),PointF(r.X,r.Y+r.Height),
            active?Color(31,79,93):Color(31,50,70),active?Color(14,48,61):Color(15,28,43));
        Round(g,r,10,tile,i==pressed?white:active?cyan:line);
        const float offset=i==pressed?2.f:0.f;
        Thumbnail(g,item.id,{r.X+10,r.Y+6+offset,r.Width-20,72});
        const bool star=hot==StarHit(i);
        if(item.favorite || star || active)Box(g,{r.GetRight()-29,r.Y+4,25,25},7,Color(210,9,25,38));
        Icon(g,Catalog::Favorites,r.GetRight()-27,r.Y+6,item.favorite || star?gold:active?white:quiet,item.favorite);
        Text(g,Wide(item.name),r.X+12,r.Y+89,r.Width-24,15.5f,white);
        Text(g,Wide(item.role),r.X+12,r.Y+109,r.Width-24,13,active?cyan:sub,StringAlignmentNear,false);
    }
    if(n){
        const auto& item=catalog.entries[catalog.hits[selected]];
        Text(g,Wide(item.name)+(item.maker.empty()?L"":L"  /  "+Wide(item.maker)),24,h-70,w-48,17,white);
        auto info=Wide(item.info.empty()?item.role:item.info);
        if(PickupMesh::Wardrobe::Supports(item.id))info+=L"   N   Attachments";
        Text(g,info,24,h-46,w-48,14,sub,StringAlignmentNear,false);
    }else{
        const bool empty=catalog.group==Catalog::Favorites && catalog.query.empty() &&
            catalog.maker.empty() && catalog.role.empty();
        const float cy=(h+32)*.5f;
        Text(g,empty?L"No favorites yet":L"No matching models",190,cy-13,w-190,23,white,StringAlignmentCenter);
        Text(g,empty?L"Click the star on a model to save it here.":L"Try a different search or reset the filters.",
             190,cy+18,w-190,16,sub,StringAlignmentCenter);
    }
    const int id=n?catalog.entries[catalog.hits[selected]].id:Catalog::None;
    Text(g,GearMods::FromCatalog(id)>=0?L"Click, right-click or press Enter to add to inventory     /     Star to save":
           Catalog::IsBaby(id)?L"Click or press Enter to adopt     /     Star to save     /     Scroll to browse":
           L"Click to spawn     /     Right-click to place     /     Star to save     /     Scroll to browse",
         24,h-19,w-230,13,quiet);
    Text(g,held?L"Release Tab to close":L"Tab or Esc to close",w-203,h-19,175,13,cyan,StringAlignmentFar);
}
}
