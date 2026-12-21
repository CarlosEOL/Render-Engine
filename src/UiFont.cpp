#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "UiFont.h"
#include <algorithm>
#include <mutex>
#include <optional>
#include <string>
#include <objidl.h>
using std::min;
using std::max;
#include <gdiplus.h>
#pragma comment(lib,"gdiplus.lib")

namespace UiFont {
namespace {
constexpr auto family=L"Saira";
constexpr auto fallback=L"Segoe UI";

struct Files {
    std::wstring paths[2];
    bool loaded[2]{};
    Files(){
        wchar_t module[32768];
        const DWORD n=GetModuleFileNameW(nullptr,module,32768);
        if(!n || n>=32768)return;
        const std::wstring exe(module,n);
        const auto slash=exe.find_last_of(L"\\/");
        if(slash==std::wstring::npos)return;
        const auto dir=exe.substr(0,slash+1)+L"assets\\ui\\saira\\";
        paths[0]=dir+L"Saira-Regular.ttf";
        paths[1]=dir+L"Saira-Bold.ttf";
        for(int i=0;i<2;++i)
            loaded[i]=AddFontResourceExW(paths[i].c_str(),FR_PRIVATE,nullptr)>0;
    }
    ~Files(){
        for(int i=0;i<2;++i)
            if(loaded[i])RemoveFontResourceExW(paths[i].c_str(),FR_PRIVATE,nullptr);
    }
};
const Files& Assets(){static const Files files;return files;}

// The splash worker and game may paint at the same time. Share one startup
// token and serialize only construction of fonts from the private collection.
struct Drawing {
    ULONG_PTR token{};
    std::optional<Gdiplus::PrivateFontCollection> fonts;
    std::mutex lookup;
    Drawing(){
        const auto& files=Assets();
        Gdiplus::GdiplusStartupInput input;
        if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok)return;
        fonts.emplace();
        for(const auto& path:files.paths)
            if(path.empty() || fonts->AddFontFile(path.c_str())!=Gdiplus::Ok){
                fonts.reset();
                break;
            }
    }
    ~Drawing(){
        fonts.reset();
        if(token)Gdiplus::GdiplusShutdown(token);
    }
};
Drawing& Renderer(){static Drawing drawing;return drawing;}
}

void Register(){Assets();}
HFONT Native(int height,int weight,DWORD quality){
    const auto& files=Assets();
    const bool bold=weight>=FW_SEMIBOLD;
    return CreateFontW(height,0,0,0,bold?FW_BOLD:FW_NORMAL,FALSE,FALSE,FALSE,
        DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,quality,DEFAULT_PITCH,
        files.loaded[bold]?family:fallback);
}
bool DrawingReady(){return Renderer().token!=0;}
Gdiplus::Font Face(float pixels,bool bold){
    auto& drawing=Renderer();
    const auto style=bold?Gdiplus::FontStyleBold:Gdiplus::FontStyleRegular;
    std::lock_guard guard(drawing.lookup);
    return Gdiplus::Font(drawing.fonts?family:fallback,pixels,style,Gdiplus::UnitPixel,
                          drawing.fonts?&*drawing.fonts:nullptr);
}
}
