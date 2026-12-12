#pragma once
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#pragma comment(lib,"msimg32.lib")
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <tuple>
#include <vector>
#pragma comment(lib,"comctl32.lib")
#pragma comment(lib,"dwmapi.lib")

// Shared native painting keeps keyboard focus, text selection and accessible
// control names. Nothing in this theme runs in the 3D render loop.
namespace UiTheme {
inline constexpr COLORREF Background=RGB(6,10,19),Panel=RGB(14,22,35),
    Raised=RGB(22,34,51),Border=RGB(49,67,88),Text=RGB(239,245,255),
    Muted=RGB(172,190,212),Accent=RGB(109,233,222),Violet=RGB(196,174,255);
inline int Px(HWND window,int value){return MulDiv(value,GetDpiForWindow(window),96);}
inline HFONT Font(HWND window,int pixels,int weight=FW_NORMAL){
    struct Cache{
        std::map<std::tuple<UINT,int,int>,HFONT> fonts;
        ~Cache(){for(auto& [key,font]:fonts)DeleteObject(font);}
    };
    static Cache cache;
    const auto key=std::make_tuple(GetDpiForWindow(window),pixels,weight);
    auto& font=cache.fonts[key];
    if(!font)font=CreateFontW(-Px(window,pixels),0,0,0,weight,FALSE,FALSE,FALSE,
        DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    return font;
}
inline void Fill(HDC dc,RECT rect,COLORREF color){auto brush=CreateSolidBrush(color);FillRect(dc,&rect,brush);DeleteObject(brush);}
inline void Rounded(HDC dc,RECT rect,COLORREF fill,COLORREF stroke,int radius){
    const auto brush=CreateSolidBrush(fill);const auto pen=CreatePen(PS_SOLID,1,stroke);
    const auto oldBrush=SelectObject(dc,brush),oldPen=SelectObject(dc,pen);
    RoundRect(dc,rect.left,rect.top,rect.right,rect.bottom,radius,radius);
    SelectObject(dc,oldBrush);SelectObject(dc,oldPen);DeleteObject(brush);DeleteObject(pen);
}
inline void TextAt(HDC dc,HWND window,const std::wstring& text,RECT rect,int pixels,COLORREF color,int weight=FW_NORMAL,UINT flags=DT_LEFT|DT_WORDBREAK){
    const auto previous=SelectObject(dc,Font(window,pixels,weight));
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);
    DrawTextW(dc,text.c_str(),static_cast<int>(text.size()),&rect,flags|DT_NOPREFIX);
    SelectObject(dc,previous);
}
inline std::wstring Label(HWND control){const int n=GetWindowTextLengthW(control);std::wstring text(n+1,L'\0');GetWindowTextW(control,text.data(),n+1);text.resize(n);return text;}

// Use the system edit control for caret, IME and selection while typing.
// Inactive fields share the panel palette and show the full query from its start.
inline LRESULT CALLBACK SearchProcedure(HWND control,UINT message,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data){
    if((message==WM_PAINT || message==WM_PRINTCLIENT) && GetFocus()!=control){
        PAINTSTRUCT paint{};
        HDC dc=message==WM_PAINT?BeginPaint(control,&paint):reinterpret_cast<HDC>(w);
        const int saved=SaveDC(dc);
        RECT box;GetClientRect(control,&box);
        Fill(dc,box,GetDlgCtrlID(control)==2100?Panel:Background);
        Rounded(dc,box,Raised,Border,Px(control,10));
        const auto query=Label(control);
        InflateRect(&box,-Px(control,10),0);
        TextAt(dc,control,query.empty()?reinterpret_cast<const wchar_t*>(data):query,
            box,13,query.empty()?Muted:Text,FW_NORMAL,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);
        RestoreDC(dc,saved);
        if(message==WM_PAINT)EndPaint(control,&paint);
        return 0;
    }
    const auto result=DefSubclassProc(control,message,w,l);
    if(message==WM_SETFOCUS || message==WM_KILLFOCUS || message==WM_SETTEXT)
        InvalidateRect(control,nullptr,TRUE);
    return result;
}
inline void SearchField(HWND control,const wchar_t* hint){
    const int inset=Px(control,10);
    SendMessageW(control,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(inset,inset));
    SetWindowSubclass(control,SearchProcedure,1,reinterpret_cast<DWORD_PTR>(hint));
}
// Fit the preview without stretching it. Blend the lower edge into the
// caption area in one buffered paint, including during keyboard navigation.
inline void Preview(HWND control,HDC dc,int width,int height,bool active){
    auto art=static_cast<HBITMAP>(GetPropW(control,L"RenderEngineCardArt"));
    if(!art || width<2 || height<2)return;
    BITMAP info{};
    if(!GetObjectW(art,sizeof(info),&info))return;
    const int id=GetDlgCtrlID(control);
    const int sourceW=id<=3011?info.bmWidth/2:info.bmWidth;
    const int sourceX=id==3011?sourceW:0;
    const int cropH=std::min<int>(info.bmHeight,MulDiv(sourceW,height,width));
    const int cropW=std::min<int>(sourceW,MulDiv(info.bmHeight,width,height));
    auto source=CreateCompatibleDC(dc),scaled=CreateCompatibleDC(dc);
    auto oldSource=SelectObject(source,art);
    auto bitmap=CreateCompatibleBitmap(dc,width,height);
    auto oldBitmap=SelectObject(scaled,bitmap);
    SetStretchBltMode(scaled,HALFTONE);SetBrushOrgEx(scaled,0,0,nullptr);
    StretchBlt(scaled,0,0,width,height,source,sourceX+(sourceW-cropW)/2,
        (info.bmHeight-cropH)/(id<=3011?6:2),cropW,cropH,SRCCOPY);
    const int fade=height*2/3;
    BLENDFUNCTION blend={AC_SRC_OVER,0,static_cast<BYTE>(active?255:230),0};
    AlphaBlend(dc,0,0,width,fade,scaled,0,0,width,fade,blend);
    for(int y=fade;y<height;++y){
        double f=double(height-y)/(height-fade);
        blend.SourceConstantAlpha=static_cast<BYTE>((active?255:230)*f*f*(3-2*f));
        AlphaBlend(dc,0,y,width,1,scaled,0,y,width,1,blend);
    }
    SelectObject(scaled,oldBitmap);DeleteObject(bitmap);DeleteDC(scaled);
    SelectObject(source,oldSource);DeleteDC(source);
}
inline void PaintButton(HWND control,HDC dc){
    RECT r;GetClientRect(control,&r);
    const auto px=[&](int n){return Px(control,n);};
    const int id=GetDlgCtrlID(control);
    const bool card=id>=3010 && id<=3013;
    const bool enabled=IsWindowEnabled(control),focus=GetFocus()==control,
        hover=enabled && GetPropW(control,L"RenderEngineHover")!=nullptr,
        pressed=(SendMessageW(control,BM_GETSTATE,0,0)&BST_PUSHED)!=0;
    const auto accent=(id==3011 || id==3014)?Violet:id==3013?RGB(252,199,130):Accent;
    const bool primary=id==3014 || id==2104 || id==8;
    Fill(dc,r,id>=2100 && id<3000?Panel:Background);
    if(!card){
        const auto fill=enabled && primary?(hover?Text:accent):pressed?RGB(27,62,74):hover?RGB(31,47,65):Raised;
        Rounded(dc,r,fill,focus?Text:hover?accent:primary && enabled?fill:Border,px(12));
        RECT text=r;InflateRect(&text,-px(5),0);
        TextAt(dc,control,Label(control),text,13,!enabled?Muted:primary?Background:Text,
               FW_SEMIBOLD,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        return;
    }
    const bool compact=r.bottom<px(304) || r.right<px(400);
    const int pad=px(compact?15:23);
    const bool active=hover || focus;
    const auto fill=pressed?RGB(24,45,60):active?(id==3011?RGB(28,26,49):RGB(17,32,46)):Panel;
    auto clip=CreateRoundRectRgn(0,0,r.right+1,r.bottom+1,px(22),px(22));
    const int saved=SaveDC(dc);
    ExtSelectClipRgn(dc,clip,RGN_AND);
    DeleteObject(clip);
    Fill(dc,r,fill);
    const bool showDetail=r.bottom>=px(202) && r.right>=px(264);
    const int details=px(!showDetail?82:compact?118:146);
    const int artHeight=std::max(0L,r.bottom-details+px(16));
    Preview(control,dc,r.right,artHeight,active);
    const auto label=Label(control);
    const auto split=label.find(L'\n');
    const int y=std::max(px(6),artHeight-px(16));
    const bool narrow=r.right<px(300);
    TextAt(dc,control,label.substr(0,split),{pad,y,r.right-pad,y+px(35)},narrow?16:compact?20:24,
        Text,FW_SEMIBOLD,DT_SINGLELINE|DT_END_ELLIPSIS);
    const int foot=r.bottom-px(compact?34:43);
    if(split!=std::wstring::npos && showDetail)
        TextAt(dc,control,label.substr(split+1),{pad,y+px(compact?30:37),r.right-pad,foot-px(13)},
            compact?12:14,Muted,FW_NORMAL,DT_WORDBREAK|DT_END_ELLIPSIS);
    const int divider=foot-px(compact?9:13);
    Fill(dc,{pad,divider,r.right-pad,divider+1},Border);
    if(active)Fill(dc,{pad,divider,pad+px(33),divider+px(2)},accent);
    const auto action=id==3010?L"Explore systems":id==3011?L"Browse states":L"Enter system";
    TextAt(dc,control,action,{pad,foot,r.right-pad-px(16),foot+px(22)},13,accent,FW_SEMIBOLD,DT_SINGLELINE|DT_VCENTER);
    const int arrowX=r.right-pad-(hover?0:px(4)),arrowY=foot+px(11);
    auto pen=CreatePen(PS_SOLID,px(2),accent);
    auto oldPen=SelectObject(dc,pen);
    MoveToEx(dc,arrowX-px(15),arrowY,nullptr);LineTo(dc,arrowX,arrowY);
    MoveToEx(dc,arrowX-px(6),arrowY-px(6),nullptr);LineTo(dc,arrowX,arrowY);LineTo(dc,arrowX-px(6),arrowY+px(6));
    SelectObject(dc,oldPen);DeleteObject(pen);
    RestoreDC(dc,saved);
    pen=CreatePen(PS_SOLID,focus?px(2):1,active?accent:Border);
    oldPen=SelectObject(dc,pen);
    auto oldBrush=SelectObject(dc,GetStockObject(NULL_BRUSH));
    RoundRect(dc,0,0,r.right,r.bottom,px(22),px(22));
    SelectObject(dc,oldPen);SelectObject(dc,oldBrush);DeleteObject(pen);
}
inline void PaintCanvas(HWND control,HDC dc){
    RECT r;GetClientRect(control,&r);Fill(dc,r,Background);
    // Leave the native title and subtitle on uninterrupted solid color. The
    // orbit diagram occupies the free space to their right, even at high DPI.
    auto parent=GetParent(control);
    RECT title{},caption{};
    GetWindowRect(GetDlgItem(parent,3001),&title);
    GetWindowRect(GetDlgItem(parent,3005),&caption);
    MapWindowPoints(nullptr,control,reinterpret_cast<POINT*>(&title),2);
    MapWindowPoints(nullptr,control,reinterpret_cast<POINT*>(&caption),2);
    const int span=std::min<int>(r.right-title.left-title.right,Px(control,360));
    if(span<Px(control,150))return;
    // AlphaBlend uses nearest-neighbour stretching. Cache the artwork at
    // display size so the narrow sides of the tilted orbits stay continuous.
    const int height=MulDiv(span,252,720);
    struct OrbitArt {
        HBITMAP image=nullptr;
        int width=0;
        ~OrbitArt(){if(image)DeleteObject(image);}
    };
    static OrbitArt art;
    if(art.width!=span){
        BITMAPINFO info{};
        auto& header=info.bmiHeader;
        header.biSize=sizeof(header);header.biWidth=span;header.biHeight=-height;
        header.biPlanes=1;header.biBitCount=32;header.biCompression=BI_RGB;
        DWORD* bitmap=nullptr;
        const auto image=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,reinterpret_cast<void**>(&bitmap),nullptr,0);
        if(!image)return;
        const auto unit=[](float x){return std::clamp(x,0.f,1.f);};
        const auto smooth=[&](float x){float t=unit(x);return t*t*(3-2*t);};
        const auto intensity=[&](float x,float y){
            const float u=.986f*x-.167f*y,v=.167f*x+.986f*y;
            const float d=std::sqrt(x*x+y*y),ring=std::sqrt(u*u+12*v*v);
            const float limb=std::abs(d-79.f);
            float glow=(.18f/(1+.00011f*d*d)+.29f/(1+.022f*limb*limb))
                *smooth((245.f-d)/155.f)*smooth((119.f-std::abs(y))/37.f);
            if(d<79)glow=.04f+.7f*std::pow(d/79.f,4.f)*unit(.27f-(x+y)*.0064f);
            if(d>=79 || v>=0){
                for(float radius:{148.f,210.f,301.f}){
                    const float separation=std::abs(ring-radius);
                    glow+=.36f*unit(1.35f-separation*.42f);
                }
            }
            for(const auto& point:{POINT{-210,0},POINT{0,-43},POINT{301,0}}){
                const float a=u-point.x,b=v-point.y;
                const float s=a*a+b*b;
                glow+=1.35f*unit((34.f-s)*.1f)+.65f*smooth(1.f-s/1849.f)/(1.f+.014f*s);
            }
            return glow;
        };
        const float dx=720.f/span,dy=252.f/height;
        const int samples=std::clamp(int(std::ceil(dx*1.5f)),2,6);
        for(int j=0;j<height;++j)for(int i=0;i<span;++i){
            float glow=0;
            for(int sy=0;sy<samples;++sy)for(int sx=0;sx<samples;++sx){
                glow+=intensity((i+(sx+.5f)/samples)*dx-720.f*.52f,
                                (j+(sy+.5f)/samples)*dy-126.f);
            }
            glow/=samples*samples;
            // Premultiplied BGRA. Empty pixels contribute nothing to the canvas.
            const DWORD alpha=std::min(255,int(239*glow));
            bitmap[j*span+i]=(alpha<<24)|RGB(alpha,std::min(255,int(223*glow)),std::min(255,int(126*glow)));
        }
        if(art.image)DeleteObject(art.image);
        art.image=image;
        art.width=span;
    }
    const auto source=CreateCompatibleDC(dc);
    if(!source)return;
    const auto previous=SelectObject(source,art.image);
    AlphaBlend(dc,r.right-title.left-span,caption.top,span,height,source,0,0,span,height,
        BLENDFUNCTION{AC_SRC_OVER,0,255,AC_SRC_ALPHA});
    SelectObject(source,previous);
    DeleteDC(source);
}
inline LRESULT CALLBACK Procedure(HWND control,UINT message,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR kind){
    if(message==WM_PAINT || message==WM_PRINTCLIENT){
        PAINTSTRUCT paint{};const auto dc=message==WM_PAINT?BeginPaint(control,&paint):reinterpret_cast<HDC>(w);
        if(kind==1){
            RECT bounds;GetClientRect(control,&bounds);
            auto buffer=CreateCompatibleDC(dc);
            auto bitmap=CreateCompatibleBitmap(dc,bounds.right,bounds.bottom);
            auto previous=SelectObject(buffer,bitmap);
            PaintButton(control,buffer);
            BitBlt(dc,0,0,bounds.right,bounds.bottom,buffer,0,0,SRCCOPY);
            SelectObject(buffer,previous);DeleteObject(bitmap);DeleteDC(buffer);
        }else PaintCanvas(control,dc);
        if(message==WM_PAINT)EndPaint(control,&paint);return 0;
    }
    if(message==WM_ERASEBKGND)return 1;
    if(kind==1 && message==WM_SETCURSOR && IsWindowEnabled(control)){
        SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;
    }
    if(kind==1 && message==WM_MOUSEMOVE && !GetPropW(control,L"RenderEngineHover")){
        SetPropW(control,L"RenderEngineHover",reinterpret_cast<HANDLE>(1));
        TRACKMOUSEEVENT tracking{sizeof(tracking),TME_LEAVE,control,0};TrackMouseEvent(&tracking);InvalidateRect(control,nullptr,FALSE);
    }
    if(message==WM_MOUSELEAVE){RemovePropW(control,L"RenderEngineHover");InvalidateRect(control,nullptr,FALSE);}
    const auto result=DefSubclassProc(control,message,w,l);
    if(message==WM_SETFOCUS || message==WM_KILLFOCUS || message==WM_ENABLE || message==BM_SETSTATE || message==WM_SETTEXT)
        InvalidateRect(control,nullptr,FALSE);
    if(message==WM_NCDESTROY)RemovePropW(control,L"RenderEngineHover");
    return result;
}
inline void Button(HWND control){SetWindowSubclass(control,Procedure,0x5245,1);}
inline void Canvas(HWND control){SetWindowSubclass(control,Procedure,0x5245,2);}
inline bool DrawList(const DRAWITEMSTRUCT* item){
    if(!item || item->CtlType!=ODT_LISTBOX)return false;
    const auto control=item->hwndItem;Fill(item->hDC,item->rcItem,Panel);
    if(item->itemID==static_cast<UINT>(-1))return true;
    RECT rect=item->rcItem;InflateRect(&rect,-Px(control,3),-Px(control,2));
    const bool selected=(item->itemState&ODS_SELECTED)!=0;
    const bool quantum=GetDlgCtrlID(control)==3020;
    const COLORREF accent=quantum?Violet:Accent;
    if(selected){
        Rounded(item->hDC,rect,quantum?RGB(44,37,72):RGB(23,55,63),
            quantum?RGB(78,66,112):RGB(35,83,91),Px(control,9));
        const int pad=Px(control,6);
        Fill(item->hDC,{rect.left+pad,rect.top+pad,rect.left+pad+Px(control,2),rect.bottom-pad},accent);
    }
    const auto length=SendMessageW(control,LB_GETTEXTLEN,item->itemID,0);
    if(length<0)return true;
    std::wstring text(static_cast<size_t>(length)+1,L'\0');SendMessageW(control,LB_GETTEXT,item->itemID,reinterpret_cast<LPARAM>(text.data()));text.resize(length);
    rect.left+=Px(control,16);rect.right-=Px(control,12);
    TextAt(item->hDC,control,text,rect,13,selected?accent:Text,selected?FW_SEMIBOLD:FW_NORMAL,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);
    if(item->itemState&ODS_FOCUS){RECT focus=item->rcItem;InflateRect(&focus,-2,-2);DrawFocusRect(item->hDC,&focus);}
    return true;
}
inline void DarkTitle(HWND window){
    const BOOL dark=TRUE;DwmSetWindowAttribute(window,DWMWA_USE_IMMERSIVE_DARK_MODE,&dark,sizeof(dark));
    const COLORREF color=Background;DwmSetWindowAttribute(window,DWMWA_CAPTION_COLOR,&color,sizeof(color));
}
}
#endif
