#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <richedit.h>
#endif
#include "ControlsPanel.h"
#include "UiTheme.h"
#ifdef _WIN32
namespace {
constexpr wchar_t controls[]=L"DEFAULT KEYS    Change them in Settings > Keybinds\r\n\r\nFLIGHT\r\n\r\nW A S D  Move     Hold Space / Ctrl  Rise / descend\r\nQ / E  Roll     RMB  Look around\r\nWheel  Adjust free camera speed\r\nCtrl + Wheel / Ctrl + [ ]  Star magnitude limit\r\n[ / ]  Halve / double free camera speed\r\nShift + RMB  Zoom     MMB  Reset zoom\r\n\r\nSELECTION & NAVIGATION\r\n\r\nClick  Select object or clear on empty space\r\nG  Go to    Esc  Stop flight    Home  Overview\r\nL  Land / lift off\r\nPlayer > Astronaut Mode  Toggle on land or in space\r\nV  Switch camera\r\nCtrl + V  Cycle astronaut model     Alt + V  Toggle visor\r\nChanging pod  E preview / equip, arrows select\r\nCtrl + Alt + V  Enter / leave astronaut mode\r\nWASD  Walk / swim    Shift  Faster\r\n"
    L"\r\nEQUIPMENT\r\n\r\nAim at your gear within reach or hold it in your hand\r\n"
    L"Hold F  Open the interaction menu\r\n"
    L"Wheel  Select    LMB  Confirm    Release F  Cancel\r\n"
    L"Pick up, stow, drop or open your suit inventory\r\n"
    L"Works on land, in water, on station concourses, during EVA\r\n"
    L"and aboard ships where you have clearance\r\n"
    L"Tap F  Pick up / stow    E  Pick up / drop on a planet\r\n"
    L"Tap F with a portable import in hand to drop it\r\n"
    L"Equipped gear  Hold RMB to aim   Esc to release mouse\r\nN  Attachments    Tab  Search #attachment\r\n"
    L"Tab > Equipment  Ship catalogue    Hold F to read all 17 entries\r\n"
    L"Tab > Equipment  Search #blaster for Prism, Nova or Echo\r\n"
    L"Search #magazine for matching collectibles on hip slots 3 and 4\r\n"
    L"Search #burst for Shock, Cling or Flashbang on leg slots 5 and 6\r\n"
    L"Flashbang triggers a brief visual effect without damage.\r\n"
    L"\r\nMOVEMENT AND INTERACTIONS\r\n\r\nSpace / J  Jump     X  Fall or get up\r\nImpacts at 20 km/h or faster cause ragdoll\r\nC  Flight pack / automatic descent brake\r\nHold F  Nearby actions    Wheel  Select    LMB  Confirm\r\nHold F  Carry on back or shoulder / set down\r\nX  Release carry from either side\r\nE  Board at the ramp while carrying a player\r\nCtrl / Space  Dive / rise     Wheel  Camera distance\r\nShift + F / T  Follow position\r\nShift + R  Follow rotation\r\nShift + L  Look at planet\r\nF8  Cycle vehicle interiors / free flight\r\nCockpit  Look around while seated    Home  Exit\r\n"
    L"\r\nCOMPANIONS\r\n\r\nHold Tab  Search baby and select a boy or girl\r\nClick / Enter  Adopt an NPC (one companion per player)\r\nN  Scan wildlife as an adult / check companion status\r\nShift + N  Cancel incubation / release companion\r\nHold F  Commands while carrying or facing your companion\r\nWheel  Select    LMB  Confirm    Release F / RMB  Cancel\r\nOn foot or aboard  Pick up, Set down, Follow, Stay\r\nAboard while carrying  Look down and hold F or use Shift + F\r\nFind food  Fallen mammals on the surface\r\nHunt  Live adult wild mammals on the surface\r\n"
    L"\r\nPLAYER INTERACTIONS\r\n\r\nFace a standing player within 2.5 m on dry ground or the same ship deck.\r\nHold F  Scroll to choose, then left-click to request\r\nHold hands  The requester leads\r\nKiss / Procreate  Both avatars must be adults\r\nHold F  Accept or decline within 12 seconds\r\nHold F  Either player can let go or stop\r\nCompleting Procreate gives the requester a human baby if their companion slot is free.\r\n"
    L"\r\nSPACECRAFT\r\n\r\nP  Spawn Explorer / leave current ship\r\nE  Board at the rear of a parked ship\r\nHold F  Open or close doors and enable or disable the ramp\r\n"
    L"Equip a space suit for EVA, magnetic boots and automatic descent braking.\r\n"
    L"Low gravity   Match speed near hull   C pack off to lock boots\r\n"
    L"WASD walk   Space push off hull   C resume flight\r\n"
    L"Artificial gravity starts off. Parked ships use local gravity.\r\n"
    L"Free fall or orbit   C pack   Mouse turn   Q / R roll inside   Q / E outside\r\n"
    L"Approach the pilot chair on the lower flight deck, walking or floating.\r\n"
    L"E  Sit down, or hold F and select Sit at helm\r\n"
    L"Once seated  Hold F and click Flight control on the centre display\r\n"
    L"E  Stand up before taking control\r\n"
    L"While piloting  Hold Y or hold F and click Exit seat\r\n"
    L"Powered ships project flight instruments at the helm.\r\n"
    L"Hold F  Use the three cockpit panels\r\n"
    L"Crew  Mouse to look around in a seat or bed    V  Switch view\r\n"
    L"Left  Power or flight mode, gravity, sticks and Rename ship (owner)\r\n"
    L"Centre  Seat, landing gear, auto land and FTL on equipped ships\r\nShift+G  Extend or retract landing gear while piloting\r\n"
    L"Right  Doors, ramp, ship markers and docking\r\n"
    L"Hold F  Drag the amber grip to move or the cyan grip to steer\r\n"
    L"Hold F  Click FTL, choose a destination and click Burn\r\n"
    L"Upper bridge  E at captain chair, or stand at a side console\r\nEndurance mission  Stay standing at a console\r\n"
    L"Hold F  Click Flight control at a forward console\r\n"
    L"Zero G    C pack    WASD thrust    Space / Ctrl rise / descend\r\nLuxury cabin   Hold F at tables or the galley\r\nBeds and bunks  Aim at a mattress and press E or hold F\r\nE, Space or WASD  Wake up\r\nWalk off the open ramp to drop during flight\r\nF  Use target    Hold F + click  Select control\r\nE  Interact on foot\r\nAlt+R  Flight ready     U  Toggle power\r\nWASD  Walk on board     X  Fall / get up\r\nSpace / Ctrl  Lift / descend    W / S  Forward / reverse\r\nA / D  Strafe   Q / E  Roll   Shift  Boost\r\nHold Alt  Free look     Backspace  Brake\r\nCtrl + M  Toggle chase camera ship markers\r\nPilot   L  Land    O  Orbit    X  Escape\r\nV  Switch camera     Shift + V  Leave controls\r\nC  Toggle inertial flight (float freely)\r\nN  Approach   Wheel  Manual thrust 0-100%\r\nAlt + Wheel  Chase zoom / assisted speed limit\r\nC  Resume assist and protect low orbits\r\n"
    L"\r\nVESPER AND KESTREL\r\n\r\n"
    L"Sight  Tracks the ship nearest the reticle\r\n"
    L"T  Pin target / resume scanning\r\n"
    L"Aim at the lead circle when both ships are flying.\r\n"
    L"Hold J or captured LMB  Fire paired pulses\r\n"
    L"Solo  Hold Tab and choose Practice ship to start or reset\r\n"
    L"Airborne  Moving Vesper    Grounded  Stationary Explorer\r\n"
    L"\r\nDOCKING\r\n\r\nTab > Spacecraft  Search #dock for all flyable ships\r\nFly at least 55 m up. Close doors and retract ramps.\r\nAim for 19-180 m apart and at most 12 m/s relative speed.\r\nHold F at helm  Dock nearest / Cancel docking / Undock\r\nAlt+D  Manual dock / release    Alt+Shift+D  Auto dock if equipped\r\nHold Y  Leave controls once docked\r\nF or E  Ride the docking lift at a floor port\r\nOwner popup  Alt+Y accept / Alt+N decline within 30 s\r\nHold F at the inside door panel to accept or decline\r\nChat  /dock accept or /dock decline\r\nPorts open automatically. Owners share access while docked.\r\n"
    L"Centre display  Choose Docked pair to fly both ships\r\n"
    L"Off-centre thrust can turn the pair. Each ship uses its own fuel to counter the turn.\r\n"
    L"C  Switch between assisted and inertial flight at either helm\r\n"
    L"\r\nSPACE STATIONS\r\n\r\n"
    L"Tab > Stations  Deploy from free orbit, EVA or an undocked ship\r\n"
    L"Alt+E  Enter the hub from EVA    F / E / Y  Use a docked ship's airlock\r\n"
    L"F  Use counter    W/S  Browse    Enter  Confirm    V  Inspect suit\r\n"
    L"Walk into a numbered door or press F / E / Y to board a ship    Alt+E  EVA\r\n"
    L"LMB  Deploy now    RMB  Preview a hologram\r\n"
    L"Aim at a free port to attach or into open space to deploy separately.\r\n"
    L"In EVA or free orbit, look at your hub or module.\r\n"
    L"Alt+D  Release it or attach it to the closest free port within 1,200 m\r\n"
    L"At the helm, approach within 180 m of a free port at 12 m/s or less relative speed.\r\n"
    L"Alt+D  Begin or cancel guided approach, or release a moored ship\r\n"
    L"Up to 13 station parts per player share 20 slots with ships and vehicles.\r\n"
    L"\r\nVEHICLES AND CARGO\r\n\r\nHold either Alt  Look around while riding\r\nDrop OBJ, FBX or ZIP  Preview a prop\r\nEnter  Import or publish    Esc  Cancel\r\nHold Tab  Spawn menu    Search #custom for imports\r\nClick search or type to keep the menu open\r\nTab / Esc  Close pinned menu    Wheel  Scroll\r\nType  Search by name or #tag\r\nLMB  Spawn now    Star  Toggle favorite\r\nRMB  Preview a ship in space or on land, or a prop on deck\r\nShip clearance required to place props on board\r\nLook  Aim hologram    LMB  Place    RMB / Esc  Cancel\r\nArrows  Select    Enter  Spawn and close\r\nI  Lower or raise the cargo ramp on a parked carrier\r\nM  Astronaut map    Alt+M  Planet / system view\r\nShift+M  Pack unused vehicles\r\nZ  Undo latest spawn    Ship limits  10 landed / 3 in space\r\nE  Drive / exit, push cargo, pick up or drop\r\nShift + E  Use baby seat in a compatible rover\r\nF  Use target    Hold F + click  Choose action\r\nSpace  Brake    I  Inventory    Q  Stow\r\n\r\nMULTIPLAYER\r\n\r\nEnter  Session chat or send     Esc  Cancel chat\r\n/name Nova    /players    /tp Nova    /help\r\nShift+Enter  Party chat    /p or /party  Fleet only\r\n/fleet  Show members and ship counts\r\n/fleet join Nova  Join with your ships    /fleet leave  Leave\r\nF12  Toggle boarding announcements for your suit\r\nCtrl + J  Meet next explorer\r\nVisitors may board through open doors.\r\nE  Open the exit from inside    Hold F  Extend the ramp\r\nSeats, controls and amenities require clearance.\r\nShift+E  Request crew access at the reader with a keycard\r\nOwner  Page Up approve / Page Down decline / Shift+E revoke\r\nHost  < / >  1x to 1000x, no pause\r\n\r\nMARKET AND MODERATORS\r\n\r\nMultiplayer > Market  Balance, prices and ship numbers\r\n/balance  Check credits and tokens    /market  Sale help\r\n/sell held  Sell the mineral or weapon in hand\r\n/sell iron 2 10  Sell 10 kg of iron from ship #2\r\n/sell ore 2  Sell all ore in ship #2\r\n/sell ship 2  Sell your empty, parked ship #2\r\nHost  Multiplayer > Server Management > Add Moderators\r\nHost or moderator  /addcurrency credits Nova 500\r\nUse credits or tokens and a player name or number.\r\n\r\nTIME & DISPLAY\r\n\r\nTap Space  Play / pause     < / >  Time rate\r\nF1  System overview     Shift + F1  Wireframe\r\nF2  Orbit paths     Shift + F2  Object information\r\nF3  Find object     Shift + F3  Nearby systems\r\nF4  All systems     Shift + F4  Current system\r\nF5  Object editor     F6  Photon samples\r\nF9  Controls     F10  Main menu\r\nF11  Toggle fullscreen\r\nK  Flashlight / helmet lights    View menu for settings\r\nView  Exposure and lenses\r\nSettings > Performance  Graphics, resolution and FPS\r\n\r\nQUANTUM\r\n\r\nCtrl + R  Restart state     Home  Frame state\r\nTap Space  Play / pause     < / >  Time rate\r\nFlight and look controls rotate the 3D view.\r\n\r\nF9 or Esc closes this panel.";
}
struct ControlsPanelWin32 {
    static void Layout(HWND window){
        const auto edit=GetDlgItem(window,1);
        if(!edit)return;
        const int pad=UiTheme::Px(window,18),top=UiTheme::Px(window,66);
        RECT bounds{};
        GetClientRect(window,&bounds);
        MoveWindow(edit,pad,top,std::max(1L,bounds.right-pad*2),std::max(1L,bounds.bottom-top-pad),TRUE);
        GetClientRect(edit,&bounds);
        InflateRect(&bounds,-pad,-UiTheme::Px(window,12));
        SendMessageW(edit,EM_SETRECT,0,reinterpret_cast<LPARAM>(&bounds));
    }
    static void FormatShortcuts(HWND edit){
        // Keep a single selectable document for keyboard and screen-reader
        // navigation. Rich Edit counts CRLF as one position in a selection.
        SendMessageW(edit,WM_SETREDRAW,FALSE,0);
        SendMessageW(edit,EM_SETBKGNDCOLOR,0,UiTheme::Panel);
        auto style=[&](LONG first,LONG end,COLORREF color,bool bold){
            CHARRANGE range{first,end};
            SendMessageW(edit,EM_EXSETSEL,0,reinterpret_cast<LPARAM>(&range));
            CHARFORMAT2W format{};
            format.cbSize=sizeof(format);
            format.dwMask=CFM_COLOR|CFM_BOLD;
            format.dwEffects=bold?CFE_BOLD:0;
            format.crTextColor=color;
            SendMessageW(edit,EM_SETCHARFORMAT,SCF_SELECTION,reinterpret_cast<LPARAM>(&format));
        };
        style(0,-1,UiTheme::Text,false);
        PARAFORMAT2 paragraph{};
        paragraph.cbSize=sizeof(paragraph);
        paragraph.dwMask=PFM_SPACEAFTER;
        paragraph.dySpaceAfter=55;
        SendMessageW(edit,EM_SETPARAFORMAT,0,reinterpret_cast<LPARAM>(&paragraph));
        std::wstring document=controls;
        document.erase(std::remove(document.begin(),document.end(),L'\n'),document.end());
        for(size_t line=0;line<document.size();){
            const auto end=document.find(L'\r',line);
            const auto row=document.substr(line,end-line);
            if(!row.empty() && row.find_first_of(L"abcdefghijklmnopqrstuvwxyz")==std::wstring::npos)
                style(LONG(line),LONG(line+row.size()),UiTheme::Accent,true);
            else {
                // Double spaces separate each key from its description.
                for(size_t start=0;start<row.size();){
                    const auto split=row.find(L"  ",start);
                    if(split==std::wstring::npos)break;
                    style(LONG(line+start),LONG(line+split),UiTheme::Violet,true);
                    const auto next=row.find(L"    ",split+2);
                    if(next==std::wstring::npos)break;
                    start=row.find_first_not_of(L' ',next);
                }
            }
            if(end==std::wstring::npos)break;
            line=end+1;
        }
        SendMessageW(edit,EM_SETSEL,0,0);
        SendMessageW(edit,EM_SCROLLCARET,0,0);
        SendMessageW(edit,WM_SETREDRAW,TRUE,0);
    }
    static LRESULT CALLBACK Edit(HWND control,UINT message,WPARAM key,LPARAM detail,UINT_PTR,DWORD_PTR data){
        if(message==WM_KEYDOWN && (key==VK_F9 || key==VK_ESCAPE)){reinterpret_cast<ControlsPanel*>(data)->Hide();return 0;}
        return DefSubclassProc(control,message,key,detail);
    }
    static LRESULT CALLBACK Procedure(HWND window,UINT message,WPARAM wParam,LPARAM lParam){
        auto* panel=reinterpret_cast<ControlsPanel*>(GetWindowLongPtrW(window,GWLP_USERDATA));
        if(message==WM_NCCREATE){panel=static_cast<ControlsPanel*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);panel->window=window;SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(panel));}
        if(!panel)return DefWindowProcW(window,message,wParam,lParam);
        if(message==WM_CLOSE || (message==WM_KEYDOWN && (wParam==VK_ESCAPE || wParam==VK_F9))){panel->Hide();return 0;}
        if(message==WM_SIZE){Layout(window);InvalidateRect(window,nullptr,FALSE);return 0;}
        if(message==WM_GETMINMAXINFO){
            reinterpret_cast<MINMAXINFO*>(lParam)->ptMinTrackSize={UiTheme::Px(window,310),UiTheme::Px(window,208)};
            return 0;
        }
        if(message==WM_CTLCOLORSTATIC || message==WM_CTLCOLOREDIT){SetTextColor(reinterpret_cast<HDC>(wParam),UiTheme::Text);SetBkColor(reinterpret_cast<HDC>(wParam),UiTheme::Panel);return reinterpret_cast<LRESULT>(panel->brush);}
        if(message==WM_ERASEBKGND)return 1;
        if(message==WM_PAINT){
            PAINTSTRUCT ps{};auto dc=BeginPaint(window,&ps);
            RECT r;GetClientRect(window,&r);UiTheme::Fill(dc,r,UiTheme::Background);
            InflateRect(&r,-UiTheme::Px(window,18),0);
            r.bottom=UiTheme::Px(window,66);
            UiTheme::TextAt(dc,window,L"Controls",r,22,UiTheme::Text,FW_SEMIBOLD,DT_SINGLELINE|DT_VCENTER);
            UiTheme::TextAt(dc,window,L"F9 or Esc to close",r,12,UiTheme::Muted,FW_NORMAL,DT_RIGHT|DT_SINGLELINE|DT_VCENTER);
            EndPaint(window,&ps);
            return 0;
        }
        return DefWindowProcW(window,message,wParam,lParam);
    }
};
#endif
bool ControlsPanel::Create(void* parent){
    owner=parent;
#ifdef _WIN32
    WNDCLASSW type={};type.lpfnWndProc=ControlsPanelWin32::Procedure;type.hInstance=GetModuleHandleW(nullptr);type.hCursor=LoadCursorW(nullptr,IDC_ARROW);type.lpszClassName=L"RenderEngineControls";
    if(!RegisterClassW(&type) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
    brush=CreateSolidBrush(UiTheme::Panel);
    font=UiFont::Native(-MulDiv(10,GetDpiForWindow(static_cast<HWND>(parent)),72));
    auto native=static_cast<HWND>(parent);
    RECT p;GetWindowRect(native,&p);
    const int width=std::min<int>(p.right-p.left-40,UiTheme::Px(native,510));
    const int height=std::min<int>(p.bottom-p.top-70,UiTheme::Px(native,680));
    window=CreateWindowExW(WS_EX_TOOLWINDOW,type.lpszClassName,L"Controls",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
        p.left+(p.right-p.left-width)/2,p.top+(p.bottom-p.top-height)/2,width,height,native,nullptr,type.hInstance,this);
    if(!window){Release();return false;}
    UiTheme::DarkTitle(static_cast<HWND>(window));
    static const auto richEdit=LoadLibraryExW(L"Msftedit.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    auto createText=[&](const wchar_t* name){
        return CreateWindowExW(0,name,controls,WS_CHILD|WS_VISIBLE|WS_VSCROLL|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL,
            0,0,width,height,static_cast<HWND>(window),reinterpret_cast<HMENU>(1),type.hInstance,nullptr);
    };
    auto edit=richEdit?createText(MSFTEDIT_CLASS):nullptr;
    const bool formatted=edit!=nullptr;
    if(!edit)edit=createText(L"EDIT");
    if(!edit){Release();return false;}
    SendMessageW(edit,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
    ControlsPanelWin32::Layout(static_cast<HWND>(window));
    if(formatted)ControlsPanelWin32::FormatShortcuts(edit);
    SetWindowSubclass(edit,ControlsPanelWin32::Edit,1,reinterpret_cast<DWORD_PTR>(this));
    return true;
#else
    return false;
#endif
}
void ControlsPanel::Toggle(){
#ifdef _WIN32
    if(!window)return;if(IsWindowVisible(static_cast<HWND>(window)))Hide();else{ShowWindow(static_cast<HWND>(window),SW_SHOW);SetFocus(GetDlgItem(static_cast<HWND>(window),1));}
#endif
}
void ControlsPanel::Hide(){
#ifdef _WIN32
    if(window)ShowWindow(static_cast<HWND>(window),SW_HIDE);if(owner)SetFocus(static_cast<HWND>(owner));
#endif
}
void ControlsPanel::Release(){
#ifdef _WIN32
    if(window)DestroyWindow(static_cast<HWND>(window));if(font)DeleteObject(static_cast<HFONT>(font));if(brush)DeleteObject(static_cast<HBRUSH>(brush));
#endif
    window=font=brush=nullptr;
}
