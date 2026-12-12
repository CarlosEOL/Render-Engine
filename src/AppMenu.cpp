#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "AppMenu.h"
#include <algorithm>
#include <windows.h>
#include "UiTheme.h"
#include "stb_image.h"
#include <filesystem>

void AppMenu::Create(void *nativeParent, const std::vector<std::string> &names)
{
    parent = nativeParent;
    const auto window = static_cast<HWND>(parent);
    menu=GetMenu(window);
    UiTheme::DarkTitle(window);
    const UINT dpi = GetDpiForWindow(window);
    font = CreateFontW(-MulDiv(12, dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    panelBrush=CreateSolidBrush(UiTheme::Panel);
    brush = CreateSolidBrush(UiTheme::Background);
    SetWindowLongPtrW(window, GWL_STYLE, GetWindowLongPtrW(window, GWL_STYLE) | WS_CLIPCHILDREN);
    const auto add = [&](const wchar_t *type, const wchar_t *text, int id, DWORD style = 0) {
        const HWND control =
            CreateWindowExW(0, type, text, WS_CHILD | style, 0, 0, 0, 0, window,
                            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        controls.push_back(control);
        if(std::wstring(type)==L"BUTTON")UiTheme::Button(control);
    };
    add(L"STATIC", L"", 3000);
    UiTheme::Canvas(GetDlgItem(window,3000));
    add(L"STATIC", L"Render Engine", 3001, SS_LEFT);
    add(L"STATIC", L"", 3002, SS_LEFT);
    add(L"STATIC",L"SIMULATION LABORATORY",3005,SS_LEFT);
    SendDlgItemMessageW(window,3005,WM_SETFONT,reinterpret_cast<WPARAM>(UiTheme::Font(window,11,FW_SEMIBOLD)),TRUE);
    add(L"BUTTON", L"Planetorium\nFly between stars, land on planets and explore on foot.", 3010, BS_MULTILINE | WS_TABSTOP);
    add(L"BUTTON", L"Quantum Simulation\nWatch wave functions evolve in real time.", 3011, BS_MULTILINE | WS_TABSTOP);
    // Destination previews come from the same renderer as the simulation.
    add(L"BUTTON", L"Solar System\nExplore eight planets, their moons and the asteroid belt at 1:1 scale.", 3012,
        BS_MULTILINE | WS_TABSTOP);
    add(L"BUTTON", L"Gargantua system\nVisit Miller, Mann and Edmunds or approach the event horizon.", 3013, BS_MULTILINE | WS_TABSTOP);
    add(L"STATIC",L"",3003,SS_LEFT);
    add(L"STATIC",L"",3004,SS_LEFT | SS_ENDELLIPSIS);
    wchar_t executable[32768];
    const auto length=GetModuleFileNameW(nullptr,executable,32768);
    if(length && length<32768){
        const auto root=std::filesystem::path(executable).parent_path()/"assets/ui";
        const char* files[]={"laboratories.png","corona-sun.png","gargantua-cinematic-hdr.png"};
        stbi_set_flip_vertically_on_load(false);
        for(int i=0;i<3;++i){
            int w=0,h=0;
            auto* image=stbi_load((root/files[i]).string().c_str(),&w,&h,nullptr,4);
            if(!image)continue;
            BITMAPINFO info{};
            auto& header=info.bmiHeader;
            header.biSize=sizeof(header);header.biWidth=w;header.biHeight=-h;
            header.biPlanes=1;header.biBitCount=32;header.biCompression=BI_RGB;
            unsigned char* pixels=nullptr;
            artBitmap[i]=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,reinterpret_cast<void**>(&pixels),nullptr,0);
            if(pixels){
                for(size_t j=0;j<static_cast<size_t>(w)*h;++j){
                    pixels[j*4]=image[j*4+2];pixels[j*4+1]=image[j*4+1];
                    pixels[j*4+2]=image[j*4];pixels[j*4+3]=255;
                }
                for(int id=i?3011+i:3010;id<=3011+i;++id)
                    SetPropW(GetDlgItem(window,id),L"RenderEngineCardArt",static_cast<HANDLE>(artBitmap[i]));
            }
            stbi_image_free(image);
        }
        stbi_set_flip_vertically_on_load(true);
    }
    add(L"LISTBOX", L"", 3020, WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | WS_TABSTOP);
    SendDlgItemMessageW(window,3020,LB_SETITEMHEIGHT,0,UiTheme::Px(window,35));
    for (const auto &name : names)
        SendDlgItemMessageA(window, 3020, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name.c_str()));
    SendDlgItemMessageW(window, 3020, LB_SETCURSEL, 0, 0);
    add(L"EDIT", L"", 3021, ES_READONLY | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL);
    add(L"BUTTON", L"Open selected state", 3014, WS_TABSTOP);
    add(L"BUTTON", L"Back", 3015, WS_TABSTOP);
    Show(Page::Home);
}

void AppMenu::Show(Page next)
{
    visible = true;
    page = next;
    const auto window = static_cast<HWND>(parent);
    if(GetMenu(window)){SetMenu(window,nullptr);DrawMenuBar(window);}
    for (auto control : controls)
    {
        const int id = GetDlgCtrlID(static_cast<HWND>(control));
        const bool common = id <= 3002 || id==3005;
        const bool show = common || (page == Page::Home && (id == 3010 || id == 3011)) ||
                          (page == Page::Planetorium && (id == 3012 || id == 3013)) ||
                          (page == Page::Quantum && (id == 3020 || id == 3021 || id == 3014 || id==3004)) ||
                          (page != Page::Home && id == 3015);
        ShowWindow(static_cast<HWND>(control), show ? SW_SHOW : SW_HIDE);
    }
    SetDlgItemTextW(window,3005,page==Page::Home?L"SIMULATION LABORATORY":
        page==Page::Planetorium?L"PLANETORIUM":L"QUANTUM SIMULATION");
    SetDlgItemTextW(window,3001,page==Page::Home?L"Render Engine":
        page==Page::Planetorium?L"Choose a system":L"Quantum states");
    SetDlgItemTextW(window,3002,page==Page::Home?L"Choose a simulation to begin.":
        page==Page::Planetorium?L"Choose where to start your flight.":
        L"Brightness shows probability density. Color shows phase.");
    SetDlgItemTextW(window,3003,page==Page::Home?
        L"\u2190   \u2192    Select          Enter    Open          F11    Fullscreen":
        L"Press G to travel to a selected object. Space pauses time.");
    RECT rect;
    GetClientRect(window, &rect);
    Resize(rect.right, rect.bottom);
    SetFocus(GetDlgItem(window, page == Page::Home ? 3010 : page == Page::Planetorium ? 3012 : 3020));
    if(page==Page::Quantum){
        SendDlgItemMessageW(window,3020,LB_SETITEMHEIGHT,0,UiTheme::Px(window,35));
        SendDlgItemMessageW(window,3020,LB_SETTOPINDEX,std::max(0,SelectedQuantum()),0);
    }
    RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_ERASE|RDW_UPDATENOW);
}

void AppMenu::Hide()
{
    visible = false;
    for (auto control : controls)
        ShowWindow(static_cast<HWND>(control), SW_HIDE);
    if(parent && menu && !GetMenu(static_cast<HWND>(parent))){SetMenu(static_cast<HWND>(parent),static_cast<HMENU>(menu));DrawMenuBar(static_cast<HWND>(parent));}
}

void AppMenu::Resize(int width, int height)
{
    if (!parent)
        return;
    const auto window = static_cast<HWND>(parent);
    const auto px=[&](int n){return UiTheme::Px(window,n);};
    const int w=std::max(2,std::min(width-2*px(20),px(1032)));
    const bool compact=height<px(656) || w<px(800);
    const bool shortLayout=height<px(465) || w<px(540);
    const int x=(width-w)/2;
    const int gap=px(compact?14:24),half=std::max(1,(w-gap)/2);
    const int y=px(shortLayout?95:compact?120:152);
    const int footer=px(shortLayout?51:compact?63:82);
    const int content=std::max(px(55),std::min(px(compact?288:362),height-y-footer-px(20)));
    const int top=std::max(px(6),(height-y-content-footer)/2);
    const auto place = [&](int id, int dx, int dy, int cw, int ch) {
        MoveWindow(GetDlgItem(window, id), x + dx, top + dy, cw, ch, TRUE);
    };
    MoveWindow(GetDlgItem(window, 3000), 0, 0, width, height, TRUE);
    const auto setFont=[&](int id,int size,int weight){
        SendDlgItemMessageW(window,id,WM_SETFONT,reinterpret_cast<WPARAM>(
            UiTheme::Font(window,size,weight)),TRUE);
    };
    setFont(3005,11,FW_SEMIBOLD);
    setFont(3001,shortLayout?26:compact?33:46,FW_SEMIBOLD);
    setFont(3002,compact?13:16,FW_NORMAL);
    setFont(3003,13,FW_NORMAL);
    setFont(3004,compact?14:17,FW_SEMIBOLD);
    setFont(3021,compact?14:16,FW_NORMAL);
    const int heading=shortLayout?w:std::max(w*3/5,px(350));
    place(3005,0,0,heading,px(18));
    place(3001,0,px(shortLayout?18:22),heading,px(shortLayout?34:compact?45:63));
    place(3002,0,px(shortLayout?55:compact?70:92),heading,px(38));
    for(int id:{3010,3012})place(id,0,y,half,content);
    for(int id:{3011,3013})place(id,half+gap,y,half,content);
    const int footerY=y+content+px(shortLayout?10:compact?16:22);
    const int buttonHeight=px(shortLayout?33:40);
    const int hintX=page==Page::Home?0:px(145);
    place(3003,hintX,footerY+px(10),std::max(1,w-hintX),px(24));
    ShowWindow(GetDlgItem(window,3003),visible && (page==Page::Home ||
        (page==Page::Planetorium && w>=px(560)))?SW_SHOW:SW_HIDE);
    const int caption=px(compact?34:44);
    place(3020,0,y,half,content);
    place(3004,half+gap,y,half,caption);
    place(3021,half+gap,y+caption,half,content-caption);
    RECT inset{px(16),px(12),half-px(16),content-caption-px(12)};
    SendDlgItemMessageW(window,3021,EM_SETRECT,0,reinterpret_cast<LPARAM>(&inset));
    place(3014,half+gap,footerY,half,buttonHeight);
    place(3015,0,footerY,std::min(half,px(122)),buttonHeight);
    InvalidateRect(window, nullptr, TRUE);
}

int AppMenu::SelectedQuantum() const
{
    return static_cast<int>(SendDlgItemMessageW(static_cast<HWND>(parent), 3020, LB_GETCURSEL, 0, 0));
}
void AppMenu::SetQuantumInformation(const std::string &text)
{
    auto window=static_cast<HWND>(parent);
    auto list=GetDlgItem(window,3020);
    const auto selection=SelectedQuantum();
    const auto count=SendMessageW(list,LB_GETTEXTLEN,selection,0);
    if(count>=0){
        std::wstring name(static_cast<size_t>(count)+1,L'\0');
        SendMessageW(list,LB_GETTEXT,selection,reinterpret_cast<LPARAM>(name.data()));
        SetDlgItemTextW(window,3004,name.c_str());
    }
    SetDlgItemTextA(window,3021,text.c_str());
}
void *AppMenu::ControlColor(void *dc,int id) const
{
    const auto color=id==3005 || id==3004?(page==Page::Quantum?UiTheme::Violet:UiTheme::Accent):
        (id==3002 || id==3003)?UiTheme::Muted:UiTheme::Text;
    SetTextColor(static_cast<HDC>(dc),color);
    const bool panel=id==3020 || id==3021;
    SetBkColor(static_cast<HDC>(dc),panel?UiTheme::Panel:UiTheme::Background);
    return panel?panelBrush:brush;
}
void AppMenu::Release()
{
    for (auto control : controls)
        DestroyWindow(static_cast<HWND>(control));
    controls.clear();
    for(auto& art:artBitmap){if(art)DeleteObject(static_cast<HBITMAP>(art));art=nullptr;}
    for (auto object : {font, panelBrush, brush})
        if (object)
            DeleteObject(static_cast<HGDIOBJ>(object));
    parent = font = panelBrush = brush = nullptr;
}
