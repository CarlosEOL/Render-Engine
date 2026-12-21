#include "StartupScreen.h"
#include "ReleaseVersion.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objidl.h>
using std::min;
using std::max;
#include <gdiplus.h>
#include "UiFont.h"
#pragma comment(lib,"gdiplus.lib")

namespace {
using namespace Gdiplus;
using Stage=StartupScreen::Stage;
std::atomic<Stage> current{Stage::Window};
std::atomic<bool> cancelled{false};
constexpr struct { const char* log; const wchar_t* caption; } stages[]={
    {"Creating the application window...",L"Opening the window"},
#ifdef RENDER_ENGINE_DX12
    {"Initializing DirectX 12, DLSS, and ray tracing support...",L"Starting DirectX 12"},
#else
    {"Initializing OpenGL...",L"Starting OpenGL"},
#endif
    {"Compiling the model viewer shaders...",L"Compiling model shaders"},
    {"Compiling Gargantua's surface and gravitational lensing shaders...",L"Preparing gravitational lensing"},
    {"Generating the universe's star catalog...",L"Building the star catalog"},
    {"Preparing star data for the renderer...",L"Loading stellar data"},
    {"Preparing the Milky Way and distant galaxies...",L"Mapping the Milky Way and distant galaxies"},
    {"Rendering the initial sky background...",L"Rendering the night sky"},
    {"Preparing the navigation catalog...",L"Indexing destinations"},
    {"Preparing spacecraft interiors and the Tesseract...",L"Loading spacecraft and interiors"},
    {"Preparing the astronaut model, suit fabrics and shaders...",L"Preparing the astronaut suit"},
    {"Preparing exposure, camera effects, and overlays...",L"Calibrating camera optics"},
    {"Preparing planet surfaces, atmospheres, and wildlife...",L"Building terrain, atmospheres and wildlife"},
    {"Preparing Quantum Simulation...",L"Preparing quantum simulations"},
    {"Creating the launcher menu and controls...",L"Setting up the controls"},
    {"Launcher menu ready.",L"Ready"}
};
static_assert(std::size(stages)==int(Stage::Ready)+1);

// All layout coordinates use a 1280 x 720 design space.
void Label(Graphics& g,const wchar_t* message,float x,float y,float size,Color color,
           bool bold=false,bool right=false){
    auto font=UiFont::Face(size,bold);
    SolidBrush brush(color);
    StringFormat format(StringFormat::GenericTypographic());
    format.SetAlignment(right?StringAlignmentFar:StringAlignmentNear);
    g.DrawString(message,-1,&font,PointF(x,y),&format,&brush);
}

std::wstring Artwork(){
    wchar_t path[32768]{};
    const DWORD n=GetModuleFileNameW(nullptr,path,32768);
    const std::wstring exe(path,n);
    return exe.substr(0,exe.find_last_of(L"\\/")+1)+L"assets\\ui\\gargantua-cinematic-hdr.png";
}

// The same in-engine capture used on the destination card. Fade the empty
// sky into the surrounding stars while retaining the black central shadow.
void Sky(Bitmap& background,int w,int h){
    {
        Graphics g(&background);
        g.Clear(Color(0,0,0));
        Bitmap disk(Artwork().c_str());
        if(disk.GetLastStatus()==Ok && disk.GetWidth()){
            g.TranslateTransform(.683f*w,.46f*h);
            g.RotateTransform(-10.f);
            const float width=1.27f*w, height=width*disk.GetHeight()/disk.GetWidth();
            g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            g.DrawImage(&disk,RectF(-width*.5f,-height*.5f,width,height));
        }
    }
    BitmapData data{};
    const Rect rect(0,0,w,h);
    if(background.LockBits(&rect,ImageLockModeRead|ImageLockModeWrite,PixelFormat32bppRGB,&data)!=Ok)return;
    unsigned seed=19391;
    auto random=[&](){seed=1664525u*seed+1013904223u;return (seed>>8)*(1.f/16777216.f);};
    for(int j=0;j<h;++j){
        auto row=static_cast<BYTE*>(data.Scan0)+j*data.Stride;
        for(int i=0;i<w;++i){
            auto pixel=row+4*i;
            const float u=float(i)/w,v=float(j)/h,x=u-.683f,y=(v-.46f)*.5625f;
            const float r2=x*x+y*y;
            const float halo=1.f/(1.f+23.f*r2);
            const float shadow=std::clamp((r2-.003f)*82.f,0.f,1.f);
            const float edge=std::clamp((.235f-r2)*12.f,0.f,1.f);
            const float fade=std::clamp((1.f-v)*4.f,.12f,1.f);
            const float grain=random()-.5f;
            const float star=random()<.0016f?random()*random()*135.f:0.f;
            const float signal=std::max(0.f,(pixel[1]-27.f)*.009f)*edge;
            const float light=fade*shadow*(1.f-.8f*std::min(1.f,signal));
            const auto tone=[&](int c,float sky){
                return BYTE(std::clamp((pixel[c]-22.f)*edge*fade*1.14f+light*(sky+grain)+2.f,0.f,255.f));
            };
            pixel[0]=tone(0,16.f+42.f*halo+star);
            pixel[1]=tone(1,8.f+22.f*halo+star*.9f);
            pixel[2]=tone(2,3.f+8.f*halo+star*.8f);
        }
    }
    background.UnlockBits(&data);
}

const Color ice(143,234,239),white(242,248,255),muted(166,190,207);
void DrawTitle(Graphics& g){
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    const auto saved=g.Save();
    g.TranslateTransform(102.f,80.f);
    g.RotateTransform(-24.f);
    Pen orbit(ice,1.6f);
    SolidBrush point(white);
    g.DrawEllipse(&orbit,-15.f,-15.f,30.f,30.f);
    g.DrawEllipse(&orbit,-27.f,-6.f,54.f,12.f);
    g.FillEllipse(&point,20.f,-6.f,5.f,5.f);
    g.Restore(saved);
#ifdef RENDER_ENGINE_DX12
    constexpr auto backend=L"DIRECTX 12";
#else
    constexpr auto backend=L"OPENGL";
#endif
    Label(g,backend,145,70,15,muted,true);
    const std::string version=RENDER_ENGINE_VERSION;
    Label(g,std::wstring(version.begin(),version.end()).c_str(),1202,70,16,muted,false,true);
    Label(g,L"Render",74,215,86,white);
    Label(g,L"Engine",74,299,86,white,true);
}

struct Canvas {
    int width,height;
    Bitmap art,frame;
    Stage last=Stage::Ready;
    ULONGLONG stageStart=0;
    bool animating=false;
    float progress=0;
    Canvas(int w,int h):width(w),height(h),art(w,h,PixelFormat32bppRGB),frame(w,h,PixelFormat32bppRGB){
        Sky(art,w,h);
        Graphics g(&art);
        g.ScaleTransform(w/1280.f,h/720.f);
        DrawTitle(g);
    }
    void Paint(HDC dc,Stage stage,ULONGLONG time,const RECT* dirty=nullptr){
        const bool changed=last!=stage || !progress;
        if(changed)stageStart=time;
        const bool redrawLabel=changed || animating;
        const float t=std::min(1.f,float(time-stageStart)/185.f);
        const float ease=t*t*(3.f-2.f*t);
        animating=t<1;
        const float target=(int(stage)+1.f)/std::size(stages);
        progress=progress==0 || stage==Stage::Ready?target:progress+(target-progress)*.19f;
        const int top=changed?0:height*(redrawLabel?585:635)/720;
        const int bottom=changed?height:height*660/720;
        const Rect region(0,top,width,bottom-top);
        {
            Graphics g(&frame);
            g.DrawImage(&art,region,0,top,width,bottom-top,UnitPixel);
            g.ScaleTransform(width/1280.f,height/720.f);
            g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
            if(redrawLabel){
                Label(g,stages[int(stage)].caption,78,595+std::round(6*(1-ease)),21,
                      Color(BYTE(155+100*ease),white.GetR(),white.GetG(),white.GetB()));
                const auto count=std::to_wstring(int(stage)+1)+L" / "+std::to_wstring(std::size(stages));
                Label(g,count.c_str(),1202,598,18,ice,false,true);
            }
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            SolidBrush track(Color(56,76,96));
            g.FillRectangle(&track,78.f,645.f,1124.f,3.f);
            LinearGradientBrush fill(PointF(78,0),PointF(1202,0),Color(49,143,185),ice);
            g.FillRectangle(&fill,78.f,645.f,1124.f*progress,3.f);
            const float x=78.f+1124.f*progress;
            const float pulse=.65f+.35f*std::sin(float(time%2000)*.003141593f);
            for(int r=10;r>=2;--r){
                SolidBrush glow(Color(BYTE(pulse*(12-r)*4),131,236,255));
                g.FillEllipse(&glow,x-r,646.5f-r,r*2.f,r*2.f);
            }
            SolidBrush tip(white);
            g.FillEllipse(&tip,x-2.5f,644.f,5.f,5.f);
        }
        last=stage;
        Graphics dest(dc);
        if(dirty){
            const Rect clip(dirty->left,dirty->top,dirty->right-dirty->left,dirty->bottom-dirty->top);
            dest.DrawImage(&frame,clip,clip.X,clip.Y,clip.Width,clip.Height,UnitPixel);
        }else dest.DrawImage(&frame,0,0,width,height);
    }
};

LRESULT CALLBACK Procedure(HWND hwnd,UINT message,WPARAM wp,LPARAM lp){
    auto canvas=reinterpret_cast<Canvas*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    switch(message){
    case WM_NCCREATE:
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(
            reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
        break;
    case WM_NCHITTEST: return HTCAPTION;
    case WM_ERASEBKGND: return 1;
    case WM_CLOSE:
        cancelled=true;
        ShowWindow(hwnd,SW_HIDE);
        return 0;
    case WM_TIMER:
        if(canvas){
            RECT area{0,canvas->height*(canvas->animating?585:635)/720,canvas->width,canvas->height*660/720};
            InvalidateRect(hwnd,canvas->last==current.load()?&area:nullptr,FALSE);
        }
        return 0;
    case WM_PAINT:
        if(canvas){
            const auto stage=current.load();
            if(stage!=canvas->last)InvalidateRect(hwnd,nullptr,FALSE);
            PAINTSTRUCT paint{};
            const auto dc=BeginPaint(hwnd,&paint);
            canvas->Paint(dc,stage,GetTickCount64(),&paint.rcPaint);
            EndPaint(hwnd,&paint);
            return 0;
        }
    }
    return DefWindowProcW(hwnd,message,wp,lp);
}

void Display(const std::atomic<bool>& finished){
    RECT work{};
    if(!SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0))return;
    const int unit=std::min({(work.right-work.left)/20,(work.bottom-work.top)/11,120L});
    if(unit<=0)return;
    const int w=unit*16,h=unit*9;
    Canvas canvas(w,h);
    if(finished || canvas.frame.GetLastStatus()!=Ok)return;
    WNDCLASSW cls{};
    cls.hInstance=GetModuleHandleW(nullptr);
    cls.hIcon=LoadIconW(cls.hInstance,L"GLFW_ICON");
    cls.lpfnWndProc=Procedure;
    cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    cls.lpszClassName=L"RenderEngineStartup";
    if(!RegisterClassW(&cls))return;
    auto window=CreateWindowExW(WS_EX_APPWINDOW,cls.lpszClassName,L"Render Engine",WS_POPUP|WS_SYSMENU,
        (work.left+work.right-w)/2,(work.top+work.bottom-h)/2,w,h,nullptr,nullptr,cls.hInstance,&canvas);
    if(window){
        ShowWindow(window,SW_SHOWNORMAL);
        const auto timer=SetTimer(window,1,40,nullptr);
        MSG msg{};
        while(timer && !finished && GetMessageW(&msg,nullptr,0,0)>0){
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        DestroyWindow(window);
    }
    UnregisterClassW(cls.lpszClassName,cls.hInstance);
}
}

StartupScreen::StartupScreen(bool visible){
    current=Stage::Window;
    cancelled=false;
    if(visible && UiFont::DrawingReady())worker=std::thread([this]{Display(finished);});
}
StartupScreen::~StartupScreen(){
    finished=true;
    if(worker.joinable())worker.join();
}
void StartupScreen::Report(Stage stage){
    if(cancelled)throw Cancelled{};
    current=stage;
    std::cout<<"[Startup] "<<stages[int(stage)].log<<std::endl;
}
