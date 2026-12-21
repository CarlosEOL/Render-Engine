#ifdef _WIN32
#define GLFW_EXPOSE_NATIVE_WIN32
#define WIN32_LEAN_AND_MEAN
#include "UiTheme.h"
#include "WindowManager.h"
#include <GLFW/glfw3native.h>
#include "ServerAddressIds.h"

namespace {
void RefreshEndpoints(HWND dialog,const Multiplayer::Session& session,unsigned short external,bool mapped){
    const auto local=std::to_wstring(session.BoundPort());
    const auto hint=mapped?L"Using internet port "+std::to_wstring(external)+L" forwarded to local port "+local+
        L". Allow both protocols through the host firewall.":
        L"Listening on "+local+L". If needed, forward UDP and TCP on this port to this computer.";
    SetDlgItemTextW(dialog,IDC_PORT_HINT,hint.c_str());
    const auto addresses=session.LocalAddresses();
    SendDlgItemMessageW(dialog,IDC_LAN_ADDRESSES,CB_RESETCONTENT,0,0);
    for(const auto& value:addresses)SendDlgItemMessageA(dialog,IDC_LAN_ADDRESSES,
        CB_ADDSTRING,0,reinterpret_cast<LPARAM>(value.c_str()));
    if(!addresses.empty())SendDlgItemMessageW(dialog,IDC_LAN_ADDRESSES,CB_SETCURSEL,0,0);
    EnableWindow(GetDlgItem(dialog,IDC_COPY_LAN),!addresses.empty());
    EnableWindow(GetDlgItem(dialog,IDC_COPY_PUBLIC),FALSE);
    SetDlgItemTextW(dialog,IDC_PUBLIC_ADDRESS,L"");
}
void ForwardLabel(HWND dialog,const wchar_t* label){
    SendDlgItemMessageW(dialog,IDC_FORWARD_LIST,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label));
}
LRESULT CALLBACK AddressKey(HWND control,UINT message,WPARAM key,LPARAM detail,UINT_PTR,DWORD_PTR){
    const int id=GetDlgCtrlID(control);
    if((id==IDC_LAN_ADDRESSES || id==IDC_FORWARD_LIST) &&
       (message==WM_PAINT || message==WM_PRINT || message==WM_PRINTCLIENT)){
        PAINTSTRUCT paint{};
        HDC dc=message==WM_PAINT?BeginPaint(control,&paint):reinterpret_cast<HDC>(key);
        RECT box{};
        GetClientRect(control,&box);
        const int inset=UiTheme::Px(control,10);
        UiTheme::Fill(dc,box,UiTheme::Background);
        UiTheme::Rounded(dc,box,UiTheme::Raised,GetFocus()==control?UiTheme::Accent:UiTheme::Border,inset);
        InflateRect(&box,-inset,0);
        UiTheme::TextAt(dc,control,L"\u25BE",box,15,UiTheme::Muted,FW_NORMAL,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
        box.right-=2*inset;
        UiTheme::TextAt(dc,control,UiTheme::Label(control),box,13,UiTheme::Text,FW_NORMAL,
            DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);
        if(message==WM_PAINT)EndPaint(control,&paint);
        return 0;
    }
    if(message==WM_KEYDOWN){
        const auto dialog=GetParent(control);
        if(key==VK_ESCAPE || (key==VK_RETURN && GetDlgCtrlID(control)==IDC_JOIN_ADDRESS)){
            PostMessageW(dialog,WM_COMMAND,key==VK_ESCAPE?IDCANCEL:IDOK,0);
            return 0;
        }
        if(key==VK_TAB){
            SetFocus(GetNextDlgTabItem(dialog,control,GetKeyState(VK_SHIFT)<0));
            return 0;
        }
    }
    if(message==WM_CHAR && (key==VK_TAB || key==VK_RETURN || key==VK_ESCAPE))return 0;
    return DefSubclassProc(control,message,key,detail);
}
}

void WindowManager::ShowAddressDialog(bool joining){
    if(!joining && !session.DirectHost()){
        ShowStatusToast("Host a direct IP session first");return;
    }
    if(addressDialog)DestroyWindow(addressDialog);
    SetMouseCaptured(false);
    const auto owner=glfwGetWin32Window(window);
    // Modeless so the host can continue serving simulation and chat packets.
    UiFont::Register();
    addressDialog=CreateDialogParamW(GetModuleHandleW(nullptr),
        MAKEINTRESOURCEW(joining?IDD_JOIN_SERVER:IDD_SERVER_ADDRESSES),owner,
        AddressProcedure,reinterpret_cast<LPARAM>(this));
    if(!addressDialog){ShowStatusToast("Could not open server addresses");return;}
    if(IsWindowVisible(owner)){
        ShowWindow(addressDialog,SW_SHOW);
        SetFocus(GetDlgItem(addressDialog,joining?IDC_JOIN_ADDRESS:IDC_LOOKUP_ADDRESS));
    }
}

INT_PTR CALLBACK WindowManager::AddressProcedure(HWND dialog,UINT message,WPARAM w,LPARAM l){
    auto* manager=reinterpret_cast<WindowManager*>(GetWindowLongPtrW(dialog,DWLP_USER));
    if(message==WM_INITDIALOG){
        manager=reinterpret_cast<WindowManager*>(l);
        SetWindowLongPtrW(dialog,DWLP_USER,l);
        UiTheme::DarkTitle(dialog);
        for(auto child=GetWindow(dialog,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT)){
            wchar_t name[32]{};
            GetClassNameW(child,name,32);
            if(!lstrcmpiW(name,L"Button"))UiTheme::Button(child);
            if(GetWindowLongPtrW(child,GWL_STYLE)&WS_TABSTOP)SetWindowSubclass(child,AddressKey,1,0);
        }
        if(const auto edit=GetDlgItem(dialog,IDC_JOIN_ADDRESS)){
            SendMessageW(edit,EM_SETLIMITTEXT,128,0);
            UiTheme::SearchField(edit,L"192.168.1.10:27840");
        }else{
            UiTheme::SearchField(GetDlgItem(dialog,IDC_PUBLIC_ADDRESS),L"Select Find IP");
            manager->invitePort=manager->session.BoundPort();
            manager->forwardedPorts.clear();
            RefreshEndpoints(dialog,manager->session,manager->invitePort,false);
            manager->routerLookup=manager->session.FindForwards();
            manager->routerDeadline=GetTickCount64()+8000;
            if(manager->routerLookup.valid() && SetTimer(dialog,2,100,nullptr)){
                ForwardLabel(dialog,L"Checking router via UPnP...");
                EnableWindow(GetDlgItem(dialog,IDC_LOOKUP_ADDRESS),FALSE);
            }else ForwardLabel(dialog,L"No matching forward detected");
            SendDlgItemMessageW(dialog,IDC_FORWARD_LIST,CB_SETCURSEL,0,0);
        }
        return TRUE;
    }
    if(!manager)return FALSE;
    const auto status=[&](const wchar_t* text){SetDlgItemTextW(dialog,IDC_ADDRESS_STATUS,text);};
    switch(message){
    case WM_CTLCOLORDLG:case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:{
        const auto dc=reinterpret_cast<HDC>(w);
        const bool field=message==WM_CTLCOLOREDIT || message==WM_CTLCOLORLISTBOX ||
            GetDlgCtrlID(reinterpret_cast<HWND>(l))==IDC_PUBLIC_ADDRESS;
        const auto bg=field?UiTheme::Raised:UiTheme::Background;
        SetTextColor(dc,GetDlgCtrlID(reinterpret_cast<HWND>(l))==IDC_ADDRESS_STATUS?UiTheme::Accent:UiTheme::Text);
        SetBkColor(dc,bg);SetDCBrushColor(dc,bg);
        return reinterpret_cast<INT_PTR>(GetStockObject(DC_BRUSH));
    }
    case WM_CLOSE:DestroyWindow(dialog);return TRUE;
    case WM_DESTROY:
        KillTimer(dialog,1);
        KillTimer(dialog,2);
        manager->routerLookup={};
        manager->addressDialog=nullptr;
        return TRUE;
    case WM_COMMAND:
        switch(LOWORD(w)){
        case IDCANCEL:DestroyWindow(dialog);return TRUE;
        case IDC_JOIN_ADDRESS:
            if(HIWORD(w)==EN_CHANGE)status(L"The default port is 27840.");
            return TRUE;
        case IDC_LAN_ADDRESSES:case IDC_FORWARD_LIST:
            if(HIWORD(w)==CBN_SELCHANGE){
                InvalidateRect(GetDlgItem(dialog,LOWORD(w)),nullptr,TRUE);
                if(LOWORD(w)==IDC_FORWARD_LIST)status(L"Select Use port to apply this choice.");
            }
            return TRUE;
        case IDOK:{
            char value[129]{};
            if(UiTheme::Label(GetDlgItem(dialog,IDC_JOIN_ADDRESS)).find_first_not_of(L"0123456789.: \r\n\t")!=std::wstring::npos ||
               !GetDlgItemTextA(dialog,IDC_JOIN_ADDRESS,value,sizeof(value)) || !manager->session.Join(value)){
                status(L"Check the IPv4 address and port (1 to 65535).");return TRUE;
            }
            manager->SessionChanged();
            manager->UpdateTitle();
            manager->ShowStatusToast(manager->session.Status());
            return TRUE;
        }
        case IDC_COPY_LAN:case IDC_COPY_PUBLIC:{
            char value[64]{};
            if(!GetDlgItemTextA(dialog,LOWORD(w)==IDC_COPY_LAN?IDC_LAN_ADDRESSES:IDC_PUBLIC_ADDRESS,
                value,sizeof(value)) || !manager->session.DirectHost())return TRUE;
            glfwGetError(nullptr);
            glfwSetClipboardString(manager->window,value);
            status(glfwGetError(nullptr)==GLFW_NO_ERROR?L"Address copied. Send it to your friend.":L"Clipboard busy. Try again.");
            return TRUE;
        }
        case IDC_USE_FORWARD:{
            auto index=SendDlgItemMessageW(dialog,IDC_FORWARD_LIST,CB_GETCURSEL,0,0);
            if(size_t(index)>=manager->forwardedPorts.size())return TRUE;
            const auto rule=manager->forwardedPorts[index];
            if(!manager->session.UseForward(rule)){
                status(manager->session.Connected()?L"Players are connected. Keep the current local port.":
                    L"Port unavailable. The server is still on its original port.");return TRUE;
            }
            manager->invitePort=rule.external;
            manager->SetInternetAddress({});
            RefreshEndpoints(dialog,manager->session,rule.external,true);
            manager->UpdateTitle();
            status(L"Port selected. Use Find IP for the new invite.");
            return TRUE;
        }
        case IDC_LOOKUP_ADDRESS:{
            auto& lookup=manager->publicLookup;
            if(!manager->session.DirectHost())return TRUE;
            if(lookup.valid() && lookup.wait_for(std::chrono::seconds(0))!=std::future_status::ready){
                status(L"Previous lookup still running. Try again shortly.");return TRUE;
            }
            try{
                lookup=std::async(std::launch::async,Multiplayer::Session::PublicAddress,manager->invitePort);
            }catch(const std::system_error&){status(L"Could not start the lookup.");return TRUE;}
            if(!SetTimer(dialog,1,100,nullptr)){status(L"Could not start the lookup timer.");return TRUE;}
            EnableWindow(GetDlgItem(dialog,IDC_LOOKUP_ADDRESS),FALSE);
            EnableWindow(GetDlgItem(dialog,IDC_USE_FORWARD),FALSE);
            EnableWindow(GetDlgItem(dialog,IDC_COPY_PUBLIC),FALSE);
            SetDlgItemTextW(dialog,IDC_PUBLIC_ADDRESS,L"");
            manager->SetInternetAddress({});
            status(L"Looking up your public IPv4 address...");
            return TRUE;
        }
        }
        break;
    case WM_TIMER:{
        if(w==2){
            auto& task=manager->routerLookup;
            if(!task.valid())return TRUE;
            if(task.wait_for(std::chrono::seconds(0))==std::future_status::ready)
                manager->forwardedPorts=task.get();
            else if(GetTickCount64()<manager->routerDeadline)return TRUE;
            KillTimer(dialog,2);
            task={};
            const auto& rules=manager->forwardedPorts;
            SendDlgItemMessageW(dialog,IDC_FORWARD_LIST,CB_RESETCONTENT,0,0);
            if(rules.empty())ForwardLabel(dialog,L"No matching forward detected");
            for(const auto rule:rules){
                const auto label=L"Internet "+std::to_wstring(rule.external)+L" to local "+std::to_wstring(rule.local);
                ForwardLabel(dialog,label.c_str());
            }
            SendDlgItemMessageW(dialog,IDC_FORWARD_LIST,CB_SETCURSEL,0,0);
            if(!rules.empty() && rules.front().local==manager->session.BoundPort()){
                manager->invitePort=rules.front().external;
                if(!manager->consoleInternet.ends_with(":"+std::to_string(manager->invitePort)))
                    manager->SetInternetAddress({});
                RefreshEndpoints(dialog,manager->session,manager->invitePort,true);
            }else if(!rules.empty())status(L"Choose Use port to switch to the listed forward.");
            EnableWindow(GetDlgItem(dialog,IDC_LOOKUP_ADDRESS),TRUE);
            EnableWindow(GetDlgItem(dialog,IDC_USE_FORWARD),!rules.empty());
            return TRUE;
        }
        auto& lookup=manager->publicLookup;
        if(w!=1 || !lookup.valid() || lookup.wait_for(std::chrono::seconds(0))!=std::future_status::ready)break;
        KillTimer(dialog,1);
        const auto value=lookup.get();
        if(!manager->session.DirectHost()){DestroyWindow(dialog);return TRUE;}
        EnableWindow(GetDlgItem(dialog,IDC_LOOKUP_ADDRESS),TRUE);
        EnableWindow(GetDlgItem(dialog,IDC_USE_FORWARD),!manager->forwardedPorts.empty());
        EnableWindow(GetDlgItem(dialog,IDC_COPY_PUBLIC),!value.empty());
        SetDlgItemTextA(dialog,IDC_PUBLIC_ADDRESS,value.c_str());
        manager->SetInternetAddress(value);
        status(value.empty()?L"Lookup failed. Check your router's public IP or use a VPN address.":
            L"Address found. Internet reachability is untested.");
        return TRUE;
    }
    }
    return FALSE;
}
#endif
