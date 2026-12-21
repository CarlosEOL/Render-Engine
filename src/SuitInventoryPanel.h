#pragma once
#include <memory>
#include <string>
#include <vector>
#include <objidl.h>
using std::min;
using std::max;
#include <gdiplus.h>
#pragma comment(lib,"gdiplus.lib")
#include "SurfaceFleet.h"
#include "ExplorerInteraction.h"
#include "InteractionList.h"

// All coordinates are in panel units. Hit testing and rendering share the
// same layout, even when the scene is rendered below the window resolution.
namespace SuitPanel {
using namespace Gdiplus;
constexpr int width=456,height=558;
constexpr int hand=SuitBackpack::hand,interact=SuitBackpack::end,stow=interact+1,close=interact+2,consume=interact+3;
constexpr int outside=-2,none=-1;
using Items=std::array<int,SuitBackpack::end>;
inline RectF Slot(int i){
    if(SuitBackpack::Pocket(i))return {22.f+52*(i-SuitBackpack::first),445,48,53};
    return {22.f+211*(i%2),187.f+75*(i/2),201,68};
}
inline const RectF grip(22,74,412,70),use(327,91,96,36),serve(245,91,77,36),
                   pack(159,513,133,34),dismiss(349,513,85,34);
struct Layout {
    int w,h,x,y;
    Layout(int screenW,int screenH,int dpi){
        const float scale=std::min({dpi/96.f,.90f*screenH/height,.94f*screenW/width,
                                    std::max(.86f,.39f*screenW/width)});
        w=std::max(1,int(std::round(width*scale)));
        h=std::max(1,int(std::round(height*scale)));
        x=int(.025f*screenW);y=(screenH-h)/2;
    }
    int Hit(double px,double py,int held=-1)const{
        const PointF p(float((px-x)*width/w),float((py-y)*height/h));
        if(!RectF(0,0,width,height).Contains(p))return outside;
        if(use.Contains(p))return interact;
        if(serve.Contains(p) && (PickupMesh::Provision(held) || PickupMesh::Catalogue(held)))return consume;
        if(grip.Contains(p))return hand;
        for(int i=0;i<SuitBackpack::end;++i)if(i!=hand && Slot(i).Contains(p))return i;
        return pack.Contains(p) && !SharedProp::IsId(held)?stow:dismiss.Contains(p)?close:none;
    }
};

inline std::wstring Name(int model){
    if(const auto* prop=Fleet::Shared(model)){
        const auto& label=prop->name;
        std::wstring result(label.size(),L'\0');
        result.resize(MultiByteToWideChar(CP_UTF8,0,label.data(),int(label.size()),result.data(),int(result.size())));
        return result;
    }
    if(!Fleet::Known(model))return L"Unavailable";
    const std::string label=Fleet::Get(model).label;
    return {label.begin(),label.end()};
}
inline int Grams(int model){
    if(Fleet::Shared(model))return int(std::lround(Fleet::SharedMassKg(model)*1000));
    if(!PickupMesh::IsItem(model))return 0;
    return int(std::lround(PickupMesh::massKg[model-PickupMesh::first]*1000));
}
inline std::wstring Mass(int grams){
    if(grams<1000)return std::to_wstring(grams)+L" g";
    wchar_t value[24];
    swprintf_s(value,L"%.2f kg",grams*.001);
    return value;
}

// Draw each thumbnail just once from the model's real triangles. A small
// orthographic depth buffer avoids a second scene pass or any GPU readback.
inline void Rasterize(std::vector<ARGB>& pixels,std::vector<AstronautMesh::Vertex>& mesh,
                      const glm::mat3& view,int w,int h,bool vertexColors=false){
    using V=glm::vec3;
    pixels.assign(w*h,0);
    std::vector<float> depth(w*h,-1e6f);
    V low(1e6f),high(-1e6f);
    for(auto& v:mesh){
        v.position=view*v.position;
        low=glm::min(v.position,low);high=glm::max(v.position,high);
    }
    const float scale=std::min((w-4)/(high.x-low.x),(h-4)/(high.y-low.y));
    for(auto& v:mesh)v.position=(v.position-(high+low)*.5f)*scale+V(w/2,h/2,0);
    const auto light=glm::normalize(V(-.5f,-.8f,.65f));
    for(size_t i=0;i+2<mesh.size();i+=3){
        const auto& v=mesh[i];
        const V a=v.position,b=mesh[i+1].position,c=mesh[i+2].position;
        const auto u=b-a,t=c-a;
        const float det=u.x*t.y-u.y*t.x;
        if(std::abs(det)<.0001f)continue;
        const float shade=v.material==float(AstronautMesh::Lamp)?2.f:.45f+.83f*std::max(0.f,glm::dot(view*v.normal,light));
        const auto color=[&](V tint){
            const auto rgb=glm::ivec3(255.f*glm::sqrt(glm::clamp(tint*shade,0.f,1.f)));
            return Color(255,BYTE(rgb.r),BYTE(rgb.g),BYTE(rgb.b)).GetValue();
        };
        const ARGB ink=color(v.color);
        const bool gradient=vertexColors && (v.color!=mesh[i+1].color || v.color!=mesh[i+2].color);
        const auto lo=glm::ivec2(glm::min(a,glm::min(b,c))),hi=glm::ivec2(glm::max(a,glm::max(b,c)));
        for(int row=lo.y;row<=hi.y;++row)for(int col=lo.x;col<=hi.x;++col){
            const float dx=col+.5f-a.x,dy=row+.5f-a.y;
            const float s=(dx*t.y-dy*t.x)/det,r=(dy*u.x-dx*u.y)/det;
            if(s<0 || r<0 || s+r>1)continue;
            const float z=a.z+u.z*s+t.z*r;
            const int p=row*w+col;
            if(z>depth[p]){
                pixels[p]=gradient?color((1-s-r)*v.color+s*mesh[i+1].color+r*mesh[i+2].color):ink;
                depth[p]=z;
            }
        }
    }
}
inline constexpr int itemPixels=144;
inline std::vector<ARGB>& ItemPreview(int model){
    using V=glm::vec3;
    // Reconnecting can reuse a catalog slot. Cache the pixels without
    // keeping the previous session's model alive.
    if(Fleet::Shared(model)){
        struct Preview {std::weak_ptr<const SharedProp::Model> source;std::vector<ARGB> pixels;};
        static std::array<Preview,SharedProp::limit> previews;
        const auto index=model-SharedProp::first;
        const auto& asset=Fleet::shared[index];
        auto& icon=previews[index];
        if(icon.source.lock()!=asset){
            std::vector<AstronautMesh::Vertex> mesh;
            mesh.reserve(asset->vertices.size());
            Fleet::Builder builder{mesh,true};
            SharedProp::Append(builder,*asset);
            const auto front=glm::normalize(V(.55f,.36f,1));
            const auto right=glm::normalize(glm::cross(V(0,1,0),front));
            const auto view=glm::transpose(glm::mat3(right,glm::cross(right,front),front));
            Rasterize(icon.pixels,mesh,view,itemPixels,itemPixels,true);
            icon.source=asset;
        }
        return icon.pixels;
    }
    if(!PickupMesh::IsItem(model)){
        static std::vector<ARGB> missing(itemPixels*itemPixels,0);
        return missing;
    }
    static std::array<std::vector<ARGB>,int(PickupMesh::Kind::Count)> cache;
    auto& pixels=cache[model-PickupMesh::first];
    if(pixels.empty()){
        std::vector<AstronautMesh::Vertex> mesh;
        Fleet::Builder builder{mesh,true};
        Fleet::Get(model).generate(builder);
        const auto kind=PickupMesh::Kind(model-PickupMesh::first);
        const bool sideways=PickupMesh::mount(kind).onSide;
        const bool card=kind<=PickupMesh::Kind::Command;
        const auto front=glm::normalize(sideways?V(.18f,1,-.26f):card?V(-.12f,1,-.45f):V(.43f,.55f,-1));
        const auto right=glm::normalize(glm::cross(sideways?V(-1,0,.42f):card?V(.2f,0,1):V(0,1,0),front));
        const auto view=glm::transpose(glm::mat3(right,glm::cross(right,front),front));
        Rasterize(pixels,mesh,view,itemPixels,itemPixels);
    }
    return pixels;
}
inline void Thumbnail(Graphics& g,int model,float x,float y,float size){
    constexpr int n=itemPixels;
    auto& pixels=ItemPreview(model);
    Bitmap icon(n,n,4*n,PixelFormat32bppARGB,reinterpret_cast<BYTE*>(pixels.data()));
    g.DrawImage(&icon,RectF(x,y,size,size));
}

const Color cyan(105,241,224),white(241,248,255),sub(171,193,211),quiet(134,160,183);
inline void Round(Graphics& g,RectF box,float r,Brush& fill,Color edge=Color(0,0,0,0)){
    GraphicsPath path;
    const float x=box.X,y=box.Y,d=r*2,w=box.Width-d,h=box.Height-d;
    path.AddArc(x,y,d,d,180,90);path.AddArc(x+w,y,d,d,270,90);
    path.AddArc(x+w,y+h,d,d,0,90);path.AddArc(x,y+h,d,d,90,90);path.CloseFigure();
    g.FillPath(&fill,&path);
    if(edge.GetAlpha()){Pen pen(edge,1);g.DrawPath(&pen,&path);}
}
inline void Box(Graphics& g,RectF rect,float r,Color color,Color edge=Color(0,0,0,0)){
    SolidBrush fill(color);Round(g,rect,r,fill,edge);
}
inline void Text(Graphics& g,const std::wstring& str,float x,float y,float span,float px,Color color,
                 StringAlignment align=StringAlignmentNear,bool heavy=true){
    auto font=UiFont::Face(px,heavy);
    StringFormat format(StringFormat::GenericTypographic());
    format.SetFormatFlags(StringFormatFlagsNoWrap);
    format.SetLineAlignment(StringAlignmentCenter);
    format.SetAlignment(align);
    SolidBrush brush(color);
    RectF bounds;
    g.MeasureString(str.c_str(),-1,&font,PointF(0,0),&format,&bounds);
    const auto state=g.Save();
    g.TranslateTransform(x,y);
    const float fit=std::min(1.f,span/std::max(1.f,bounds.Width));
    g.ScaleTransform(fit,fit);
    g.DrawString(str.c_str(),-1,&font,RectF(0,-px,span/fit,2*px),&format,&brush);
    g.Restore(state);
}
inline void Key(Graphics& g,const std::wstring& key,float x,float cy,bool hot=false,float w=24){
    Box(g,{x,cy-11,w,22},5,hot?cyan:Color(29,46,64),hot?cyan:Color(63,85,105));
    Text(g,key,x,cy-.5f,w,13,hot?Color(5,29,39):white,StringAlignmentCenter);
}
inline void Helmet(Graphics& g){
    Pen p(cyan,1.9f);
    p.SetLineJoin(LineJoinRound);
    g.DrawArc(&p,26,24,32,34,181,178);
    Box(g,{23,39,5,12},2,Color(25,69,83),cyan);
    Box(g,{56,39,5,12},2,Color(25,69,83),cyan);
    Box(g,{28,34,28,19},8,Color(26,75,86),cyan);
    g.DrawLine(&p,33,42,37,38);g.DrawLine(&p,38,43,41,40);
    g.DrawLine(&p,28,50,33,57);g.DrawLine(&p,56,50,51,57);g.DrawLine(&p,33,57,51,57);
}
// Empty mounts carry a silhouette of their location on the suit.
inline void Outline(Graphics& g,int index,float x,float y){
    auto state=g.Save();
    g.TranslateTransform(x,y);
    if(index>=2 && index%2){g.TranslateTransform(40,0);g.ScaleTransform(-1,1);}
    Pen p(quiet,1.55f);
    p.SetLineJoin(LineJoinRound);
    if(index==hand){
        Point points[]={{9,22},{9,11},{12,9},{15,11},{15,6},{18,4},{21,6},{21,4},{24,3},{27,5},
            {27,8},{30,7},{33,9},{33,25},{29,35},{15,35},{4,21},{5,18},{8,18},{13,23}};
        g.DrawLines(&p,points,int(std::size(points)));
        g.DrawLine(&p,15,11,15,18);g.DrawLine(&p,21,6,21,17);g.DrawLine(&p,27,8,27,18);
        g.DrawLine(&p,13,31,30,31);
    }else if(index==0){
        Point vest[]={{4,16},{8,7},{14,4},{17,9},{23,9},{26,4},{32,7},{36,16},{32,19},{31,34},{9,34},{8,19}};
        g.DrawPolygon(&p,vest,int(std::size(vest)));
        g.DrawRectangle(&p,13,15,14,9);g.DrawLine(&p,9,29,31,29);
    }else if(index==1){
        g.DrawRectangle(&p,15,3,10,4);
        g.DrawRectangle(&p,5,14,30,15);
        Box(g,{9,7,22,28},4,Color(19,31,47),quiet);
        for(int j=13;j<20;j+=4)g.DrawLine(&p,14,j,26,j);
        g.DrawRectangle(&p,13,23,14,8);
    }else if(index<=3){
        g.DrawLine(&p,5,10,34,10);g.DrawLine(&p,5,17,34,17);
        Box(g,{7,8,20,23},4,Color(19,31,47),quiet);
        g.DrawLine(&p,7,17,27,17);g.DrawLine(&p,17,15,17,21);
        g.DrawLine(&p,30,10,30,17);
    }else{
        g.DrawLine(&p,13,5,16,36);g.DrawLine(&p,32,5,28,36);
        g.DrawLine(&p,24,13,31,13);g.DrawLine(&p,24,26,29,26);
        Box(g,{8,9,15,21},3,Color(19,31,47),quiet);
        g.DrawLine(&p,8,16,23,16);g.DrawLine(&p,15,15,15,19);
    }
    g.Restore(state);
}

inline void Paint(Graphics& g,const Items& items,int hot,int drag){
    const int held=items[hand],moving=drag>=0?items[drag]:held;
    int grams=0,count=0,stored=0;
    for(int i=0;i<SuitBackpack::end;++i)if(items[i]>=0){
        grams+=Grams(items[i]);
        count+=i<hand;
        stored+=SuitBackpack::Pocket(i);
    }
    LinearGradientBrush bg(Point(0,0),Point(width,height),Color(247,17,37,53),Color(244,6,14,26));
    Round(g,{1,1,width-2,height-2},19,bg,Color(94,126,152));
    Box(g,{27,1,59,2},1,cyan);
    Helmet(g);
    Text(g,L"Suit inventory",77,39,216,27,white);
    Text(g,L"GEAR MASS",314,28,119,10.8f,sub,StringAlignmentFar);
    Text(g,Mass(grams),300,48,133,17,cyan,StringAlignmentFar);
    const bool ready=held>=0;
    const bool custom=SharedProp::IsId(held);
    const bool canTake=!custom && drag>=0 && drag!=hand;
    Box(g,grip,11,ready || canTake?Color(18,48,58):Color(23,37,54),
        hot==hand || canTake?cyan:Color(52,75,94));
    if(ready)Thumbnail(g,held,33,87,52);
    else Outline(g,hand,38,93);
    Text(g,L"IN HAND",98,101,206,11.5f,ready?cyan:sub);
    const bool usable=PickupMesh::Provision(held) || PickupMesh::Catalogue(held);
    Text(g,ready?Name(held):L"Empty",98,122,usable?142.f:218.f,17,white);
    if(usable){
        Box(g,serve,7,hot==consume?Color(24,101,97):Color(21,69,76));
        Text(g,PickupMesh::Catalogue(held)?L"Read":PickupMesh::Medicine(held)?L"Use":PickupMesh::Drink(held)?L"Drink":L"Eat",245,109,77,15,cyan,StringAlignmentCenter);
    }
    if(hot==interact)Box(g,use,7,Color(37,63,78));
    Key(g,L"E",334,113,hot==interact);
    Text(g,ready?L"Drop":L"Pick up",366,112,55,14,white);
    Text(g,L"SUIT MOUNTS",23,165,174,12,sub);
    for(int j=0;j<hand;++j)
        Box(g,{267.f+20*j,164,16,4},2,j<count?cyan:Color(50,71,91));
    Text(g,std::to_wstring(count)+L" / 6",390,165,43,14,white,StringAlignmentFar);
    Text(g,L"BACKPACK",23,425,90,12,sub);
    if(SuitBackpack::Pocket(hot) && items[hot]>=0)
        Text(g,Name(items[hot])+L"   "+Mass(Grams(items[hot])),114,425,264,14,cyan);
    else Text(g,L"Click or drag to store and retrieve",114,425,264,13,quiet);
    Text(g,std::to_wstring(stored)+L" / "+std::to_wstring(SuitBackpack::count),383,425,50,14,white,StringAlignmentFar);
    for(int i=0;i<SuitBackpack::end;++i){
        if(i==hand)continue;
        const RectF cell=Slot(i);
        const float x=cell.X,y=cell.Y;
        const int model=items[i];
        const bool filled=model>=0,target=moving>=0 && i!=drag && SuitBackpack::Accepts(i,moving) &&
            (drag<0 || drag==hand || SuitBackpack::Accepts(drag,model));
        const bool hover=i==hot && (moving<0?filled:target);
        const Color base=hover?Color(21,66,78):target?Color(15,48,60):filled?Color(20,41,56):Color(18,29,44);
        const Color border=hover?white:target?cyan:filled?Color(58,105,121):Color(44,60,79);
        Box(g,cell,11,base,border);
        if(SuitBackpack::Pocket(i)){
            if(filled)Thumbnail(g,model,x+3,y+5,42);
            else Text(g,L"+",x,y+25,48,23,target?cyan:quiet,StringAlignmentCenter);
            continue;
        }
        const auto label=std::string(SuitInventory::labels[i]);
        Text(g,{label.begin(),label.end()},x+61,y+14,98,12,filled || target?cyan:sub);
        Key(g,std::to_wstring(i+1),x+cell.Width-36,y+16,hover || target);
        if(filled){
            Thumbnail(g,model,x+7,y+10,47);
            Text(g,Name(model),x+61,y+35,cell.Width-70,15,white);
            Text(g,target?L"Swap":Mass(Grams(model)),x+61,y+53,119,12,sub);
        }else{
            Outline(g,i,x+10,y+14);
            Text(g,target?L"Store here":L"Empty",x+61,y+41,116,15,target?cyan:quiet);
        }
    }
    Pen divider(Color(40,59,76));
    g.DrawLine(&divider,22,513,434,513);
    Key(g,L"1\u20136",22,534,false,39);
    Text(g,L"Use slot",70,533,85,14,sub);
    if(custom)Text(g,L"Hand carry only",179,533,139,14,sub);
    else{
        Key(g,L"Q",179,534,hot==stow);
        Text(g,L"Auto-stow",211,533,92,14,hot==stow?white:sub);
    }
    Key(g,L"I",362,534,hot==close);
    Text(g,L"Close",394,533,41,14,hot==close?white:sub);
}

// The interaction list follows the projected pickup. Keep the clear side
// facing the reticle so the player can still see what they're choosing.
struct Menu {
    using Action=ExplorerInteraction::Action;
    struct Row {Action action;const wchar_t* label;bool enabled;};
    std::array<Row,5> rows{};
    int count=0,hot=-1,model;
    bool held,space;
    InteractionList::Layout layout;
    Menu(int id,bool carrying,bool room,glm::vec2 anchor,glm::vec2 screen,glm::vec2 cursor,int dpi):
        model(id),held(carrying),space(room){
        if(!Fleet::Portable(id))return;
        const bool stowable=PickupMesh::IsItem(id);
        if(!held)rows[count++]={Action::GrabItem,L"Pick up",true};
        if(PickupMesh::Catalogue(id))rows[count++]={Action::ReadCatalogue,L"Read catalogue",true};
        if(PickupMesh::Provision(id))rows[count++]={Action::ConsumeItem,PickupMesh::Medicine(id)?L"Use medicine":PickupMesh::Drink(id)?L"Drink":L"Eat",true};
        if(stowable)rows[count++]={Action::StowItem,space?L"Stow":L"No space",space};
        if(held){
            rows[count++]={Action::PlaceItem,L"Place",true};
            rows[count++]={Action::DropItem,L"Drop",true};
        }
        if(stowable)rows[count++]={Action::ItemInventory,L"Suit inventory",true};
        const auto point=screen*(anchor.x<0?glm::vec2(.5f):anchor);
        layout=InteractionList::Layout(count,point,screen,dpi,true);
        hot=layout.Hit(cursor);
    }
    Action Hit()const{return hot>=0 && rows[hot].enabled?rows[hot].action:Action::None;}
    void PaintMenu(Graphics& g)const{
        if(!count)return;
        layout.Caption(g,Name(model)+L"   \u00b7   "+Mass(Grams(model)));
        for(int i=0;i<count;++i){
            const auto& row=rows[i];
            layout.Paint(g,i,row.label,hot==i,row.enabled);
        }
    }
};

inline bool DrawingReady(){return UiFont::DrawingReady();}
template<class PaintView>
inline bool Render(int w,int h,std::vector<unsigned char>& pixels,PaintView paintView){
    if(!DrawingReady())return false;
    pixels.assign(size_t(w)*h*4,0);
    Bitmap bitmap(w,h,4*w,PixelFormat32bppARGB,pixels.data());
    if(bitmap.GetLastStatus()!=Ok)return false;
    {
        Graphics g(&bitmap);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        paintView(g);
        g.Flush(FlushIntentionSync);
    }
    // GDI+ uses BGRA in memory. The shared GL and DX12 overlay expects RGBA.
    for(size_t i=0;i<pixels.size();i+=4)std::swap(pixels[i],pixels[i+2]);
    return true;
}
}
