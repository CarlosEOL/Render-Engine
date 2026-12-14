#pragma once
#include "SuitInventoryPanel.h"
#include "SharedProp.h"
#include "ChatPanel.h"
#include <functional>

namespace PropPanel {
using namespace Gdiplus;
using SuitPanel::Box;
using SuitPanel::Text;
using SuitPanel::white;
using SuitPanel::cyan;
using SuitPanel::sub;
inline constexpr int cancel=-2,none=-1,confirm=0,handling=1,animation=2,size=3,viewer=4;

struct Layout {
    int x,y,w,h;
    float width,height,pad;
    bool stacked,compact;
    RectF preview,hint,back;
    std::array<RectF,5> buttons;

    Layout(int screenWidth,int screenHeight,int dpi){
        stacked=screenHeight>screenWidth || (screenWidth<550 && screenHeight>=440);
        compact=stacked || screenWidth<690 || screenHeight<450;
        width=stacked?412.f:compact?584.f:736.f;
        height=stacked?608.f:compact?342.f:476.f;
        pad=compact?15.f:23.f;
        const float scale=std::min({std::max(1.f,dpi/96.f),.95f*screenWidth/width,.95f*screenHeight/height});
        w=std::max(1,int(std::round(width*scale)));
        h=std::max(1,int(std::round(height*scale)));
        x=(screenWidth-w)/2;y=(screenHeight-h)/2;
        const float top=compact?52.f:68.f,bottom=height-(compact?96.f:119.f);
        preview={pad,top,stacked?width-2*pad:compact?272.f:350.f,stacked?230.f:bottom-top};
        const float left=stacked?pad:preview.GetRight()+pad;
        hint={left,stacked?preview.GetBottom()+5:top,width-left-pad,compact?28.f:35.f};
        const float gap=compact?7.f:10.f;
        const float step=(bottom-hint.GetBottom()+gap)/3;
        for(int i=0;i<3;++i)buttons[handling+i]={left,hint.GetBottom()+i*step,hint.Width,step-gap};
        const float actionY=height-(compact?56.f:68.f),actionH=compact?41.f:46.f;
        const float primary=stacked?135.f:compact?163.f:191.f;
        buttons[confirm]={width-pad-primary,actionY,primary,actionH};
        const float secondary=stacked?102.f:compact?117.f:132.f;
        back={buttons[confirm].X-gap-secondary,actionY,secondary,actionH};
        buttons[viewer]={pad,actionY,stacked?126.f:compact?143.f:162.f,actionH};
    }
    int Hit(double px,double py)const{
        const PointF p(float((px-x)*width/w),float((py-y)*height/h));
        if(back.Contains(p))return cancel;
        for(int i=confirm;i<=viewer;++i)if(buttons[i].Contains(p))return i;
        return none;
    }
};

// The inventory rasterizer shades each face with a single color. Subdivide
// large, multicolored faces to preserve the imported vertex colors in preview.
inline void Preview(Graphics& g,const SharedProp::Model& model,const RectF& area){
    using V=glm::vec3;
    using Vertex=AstronautMesh::Vertex;
    if(model.vertices.empty())return;
    const int w=int(area.Width*1.6f),h=int(area.Height*1.6f);
    // Changing a setting or hovering over a control need not rebuild the mesh.
    // Key by content since a later import can reuse the same memory address.
    const std::string_view bytes(reinterpret_cast<const char*>(model.vertices.data()),
                                 model.vertices.size()*sizeof(SharedProp::Vertex));
    const auto hash=std::hash<std::string_view>{}(bytes);
    static std::vector<ARGB> image;
    static size_t previous=0;
    static int lastWidth=0,lastHeight=0;
    if(lastWidth!=w || lastHeight!=h || hash!=previous){
        std::vector<Vertex> mesh;
        mesh.reserve(model.vertices.size());
        const auto mid=[](const Vertex& a,const Vertex& b){
            return Vertex{(a.position+b.position)*.5f,(a.normal+b.normal)*.5f,(a.color+b.color)*.5f,0,0};
        };
        const auto face=[&](auto&& self,Vertex a,Vertex b,Vertex c,int depth)->void{
            if(depth && (glm::distance(a.color,b.color)>.08f || glm::distance(a.color,c.color)>.08f)){
                const auto ab=mid(a,b),bc=mid(b,c),ca=mid(c,a);
                self(self,a,ab,ca,depth-1);self(self,b,bc,ab,depth-1);
                self(self,c,ca,bc,depth-1);self(self,ab,bc,ca,depth-1);
            }else{
                a.color=(a.color+b.color+c.color)/3.f;
                mesh.push_back(a);mesh.push_back(b);mesh.push_back(c);
            }
        };
        int levels=0;
        for(size_t n=model.vertices.size();n<=24000 && levels<4;n*=4)++levels;
        const auto vertex=[](const SharedProp::Vertex& v){return Vertex{v.position,v.normal,v.color,0,0};};
        for(size_t i=0;i+2<model.vertices.size();i+=3){
            const auto* v=model.vertices.data()+i;
            face(face,vertex(v[0]),vertex(v[1]),vertex(v[2]),levels);
        }
        const auto front=glm::normalize(V(.55f,.36f,1));
        const auto right=glm::normalize(glm::cross(V(0,1,0),front));
        const auto view=glm::transpose(glm::mat3(right,glm::cross(right,front),front));
        SuitPanel::Rasterize(image,mesh,view,w,h);
        previous=hash;lastWidth=w;lastHeight=h;
    }
    Bitmap bitmap(w,h,w*4,PixelFormat32bppARGB,reinterpret_cast<BYTE*>(image.data()));
    g.DrawImage(&bitmap,area);
}

inline void PaintModel(Graphics& g,const RectF& box,const SharedProp::Model& model){
    LinearGradientBrush bg(PointF(box.X,box.Y),PointF(box.X,box.GetBottom()),Color(7,20,32),Color(19,48,61));
    SuitPanel::Round(g,box,12,bg,Color(60,100,115));
    const float cx=box.X+box.Width/2,base=box.GetBottom()-35;
    Pen grid(Color(76,80,139,154));
    for(int i=-5;i<=5;++i){
        const float dx=i*(box.Width-26)/10;
        g.DrawLine(&grid,cx+dx*.48f,base-38,cx+dx,base);
    }
    for(float span:{0.f,.18f,.43f,.75f,1.f}){
        const float dx=(box.Width-26)*(.24f+.26f*span),y=base-38+38*span;
        g.DrawLine(&grid,cx-dx,y,cx+dx,y);
    }
    Preview(g,model,{box.X+17,box.Y+39,box.Width-34,box.Height-78});
    // Truncate long UTF-8 names on a single line without shrinking the text.
    Font font(L"Segoe UI Semibold",18,FontStyleRegular,UnitPixel);
    StringFormat format(StringFormat::GenericTypographic());
    format.SetFormatFlags(StringFormatFlagsNoWrap);
    format.SetTrimming(StringTrimmingEllipsisCharacter);
    format.SetLineAlignment(StringAlignmentCenter);
    SolidBrush label(white);
    g.DrawString(ChatPanel::Wide(model.name).c_str(),-1,&font,
        RectF(box.X+15,box.Y+4,box.Width-30,31),&format,&label);
    const auto source=model.hasTexture?L"Texture colors":model.hasColor?L"Vertex colors":
        model.hasUV?L"UV mapped":L"Solid color";
    const auto count=std::to_wstring(model.vertices.size()/3)+L" / "+std::to_wstring(SharedProp::maxTriangles)+L" tris";
    Text(g,count,box.X+14,base+17,box.Width*.47f,box.Width<300?12.f:14.f,sub);
    Text(g,source,cx,base+17,box.Width*.5f-14,14,cyan,StringAlignmentFar);
}

inline void CycleIcon(Graphics& g,float x,float y,Color color){
    const auto saved=g.Save();
    g.TranslateTransform(x,y);
    Pen p(color,1.8f);
    for(int i=0;i<2;++i){
        g.DrawArc(&p,-9,-9,18,18,190,127);
        g.DrawLine(&p,7,-11,7,-6);
        g.DrawLine(&p,7,-6,2,-6);
        g.RotateTransform(180);
    }
    g.Restore(saved);
}

inline bool Render(const Layout& panel,const SharedProp::Model& model,bool online,int hover,
                   std::vector<unsigned char>& pixels){
    return SuitPanel::Render(panel.w,panel.h,pixels,[&](Graphics& g){
        const float w=panel.width,h=panel.height,m=panel.pad;
        const bool compact=panel.compact;
        g.ScaleTransform(panel.w/w,panel.h/h);
        LinearGradientBrush bg(PointF(0,0),PointF(w,h),Color(251,17,37,53),Color(250,6,14,26));
        SuitPanel::Round(g,{1,1,w-2,h-2},17,bg,Color(94,126,152));
        Box(g,{27,1,59,2},1,cyan);
        const float header=panel.preview.Y*.5f;
        Text(g,L"Import model",m,header,218,compact?23.f:27.f,white);
        Box(g,{w-m-112,header-13,112,26},12,Color(19,63,73));
        Text(g,online?L"SERVER":L"LOCAL",w-m-112,header,112,13,cyan,StringAlignmentCenter);
        PaintModel(g,panel.preview,model);
        const auto hint=panel.hint;
        Text(g,L"Click a setting to cycle",hint.X+2,hint.Y+hint.Height*.42f,hint.Width,15,sub);
        constexpr const wchar_t* labels[]={L"Handling",L"Animation",L"Size"};
        wchar_t metres[32];
        swprintf_s(metres,L"%.3g m",double(model.size));
        const std::wstring values[]={ChatPanel::Wide(SharedProp::Label(model.handling)),
            ChatPanel::Wide(SharedProp::Label(model.animation)),metres};
        for(int i=0;i<3;++i){
            const auto r=panel.buttons[handling+i];
            const bool hot=hover==handling+i;
            const float cy=r.Y+r.Height*.5f;
            Box(g,r,9,hot?Color(24,66,77):Color(18,39,55),hot?cyan:Color(54,83,103));
            Text(g,labels[i],r.X+14,compact?cy:r.Y+20,82,15,hot?white:sub);
            Text(g,values[i],r.X+(compact?98:14),compact?cy:r.Y+46,
                r.Width-(compact?142:64),compact?17.f:21.f,white);
            CycleIcon(g,r.GetRight()-25,cy,hot?white:cyan);
        }
        const auto primary=panel.buttons[confirm];
        Text(g,online?L"Everyone on this server can use the model.":L"Only you can use the model in this game.",
             m,primary.Y-(compact?21.f:26.f),w-2*m,15,sub,StringAlignmentCenter);
        const auto button=[&](RectF r,int id,const wchar_t* title){
            const bool hot=hover==id,main=id==confirm;
            Box(g,r,9,main?(hot?white:cyan):hot?Color(36,66,82):Color(20,38,54),
                hot || main?cyan:Color(64,91,111));
            Text(g,title,r.X+7,r.Y+r.Height*.5f,r.Width-14,compact?16.f:18.f,
                main?Color(5,29,39):white,StringAlignmentCenter);
        };
        button(panel.buttons[viewer],viewer,L"Model viewer");
        button(panel.back,cancel,L"Cancel   Esc");
        button(primary,confirm,online?L"Publish to server":L"Import locally");
    });
}
}
