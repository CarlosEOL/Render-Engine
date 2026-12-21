#include "CatalogueIndex.inl"

// A reader belongs to the local player. The held item stays in the normal
// equipment slot during use, including during network snapshots.
void WindowManager::ReadCatalogue(bool open){
    if(catalogue.open==open)return;
    if(open){
        const auto& item=surfaceVehicles[cargoSlot];
        if(!CanHandleEquipment() || !item.held || !PickupMesh::Catalogue(item.model))return;
        if(ShipCatalogue::Pages().empty()){
            ShowStatusToast("Ship catalogue pages unavailable");
            return;
        }
        EndShipFocus();
        SetInventoryOpen(false);
        book.priorThird=cabin.thirdPerson;
        book.priorFirst=astronaut.firstPerson;
        book.restoreMouse=mouseCaptured;
        cabin.thirdPerson=false;
        astronaut.firstPerson=true;
        speedToastUntil=0;
        SetMouseCaptured(false);
    }else{
        book.index.open=false;
        book.index.Reset();
        cabin.thirdPerson=book.priorThird;
        astronaut.firstPerson=book.priorFirst;
        if(book.restoreMouse && isFocused)SetMouseCaptured(true);
    }
    catalogue.open=open;
    catalogue.view=ShipCatalogue::Reader::Book;
    catalogue.photo=0;
    catalogue.turn=0;
    catalogue.progress=0;
    sceneCacheValid=false;
}

namespace ShipCatalogue {
using namespace Gdiplus;
constexpr int pageWidth=960,pageHeight=1240;
inline void Paint(Graphics& g,const Spread& data,bool right,int number){
    const Color ink(14,35,55),teal(17,91,121),gold(137,90,40),slate(58,77,91);
    const auto text=[&](const std::wstring& value,float x,float y,float w,float size,Color c,
                        StringAlignment align=StringAlignmentNear){
        SuitPanel::Text(g,value,x,y,w,size,c,align);
    };
    const auto rule=[&](float y,Color c){
        Pen pen(c,2.f);
        g.DrawLine(&pen,68.f,y,892.f,y);
    };
    const auto wide=[](const std::string& value){return ChatPanel::Wide(value);};
    g.Clear(Color(249,246,235));
    SolidBrush tab(teal);
    g.FillRectangle(&tab,right?pageWidth-18:0,126+(number/2%10)*81,18,72);
    text(L"FLIGHT   /   SHIP CATALOGUE",68,63,600,23,teal);
    text(right?L"INTERIOR":L"EXTERIOR",651,63,241,23,gold,StringAlignmentFar);
    rule(96,ink);
    const auto title=right?L"On board":wide(data.name);
    {
        auto face=UiFont::Face(86,true);
        SolidBrush pen(ink);
        RectF size;
        g.MeasureString(title.c_str(),-1,&face,PointF(),&size);
        auto state=g.Save();
        g.TranslateTransform(59,111);
        g.ScaleTransform(std::min(1.f,838.f/std::max(size.Width,1.f)),1.f);
        g.DrawString(title.c_str(),-1,&face,PointF(),&pen);
        g.Restore(state);
    }
    text(wide(right?data.name:data.maker),68,263,414,29,slate);
    text(wide(data.role),491,263,401,29,teal,StringAlignmentFar);
    const auto photo=Manifest().parent_path()/(right?data.interior:data.exterior);
    Bitmap bitmap(photo.c_str());
    const RectF image(68,311,824,463.5f);
    if(bitmap.GetLastStatus()==Ok && bitmap.GetWidth() && bitmap.GetHeight()){
        const float w=float(bitmap.GetWidth()),h=float(bitmap.GetHeight());
        const float scale=std::min(w/image.Width,h/image.Height);
        const float sw=image.Width*scale,sh=image.Height*scale;
        g.DrawImage(&bitmap,image,.5f*(w-sw),.5f*(h-sh),sw,sh,UnitPixel);
    }else{
        SolidBrush shade(ink);
        g.FillRectangle(&shade,image);
        text(L"Photograph unavailable",68,540,824,32,Color(235,226,201),StringAlignmentCenter);
    }
    text(right?L"OPERATING NOTES":L"DESIGN AND PURPOSE",68,828,790,25,gold);
    const auto body=wide(right?data.operation:data.summary);
    const RectF box(67,867,826,265);
    StringFormat format(StringFormat::GenericTypographic());
    SolidBrush pen(ink);
    // Measure the actual font, including fallback glyphs and manual edits.
    for(float px=37;px>=19;px-=1){
        auto face=UiFont::Face(px);
        RectF area;
        g.MeasureString(body.c_str(),-1,&face,RectF(box.X,box.Y,box.Width,1000),&format,&area);
        if(area.Height>box.Height && px>19)continue;
        g.DrawString(body.c_str(),-1,&face,box,&format,&pen);
        break;
    }
    rule(1149,Color(156,159,146));
    const auto folio=std::to_wstring(number+1)+L"   /   "+std::to_wstring(PageCount());
    text(folio,68,1188,824,25,teal,right?StringAlignmentFar:StringAlignmentNear);
    const auto stats=Specifications(data);
    auto label=wide(data.id);
    if(right && stats.credits>0)label=L"Full-health hull value    "+Value(stats.credits);
    if(!right && stats.seats>0){
        label=stats.size.empty()?L"Unrated":wide(stats.size);
        label+=L"    /    "+std::to_wstring(stats.seats)+(stats.seats==1?L" seat":L" seats");
    }
    text(label,right?68.f:252.f,1188,640,26,slate,right?StringAlignmentNear:StringAlignmentFar);
}

using Vertex=PanelVertex;
// Map a double-sided sheet onto a curved surface. Parameter u measures the
// distance from the binding. The outside edge trails the spine during a turn.
struct Paper {
    std::vector<Vertex> mesh;
    glm::vec2 scale;
    float centreY;
    void Add(Vertex a,Vertex b,Vertex c,Vertex d){
        mesh.insert(mesh.end(),{a,b,c,a,c,d});
    }
    void Rect(float l,float top,float r,float bottom,glm::vec4 color){
        Add({{l,top},{0,0},color},{{l,bottom},{0,1},color},
            {{r,bottom},{1,1},color},{{r,top},{1,0},color});
    }
    void Draw(unsigned texture){
        glBindTexture(GL_TEXTURE_2D,texture);
        glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(mesh.size()*sizeof(Vertex)),mesh.data(),GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES,0,GLsizei(mesh.size()));
        mesh.clear();
    }
    void Sheet(float side,float phase,bool back,float shade){
        const float lift=std::sin(phase*glm::pi<float>());
        auto edge=[&](float u,float v){
            const float angle=phase*glm::pi<float>()-.34f*lift*(u-.5f+.20f*(v-.5f));
            const float depth=u*std::sin(angle);
            const float zoom=1.f+.105f*depth;
            const float fold=std::exp(-17.f*u);
            const float x=side*u*std::cos(angle)*zoom;
            const float y=(1.f-2.f*v)*zoom*(.987f+.018f*u)-.024f*fold+.016f*depth;
            const float light=(1.f-.29f*fold+.038f*std::exp(-80.f*(u-.17f)*(u-.17f))
                               -.11f*lift*(1.f-u)-shade*(1.f-u))*(1.f-.038f*v);
            return Vertex{{scale.x*x,centreY+scale.y*y},{(side<0)!=back?1.f-u:u,v},{light,light,light,1}};
        };
        for(int i=0;i<48;++i){
            const float u=i/48.f,v=(i+1)/48.f;
            const bool reverse=(side<0)!=back;
            const auto a=reverse?v:u,b=reverse?u:v;
            Add(edge(a,0),edge(a,1),edge(b,1),edge(b,0));
        }
    }
};
}

bool WindowManager::BindPanelBatch(){
    if(!panels.program){
        panels.program=compileShaderProgram(R"(
#version 330 core
layout(location=0) in vec2 xy;
layout(location=1) in vec2 uv;
layout(location=2) in vec4 color;
out vec2 texCoord;
out vec4 tint;
void main(){gl_Position=vec4(xy,0.0,1.0);texCoord=uv;tint=color;}
)",R"(
#version 330 core
in vec2 texCoord;
in vec4 tint;
uniform sampler2D panelTexture;
out vec4 fragColor;
void main(){fragColor=texture(panelTexture,texCoord)*tint;}
)");
        if(!panels.program)return false;
        glGenVertexArrays(1,&panels.vao);
        glGenBuffers(1,&panels.vbo);
        glBindVertexArray(panels.vao);
        glBindBuffer(GL_ARRAY_BUFFER,panels.vbo);
        using T=PanelVertex;
        glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,sizeof(T),nullptr);
        glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(T),reinterpret_cast<void*>(offsetof(T,uv)));
        glVertexAttribPointer(2,4,GL_FLOAT,GL_FALSE,sizeof(T),reinterpret_cast<void*>(offsetof(T,color)));
        for(int i=0;i<3;++i)glEnableVertexAttribArray(i);
    }
    glUseProgram(panels.program);
    glUniform1i(glGetUniformLocation(panels.program,"panelTexture"),0);
    glBindVertexArray(panels.vao);
    glBindBuffer(GL_ARRAY_BUFFER,panels.vbo);
    return true;
}

void WindowManager::DrawCatalogue(int width,int height){
    namespace B=ShipCatalogue;
    using Tint=glm::vec4;
    const auto& pages=B::Pages();
    if(!BindPanelBatch()){ReadCatalogue(false);ShowStatusToast("Unable to open catalogue");return;}
    if(!book.white)UploadPanel(book.white,1,1,{255,255,255,255});
    const auto& page=pages[catalogue.spread];
    const int interiors=1+int(page.extraInteriors.size());
    const int legendState=1000*catalogue.spread+100*int(catalogue.view)+10*interiors+catalogue.photo;
    if(book.legendState!=legendState){
        namespace G=B::Grid;
        std::vector<unsigned char> pixels;
        if(SuitPanel::Render(int(G::legendWidth),int(G::legendHeight),pixels,[&](Gdiplus::Graphics& g){
            SuitPanel::Box(g,{0,0,G::legendWidth,G::legendHeight},16,Gdiplus::Color(248,11,28,39));
            float x=5;
            for(const auto& tool:G::tools){
                const bool active=tool.key==GLFW_KEY_1?catalogue.view==B::Reader::Exterior:
                    tool.key==GLFW_KEY_2?catalogue.view==B::Reader::Interior:
                    tool.key==GLFW_KEY_B && catalogue.view==B::Reader::Blueprint;
                std::wstring label=tool.label;
                if(tool.key==GLFW_KEY_2 && interiors>1)
                    label+=active?L"   "+std::to_wstring(catalogue.photo+1)+L"/"+std::to_wstring(interiors):
                                  L"   ("+std::to_wstring(interiors)+L")";
                SuitPanel::Box(g,{x,5,G::tabWidth-10,60},12,active?G::accent:G::panel);
                SuitPanel::Text(g,label,x,35,G::tabWidth-10,26,active?G::ink:G::white,Gdiplus::StringAlignmentCenter);
                x+=G::tabWidth;
            }
            const auto hint=catalogue.view==B::Reader::Book?L"Scroll or arrows to browse":ChatPanel::Wide(page.name);
            SuitPanel::Text(g,hint,x,35,G::legendWidth-x,26,G::accent,Gdiplus::StringAlignmentCenter);
        })){
            UploadPanel(book.legend,int(G::legendWidth),int(G::legendHeight),pixels);
            book.legendState=legendState;
        }
    }
    if(book.index.open){
        namespace G=ShipCatalogue::Grid;
        auto& ix=book.index;
        if(ix.dirty || !ix.texture){
            std::vector<unsigned char> pixels;
            if(!SuitPanel::Render(G::width,G::height,pixels,[&](auto& g){G::Paint(g,ix);})){
                ix.open=false;
                ShowStatusToast("Fleet index unavailable");
            }else{
                UploadPanel(ix.texture,G::width,G::height,pixels);
                ix.dirty=false;
            }
        }
        if(ix.open){
            const G::Frame frame(width,height);
            const float sx=1.f-2*frame.x/width,sy=1.f-2*frame.y/height;
            B::Paper overlay{{},{1,1},0};
            overlay.Rect(-1,1,1,-1,{.01f,.023f,.044f,.78f});
            overlay.Draw(book.white);
            overlay.Rect(-sx,sy,sx,-sy,Tint(1));
            overlay.Draw(ix.texture);
            // Moving the cursor draws a thin outline without rasterising
            // the entire catalogue again or decoding more photos.
            auto focus=[&](Gdiplus::RectF r,float thickness){
                const float l=sx*(2*r.X/G::width-1),t=sy*(1-2*r.Y/G::height);
                const float a=sx*(2*r.GetRight()/G::width-1),b=sy*(1-2*r.GetBottom()/G::height);
                const float dx=sx*2*thickness/G::width,dy=sy*2*thickness/G::height;
                constexpr Tint cyan(.47f,.89f,.98f,1);
                overlay.Rect(l-dx,t+dy,a+dx,t,cyan);
                overlay.Rect(l-dx,b,a+dx,b-dy,cyan);
                overlay.Rect(l-dx,t,l,b,cyan);
                overlay.Rect(a,t,a+dx,b,cyan);
            };
            if(ix.menu<0 && !ix.matches.empty())focus(G::Card(ix.selected-ix.first),3);
            if(ix.hot>=0 && ix.hot<=G::next)focus(G::controls[ix.hot],2);
            if(!overlay.mesh.empty())overlay.Draw(book.white);
            glBindBuffer(GL_ARRAY_BUFFER,0);
            return;
        }
    }
    const float aspect=float(width)/height;
    const auto legend=[&](B::Paper& paper){
        if(!book.legend)return;
        const float halfWidth=B::Grid::LegendWidth(aspect);
        const float bottom=B::Grid::legendBottom;
        paper.Rect(-halfWidth,bottom+halfWidth*aspect*2*B::Grid::legendHeight/B::Grid::legendWidth,
                   halfWidth,bottom,Tint(1));
        paper.Draw(book.legend);
    };
    if(catalogue.view!=B::Reader::Book){
        // One high resolution texture for the current technical plate or
        // enlarged photo. Never load the whole fleet into GPU memory.
        if(book.plateSpread!=catalogue.spread || book.plateView!=catalogue.view || book.platePhoto!=catalogue.photo){
            const auto name=catalogue.view==B::Reader::Blueprint?page.BlueprintFile():
                catalogue.view==B::Reader::Exterior?page.exterior:
                catalogue.photo?page.extraInteriors[catalogue.photo-1]:page.interior;
            Gdiplus::Bitmap image((B::Manifest().parent_path()/name).c_str());
            std::vector<unsigned char> pixels;
            const int w=int(image.GetWidth()),h=int(image.GetHeight());
            bool decoded=false;
            if(w>0 && h>0 && w<=4096 && h<=2304 && SuitPanel::Render(w,h,pixels,[&](auto& g){
                decoded=g.DrawImage(&image,0,0,w,h)==Gdiplus::Ok;
            }) && decoded){
                UploadPanel(book.plate,w,h,pixels);
                book.plateSpread=catalogue.spread;
                book.plateView=catalogue.view;
                book.platePhoto=catalogue.photo;
            }else{
                catalogue.Toggle(B::Reader::Book);
                ShowStatusToast("Catalogue image unavailable");
            }
        }
        if(catalogue.view!=B::Reader::Book){
            B::Paper plate{{},{1,1},0};
            plate.Rect(-1,1,1,-1,{.008f,.025f,.043f,.98f});
            plate.Draw(book.white);
            const float halfHeight=std::min(.886f,.98f*aspect*9.f/16.f);
            const float halfWidth=halfHeight*16.f/(9.f*aspect);
            plate.Rect(-halfWidth,.078f+halfHeight,halfWidth,.078f-halfHeight,Tint(1));
            plate.Draw(book.plate);
            legend(plate);
            glBindBuffer(GL_ARRAY_BUFFER,0);
            return;
        }
    }
    // Only the two spreads on either side of the moving leaf are resident.
    const int here=catalogue.spread,dir=catalogue.turn,next=here+dir;
    for(int index:{here,next}){
        auto& slot=book.cache[index%2];
        if(slot.spread==index)continue;
        for(int side=0;side<2;++side){
            std::vector<unsigned char> pixels;
            if(!SuitPanel::Render(B::pageWidth,B::pageHeight,pixels,[&](auto& g){
                B::Paint(g,pages[index],side!=0,2*index+side);
            })){ReadCatalogue(false);ShowStatusToast("Unable to load catalogue");return;}
            UploadPanel(slot.texture[side],B::pageWidth,B::pageHeight,pixels);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        }
        slot.spread=index;
    }
    // Each leaf spans one half of the open book. Allow for the thickest
    // stack at either end so it cannot cover the controls on a narrow view.
    const float h=std::min(.60f*aspect,.923f/(1.055f+B::Thickness()/.145f));
    const float w=2.f*h*B::pageWidth/(B::pageHeight*aspect);
    constexpr float y=.061f;
    B::Paper paper{{},{w,h},y};
    paper.Rect(-1,1,1,-1,{.012f,.033f,.062f,.45f});
    const float t=glm::smoothstep(0.f,1.f,catalogue.progress);
    for(int side:{-1,1}){
        const float left=side<0?-w:0.f,right=side<0?0.f:w;
        const float base=y-h*1.006f;
        const float depth=h*catalogue.Stack(side>0,int(pages.size()))/.145f;
        const float outer=w*.023f;
        paper.Rect(left-outer,y+h*1.02f,right+outer,base-depth-.045f*h,{0,0,0,.34f});
        paper.Rect(left-outer,y+h*1.025f,right+outer,base-depth-.023f*h,{.036f,.104f,.146f,1});
        paper.Rect(left-.015f*w,y+h*1.016f,right+.015f*w,base-depth-.011f*h,{.8f,.64f,.36f,1});
        const int layers=std::max(1,int(std::ceil((depth*.145f/h-B::board)/B::leaf)));
        for(int i=0;i<layers;++i){
            const float top=base-depth*i/layers;
            const float light=(i%2?.81f:.97f)*(1.f-.20f*i/layers);
            paper.Rect(left-.005f*w,top+.0006f*h,right+.005f*w,base-depth*(i+1)/layers,
                       {light,light*.93f,light*.80f,1});
        }
    }
    paper.Draw(book.white);
    for(int side:{-1,1}){
        const int index=side==dir?next:here;
        paper.Sheet(float(side),0,false,.20f*std::sin(t*glm::pi<float>()));
        paper.Draw(book.cache[index%2].texture[side>0]);
    }
    if(dir){
        const bool back=t>=.5f;
        paper.Sheet(float(dir),t,back,0);
        paper.Draw(book.cache[(back?next:here)%2].texture[(dir>0)!=back]);
    }
    legend(paper);
    glBindBuffer(GL_ARRAY_BUFFER,0);
}
