#pragma once
#include "SuitInventoryPanel.h"
#include "GearMods.h"

namespace GearPanel {
using namespace Gdiplus;
using SuitPanel::Box;
using SuitPanel::Text;
using SuitPanel::white;
using SuitPanel::cyan;
using SuitPanel::sub;
using SuitPanel::quiet;
inline constexpr int close=-2,none=-1,powerBase=100;

// On small viewports the item shares the heading, and the selected part's
// description moves below the list so the rows remain easy to click.
struct Layout {
    int x,y,w,h,count=0,model;
    std::array<int,GearMods::count> parts{};
    bool compact;
    float width,height,top,step;
    Layout(int screenWidth,int screenHeight,int dpi,int item):model(item){
        for(int i=0;i<GearMods::count;++i)if(GearMods::Compatible(model,i))parts[count++]=i;
        compact=screenHeight<.94f*(226+62*count) || screenWidth<470;
        width=compact?418.f:472.f;
        top=compact?70.f:156.f;
        step=compact?42.f:62.f;
        height=top+std::max(1,count)*step+(compact?92.f:70.f);
        const float scale=std::min({std::max(1.f,dpi/96.f),.94f*screenHeight/height,.95f*screenWidth/width});
        w=std::max(1,int(std::round(width*scale)));
        h=std::max(1,int(std::round(height*scale)));
        x=int(.025f*screenWidth);
        y=(screenHeight-h)/2;
    }
    RectF Row(int index)const{return {16,top+step*index,width-32,step-(compact?4.f:6.f)};}
    RectF Power(int index)const{
        const auto row=Row(index);
        const float tall=compact?30.f:34.f;
        return {width-118,row.Y+(row.Height-tall)*.5f,90,tall};
    }
    bool HasPower(int part,GearMods::Set mask)const{
        return GearMods::Installed(mask,part) && GearMods::Switchable(model,part);
    }
    RectF Dismiss()const{return {width-128,14,112,36};}
    int Hit(double px,double py,GearMods::Set mask=0)const{
        const PointF p(float((px-x)*width/w),float((py-y)*height/h));
        if(Dismiss().Contains(p))return close;
        for(int row=0;row<count;++row)if(Row(row).Contains(p)){
            const int part=parts[row];
            if(HasPower(part,mask) && Power(row).Contains(p))return powerBase+part;
            return part;
        }
        return none;
    }
};

inline std::wstring Wide(const std::string& value){return {value.begin(),value.end()};}

inline void PowerSwitch(Graphics& g,const RectF& box,bool on,bool hot){
    const Color ink(5,29,39);
    const float cy=box.Y+box.Height*.5f,r=box.Height*.5f-5;
    Box(g,box,box.Height*.5f,on?cyan:Color(9,24,37),hot?white:on?cyan:Color(106,137,158));
    SolidBrush thumb(on?ink:hot?white:sub);
    const float cx=on?box.GetRight()-r-5:box.X+r+5;
    g.FillEllipse(&thumb,cx-r,cy-r,2*r,2*r);
    Text(g,on?L"On":L"Off",box.X+(on?2:box.Height),cy,box.Width-box.Height-2,16,
         on?ink:white,StringAlignmentCenter);
}

inline void Icon(Graphics& g,int part,float cy,bool enabled){
    const Color colors[]={cyan,Color(255,192,102),Color(192,153,255),Color(122,191,255),
        Color(162,193,223),cyan,Color(136,178,255),Color(192,153,255),white,Color(255,140,135),
        Color(121,132,143),Color(60,193,248),Color(238,85,176),Color(138,224,82),Color(230,177,70)};
    const Color color=enabled?colors[part%std::size(colors)]:quiet;
    const auto saved=g.Save();
    g.TranslateTransform(45,cy);
    SolidBrush light(color);
    Pen pen(color,1.8f);
    pen.SetLineJoin(LineJoinRound);
    if(part>=GearMods::skinFirst){
        g.FillEllipse(&light,-10,-10,20,20);
        g.DrawEllipse(&pen,-13,-13,26,26);
    }else if(part<2){
        const int rise=part==0?0:6;
        for(int d:{-1,1}){
            Point fin[]={{d*2,9},{d*5,-2},{d*14,-12+rise},{d*10,4}};
            g.FillPolygon(&light,fin,4);
        }
        if(part==1){
            Point crest[]={{0,-14},{4,-6},{0,3},{-4,-6}};
            g.FillPolygon(&light,crest,4);
        }
    }else if(part==2){
        g.DrawEllipse(&pen,-13,-11,26,9);
        g.DrawLine(&pen,-9,-1,-5,6);
        g.DrawLine(&pen,9,-1,5,6);
        g.FillEllipse(&light,-9,8,18,5);
    }else if(part==3){
        g.RotateTransform(-25);
        g.FillEllipse(&light,-9,-9,18,18);
        g.DrawEllipse(&pen,-16,-4,32,8);
        Pen shadow(Color(22,51,74),1.6f);
        g.DrawArc(&shadow,-16,-4,32,8,57,66);
    }else if(part==GearMods::rail){
        for(int i:{-1,0,1})g.DrawLine(&pen,-10,6*i,10,6*i);
    }else if(part==GearMods::dual){
        g.DrawEllipse(&pen,-13,-8,16,16);
        g.DrawEllipse(&pen,-3,-8,16,16);
    }else if(part==GearMods::reflex || part==GearMods::scope){
        g.DrawEllipse(&pen,-11,-11,22,22);
        if(part==GearMods::scope)g.DrawEllipse(&pen,-6,-6,12,12);
        g.DrawArc(&pen,-7,-7,14,14,200,50);
    }else{
        g.FillEllipse(&light,-5,-5,10,10);
        for(int i=0;i<8;++i){
            g.DrawLine(&pen,0,8,0,13);
            g.RotateTransform(45);
        }
    }
    g.Restore(saved);
}

inline std::wstring Detail(const Layout& panel,int part,GearMods::Set installed){
    const auto& item=GearMods::parts[part];
    for(int row=0;row<panel.count;++row){
        const int i=panel.parts[row];
        if(part==GearMods::rail && i!=part && GearMods::Installed(installed,part) &&
           GearMods::Installed(installed,i))return L"Returns all parts to pouch";
        if(i!=part && GearMods::parts[i].socket==item.socket && GearMods::Installed(installed,i))
            return L"Replaces "+Wide(GearMods::parts[i].name);
    }
    return Wide(item.description);
}

inline bool Render(const Layout& panel,int model,const GearMods::Bag& bag,GearMods::Set installed,
                   int selected,int hover,std::vector<unsigned char>& pixels){
    return SuitPanel::Render(panel.w,panel.h,pixels,[&](Graphics& g){
        const float w=panel.width,h=panel.height;
        const bool compact=panel.compact,held=PickupMesh::IsItem(model);
        const auto name=held?SuitPanel::Name(model):L"No item equipped";
        g.ScaleTransform(panel.w/w,panel.h/h);
        LinearGradientBrush bg(PointF(0,0),PointF(w,h),Color(247,17,37,53),Color(244,6,14,26));
        SuitPanel::Round(g,{1,1,w-2,h-2},17,bg,Color(94,126,152));
        Box(g,{27,1,59,2},1,cyan);
        const bool skins=model==GearMods::butterfly;
        Text(g,skins?L"Knife skins":L"Attachments",compact?80.f:21.f,compact?23.f:32.f,201,compact?23.f:27.f,white);
        const auto dismiss=panel.Dismiss();
        if(hover==close)Box(g,dismiss,7,Color(37,63,78));
        SuitPanel::Key(g,L"N / Esc",dismiss.X+4,32,hover==close,57);
        Text(g,L"Close",dismiss.X+67,32,43,15,hover==close?white:sub);
        if(compact){
            if(held)SuitPanel::Thumbnail(g,model,18,10,51);
            Text(g,name,81,48,200,16,cyan);
        }else{
            Box(g,{16,64,w-32,78},11,Color(18,48,58),Color(52,91,107));
            if(held)SuitPanel::Thumbnail(g,model,27,72,62);
            Text(g,L"IN HAND",104,89,164,12,cyan);
            Text(g,name,103,114,222,19,white);
            int fitted=0;
            for(int row=0;row<panel.count;++row)if(GearMods::Installed(installed,panel.parts[row]))++fitted;
            Text(g,std::to_wstring(fitted)+L" installed",328,103,111,16,cyan,StringAlignmentFar);
        }
        const bool missingRail=GearMods::Compatible(model,GearMods::rail) &&
            !GearMods::Installed(installed,GearMods::rail) && !bag.stock[GearMods::rail];
        if(!panel.count)Text(g,L"No compatible attachments",16,panel.top+18,w-32,16,sub,StringAlignmentCenter);
        for(int index=0;index<panel.count;++index){
            const int i=panel.parts[index];
            const bool fitted=GearMods::Installed(installed,i);
            const bool power=panel.HasPower(i,installed);
            const bool blocked=!fitted && i>GearMods::rail && missingRail;
            const bool enabled=!blocked && (skins || fitted || bag.stock[i]);
            const auto row=panel.Row(index);
            const float cy=row.Y+row.Height*.5f;
            const auto accent=enabled?cyan:sub;
            const auto bgColor=i==hover?Color(31,63,80):i==selected?Color(20,53,66):Color(18,33,48);
            Box(g,row,9,bgColor,i==selected?accent:i==hover?sub:Color(46,66,85));
            if(i==selected)Box(g,{row.X+1,cy-11,3,22},1,accent);
            Icon(g,i,cy,enabled);
            const auto quantity=std::to_wstring(bag.stock[i])+L" in pouch";
            const float span=power?panel.Power(index).X-178:(compact?132.f:237.f);
            Text(g,Wide(GearMods::parts[i].name),73,compact?cy:row.Y+17,
                 span,compact?16.f:18.f,enabled?white:sub);
            if(!compact)Text(g,Detail(panel,i,installed),73,row.Y+39,span,15,enabled?sub:quiet);
            if(power){
                const auto box=panel.Power(index);
                const float dy=compact?8.f:10.f,px=compact?13.f:14.f;
                Text(g,L"Installed",box.X-96,cy-dy,84,px,cyan,StringAlignmentCenter);
                Text(g,quantity,box.X-96,cy+dy,84,px,sub,StringAlignmentCenter);
                PowerSwitch(g,box,GearMods::Enabled(model,installed,i),hover==powerBase+i);
                continue;
            }
            const auto status=skins?(fitted?L"Selected":L"Select"):blocked?L"Rail needed":fitted?L"Installed":enabled?L"Install":L"Out of stock";
            const float sx=w-136,sy=compact?cy:row.Y+17;
            Box(g,{sx,sy-12,108,24},7,fitted?cyan:enabled?Color(26,77,86):Color(37,51,66));
            Text(g,status,sx+4,sy,100,14,fitted?Color(5,29,39):enabled?cyan:sub,StringAlignmentCenter);
            Text(g,skins?L"Skin":quantity,compact?207.f:sx,compact?cy:row.Y+41,
                 compact?68.f:108.f,14,bag.stock[i]?white:quiet,StringAlignmentCenter);
        }
        if(compact){
            const int focus=hover>=powerBase?hover-powerBase:hover>=0?hover:selected;
            if(GearMods::Compatible(model,focus))
                Text(g,Detail(panel,focus,installed),16,h-76,w-32,15,sub,StringAlignmentCenter);
        }
        Pen divider(Color(46,66,85));
        g.DrawLine(&divider,18.f,h-63,w-18,h-63);
        if(panel.HasPower(selected,installed)){
            Text(g,L"Scroll to select",20,h-44,106,15,sub);
            SuitPanel::Key(g,L"Enter",w*.34f,h-44,false,47);
            Text(g,L"Remove",w*.34f+54,h-44,64,15,white);
            SuitPanel::Key(g,L"Space",w-142,h-44,false,51);
            Text(g,L"On / off",w-83,h-44,62,15,white);
        }else{
            const auto hint=skins?L"Scroll to select    /    Enter or click to apply":
                L"Scroll to select    /    Enter or click to install or remove";
            Text(g,hint,16,h-44,w-32,15,white,StringAlignmentCenter);
        }
        Text(g,skins?L"All finishes unlocked":L"Press Tab and search #attachment to fill your pouch",16,h-21,w-32,14,sub,StringAlignmentCenter);
    });
}
}
