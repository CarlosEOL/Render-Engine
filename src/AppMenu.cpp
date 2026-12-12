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
    add(L"BUTTON", L"Planetorium\nExplore celestial systems", 3010, BS_MULTILINE | WS_TABSTOP);
    add(L"BUTTON", L"Quantum Simulation\nExplore particle states", 3011, BS_MULTILINE | WS_TABSTOP);
    // Destination previews come from the same renderer as the simulation.
    add(L"BUTTON", L"Solar System - 1:1 scale\nSun, eight planets, moons, dwarf planets and asteroids", 3012,
        BS_MULTILINE | WS_TABSTOP);
    add(L"BUTTON", L"Gargantua system\nMiller, Mann, Edmunds and spacecraft", 3013, BS_MULTILINE | WS_TABSTOP);
    add(L"STATIC",L"Press G to travel to a selected object. Space pauses time.",3003,SS_LEFT);
    wchar_t executable[32768];
    const auto length=GetModuleFileNameW(nullptr,executable,32768);
    if(length && length<32768){
        const auto root=std::filesystem::path(executable).parent_path()/"assets/ui";
        const char* files[]={"laboratories.png","saturn-rings.png","gargantua-cinematic-hdr.png"};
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
                          (page == Page::Planetorium && (id == 3012 || id == 3013 || id == 3003)) ||
                          (page == Page::Quantum && (id == 3020 || id == 3021 || id == 3014)) ||
                          (page != Page::Home && id == 3015);
        ShowWindow(static_cast<HWND>(control), show ? SW_SHOW : SW_HIDE);
    }
    SetDlgItemTextW(window,3005,page==Page::Home?L"SIMULATION LABORATORY":
        page==Page::Planetorium?L"PLANETORIUM":L"QUANTUM SIMULATION");
    SetDlgItemTextW(window,3001,page==Page::Home?L"Render Engine":
        page==Page::Planetorium?L"Choose a system":L"Quantum states");
    SetDlgItemTextW(window,3002,page==Page::Home?L"Choose a simulation to begin.":
        page==Page::Planetorium?L"Start in the Solar System or explore the worlds orbiting Gargantua.":
        L"Choose a state. Brightness shows probability density and color shows phase.");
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
    const float scale = GetDpiForWindow(window) / 96.0f;
    const auto px=[&](int n){return UiTheme::Px(window,n);};
    const int w=std::max(2,std::min(width-32,px(1024)));
    const bool compact=height<690*scale || w<px(800);
    const int x=(width-w)/2;
    const int top=std::max(px(10),(height-px(compact?494:604))/2);
    const auto place = [&](int id, int dx, int dy, int cw, int ch) {
        MoveWindow(GetDlgItem(window, id), x + dx, top + dy, cw, ch, TRUE);
    };
    MoveWindow(GetDlgItem(window, 3000), 0, 0, width, height, TRUE);
    SendDlgItemMessageW(window,3001,WM_SETFONT,reinterpret_cast<WPARAM>(
        UiTheme::Font(window,compact?32:46,FW_SEMIBOLD)),TRUE);
    place(3005,0,0,w,px(20));
    place(3001,0,px(24),w,px(compact?45:63));
    place(3002,0,px(compact?75:94),w,px(42));
    const int gap=px(compact?16:24),half=std::max(1,(w-gap)/2);
    const int y=px(compact?118:154);
    const int footer=page==Page::Home?px(16):px(compact?72:94);
    const int content=std::max(px(98),height-top-y-footer);
    const int cardHeight=std::min(px(compact?286:346),content);
    for(int id:{3010,3012})place(id,0,y,half,cardHeight);
    for(int id:{3011,3013})place(id,half+gap,y,half,cardHeight);
    place(3003,px(145),y+cardHeight+px(33),std::max(1,w-px(145)),px(30));
    ShowWindow(GetDlgItem(window,3003),visible && page==Page::Planetorium && !compact?SW_SHOW:SW_HIDE);
    const int listHeight=std::min(px(352),content);
    place(3020,0,y,half,listHeight);
    place(3021,half+gap,y,half,listHeight);
    RECT inset{px(18),px(14),half-px(18),listHeight-px(14)};
    SendDlgItemMessageW(window,3021,EM_SETRECT,0,reinterpret_cast<LPARAM>(&inset));
    place(3014,half+gap,y+listHeight+px(16),half,px(40));
    place(3015,0,y+(page==Page::Quantum?listHeight+px(16):cardHeight+px(compact?16:24)),
        std::min(half,px(122)),px(40));
    InvalidateRect(window, nullptr, TRUE);
}

int AppMenu::SelectedQuantum() const
{
    return static_cast<int>(SendDlgItemMessageW(static_cast<HWND>(parent), 3020, LB_GETCURSEL, 0, 0));
}
void AppMenu::SetQuantumInformation(const std::string &text)
{
    SetDlgItemTextA(static_cast<HWND>(parent), 3021, text.c_str());
}
void *AppMenu::ControlColor(void *dc,int id) const
{
    const auto color=id==3005?(page==Page::Quantum?UiTheme::Violet:UiTheme::Accent):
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
