#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <stdexcept>
#include "UiTheme.h"
#include "EngineMenu.h"
#include <algorithm>
#include <cmath>

void EngineMenu::AddSettings(std::wstring file,Page* performance){
    settingsFile=std::move(file);
    auto* settings=NewPage();
    root.Group(settings,L"Settings");
    if(performance)settings->Group(performance,L"Performance");
    auto* keys=NewPage();
    settings->Group(keys,L"Keybinds");
    auto layout=Keybinds::Defaults();
    for(int g=0;g<Keybinds::Groups;++g){
        auto* page=NewPage();
        keys->Group(page,Keybinds::categories[g]);
        for(int i=0;i<Keybinds::count;++i){
            const auto& action=Keybinds::actions[i];
            if(action.group!=g)continue;
            page->Add(0,action.label);
            page->items.back().binding=i;
            if(!settingsFile.empty()){
                const int code=action.logical.Code();
                const int saved=GetPrivateProfileIntW(L"Keybinds",std::to_wstring(code).c_str(),code,settingsFile.c_str());
                layout[i]={saved&511,saved>>9};
            }
        }
    }
    // Validate the whole set before applying swaps, including on startup.
    bindings.Apply(layout);
    keys->Separator();
    keys->Add(0,L"Restore default keys");
    keys->items.back().binding=Keybinds::count;
}
bool EngineMenu::SaveBindings(const Keybinds::Layout& layout){
    if(settingsFile.empty())return false;
    std::wstring entries;
    for(int i=0;i<Keybinds::count;++i){
        const auto key=Keybinds::actions[i].logical;
        if(key==layout[i])continue;
        entries+=std::to_wstring(key.Code())+L"="+std::to_wstring(layout[i].Code());
        entries.push_back(0);
    }
    if(entries.empty())entries.push_back(0);
    return WritePrivateProfileSectionW(L"Keybinds",entries.c_str(),settingsFile.c_str())!=0;
}
void EngineMenu::EndCapture(){
    capture=swapWith=-1;bindingMessage.clear();dirty=true;
}
bool EngineMenu::CaptureKey(int key,int mods){
    if(!Capturing())return false;
    if(key==GLFW_KEY_ESCAPE){EndCapture();return true;}
    if(key>=GLFW_KEY_LEFT_SHIFT && key<=GLFW_KEY_RIGHT_SUPER)return true;
    const bool enter=key==GLFW_KEY_ENTER || key==GLFW_KEY_KP_ENTER;
    auto next=bindings.Current();
    if(capture==Keybinds::count){
        if(!enter)return true;
        next=Keybinds::Defaults();
    }else if(enter && swapWith>=0){
        std::swap(next[capture],next[swapWith]);
    }else{
        const Keybinds::Chord press{key,mods};
        swapWith=-1;dirty=true;
        if(!Keybinds::Allowed(capture,press)){
            bindingMessage=mods && !Keybinds::actions[capture].logical.mods?
                L"Use a single key    Esc cancels":L"Reserved key    Try another or press Esc";
            return true;
        }
        const int other=Keybinds::Find(next,press);
        if(other==capture){EndCapture();return true;}
        if(other>=0){
            if(!Keybinds::Allowed(other,next[capture])){
                bindingMessage=std::wstring(L"In use by ")+Keybinds::actions[other].label+L"    Esc cancels";
                return true;
            }
            swapWith=other;
            bindingMessage=std::wstring(L"Enter swaps with ")+Keybinds::actions[other].label+L"    Esc cancels";
            return true;
        }
        next[capture]=press;
    }
    if(!SaveBindings(next)){
        bindingMessage=L"Could not save settings    Esc cancels";dirty=true;
        return true;
    }
    bindings.Apply(next);
    EndCapture();
    return true;
}

void EngineMenu::Page::Slider(int id,std::wstring label,int value){
    items.push_back({id,std::move(label),nullptr,false,true,std::clamp(value,0,100)});
}
void EngineMenu::SetSlider(int id,int value){
    value=std::clamp(value,0,100);
    for(auto& page:pages)for(auto& item:page.items)
        if(item.id==id && item.slider>=0 && item.slider!=value){item.slider=value;dirty=true;}
}
int EngineMenu::SliderValue(int id)const{
    for(const auto& page:pages)for(const auto& item:page.items)
        if(item.id==id && item.slider>=0)return item.slider;
    return 0;
}
void EngineMenu::Check(int id,bool on){
    for(auto& page:pages)for(auto& item:page.items)
        if(item.id==id && item.checked!=on){item.checked=on;dirty=true;}
}
void EngineMenu::Radio(int begin,int end,int selected){
    for(auto& page:pages)for(auto& item:page.items)
        if(item.id>=begin && item.id<=end && item.checked!=(item.id==selected)){
            item.checked=item.id==selected;dirty=true;
        }
}
void EngineMenu::Enable(int id,bool on){
    for(auto& page:pages)for(auto& item:page.items)
        if(item.id==id && item.enabled!=on){item.enabled=on;dirty=true;}
}
bool EngineMenu::Checked(int id)const{
    for(const auto& page:pages)for(const auto& item:page.items)if(item.id==id)return item.checked;
    return false;
}
bool EngineMenu::Enabled(int id)const{
    for(const auto& page:pages)for(const auto& item:page.items)if(item.id==id)return item.enabled;
    return false;
}
void EngineMenu::Reset(){
    FinishSlider(false);
    Select(-1);hot=px=py=-1;slide=linger=0;show=keyboard=false;
}
void EngineMenu::Resize(int w,int h,int scale){
    if(w==width && h==height && dpi==scale)return;
    FinishSlider(false);
    width=w;height=h;dpi=scale;
    bar=MulDiv(40,dpi,96);row=MulDiv(29,dpi,96);
    span=std::min(width,MulDiv(666,dpi,96));
    panel=std::min(width,MulDiv(398,dpi,96));
    first=0;hover=-1;dirty=true;
}
int EngineMenu::Top()const{return int(std::round((slide*slide*(3-2*slide)-1)*bar));}
int EngineMenu::TabX(int i)const{return (width-span)/2+span*i/std::max(1,int(root.items.size()));}
int EngineMenu::PanelX()const{return std::clamp(TabX(tab),0,width-panel);}
int EngineMenu::TrackLeft()const{return PanelX()+panel*45/100;}
int EngineMenu::TrackRight()const{return std::max(TrackLeft()+1,PanelX()+panel-2*row);}
void EngineMenu::DragSlider(int x){
    const int start=TrackLeft(),length=TrackRight()-start;
    const int value=MulDiv(std::clamp(x-grabOffset-start,0,length),100,length);
    if(value!=dragValue){dragValue=value;dirty=true;}
}
int EngineMenu::FinishSlider(bool commit){
    if(dragValue<0)return 0;
    // Keep the preview separate so losing capture can discard the drag.
    const auto* item=Entry(hover);
    const int value=dragValue;
    dragValue=-1;dirty=true;
    if(layer && GetCapture()==layer)ReleaseCapture();
    if(!commit || !item || !item->enabled || item->slider<0 || item->slider==value)return 0;
    SetSlider(item->id,value);
    return item->id;
}
int EngineMenu::Capacity()const{return std::max(1,(height-bar-8)/std::max(1,row));}
int EngineMenu::Count()const{
    if(!Open())return 0;
    const auto* parent=path.empty()?&root.items[tab]:path.back();
    return int(parent->sub->items.size())+int(!path.empty());
}
const EngineMenu::Item* EngineMenu::Entry(int i)const{
    if(i<0 || i>=Count())return nullptr;
    if(path.empty())return &root.items[tab].sub->items[i];
    return i==0?nullptr:&path.back()->sub->items[i-1];
}
void EngineMenu::Select(int index){
    EndCapture();
    tab=index;first=0;hover=-1;path.clear();dirty=true;
}
void EngineMenu::Move(int x,int y){
    if(x==px && y==py)return;
    if(Capturing()){px=x;py=y;return;}
    px=x;py=y;keyboard=false;
    if(dragValue>=0){DragSlider(x);return;}
    const bool inside=x>=0 && x<width && y>=0 && y<height;
    if(inside && y<=std::max(3,bar/7))show=true;
    const bool onBar=inside && show && y<bar;
    int next=-1;
    if(onBar)for(int i=0;i<int(root.items.size());++i)
        if(x>=TabX(i) && x<TabX(i+1))next=i;
    if(next!=hot){hot=next;dirty=true;}
    if(Open() && hot>=0 && hot!=tab)Select(hot);
    const int offset=y-Top()-bar;
    const bool onPanel=inside && Open() && x>=PanelX() && x<PanelX()+panel &&
        offset>=0 && offset<row*std::min(Count(),Capacity());
    const int item=onPanel?first+offset/row:-1;
    if(item!=hover){hover=item;dirty=true;}
    linger=onBar || onPanel?0.f:.32f;
}
void EngineMenu::Advance(float seconds){
    if(linger>0 && !keyboard && dragValue<0 && (linger-=seconds)<=0){
        Select(-1);show=false;
    }
    slide=std::clamp(slide+(show?1.f:-1.f)*seconds/.18f,0.f,1.f);
}
void EngineMenu::Activate(int& command){
    if(hover==0 && !path.empty())path.pop_back();
    else{
        const auto* item=Entry(hover);
        if(!item || !item->enabled || item->slider>=0)return;
        if(item->binding>=0){
            capture=item->binding;
            bindingMessage=capture==Keybinds::count?L"Enter restores all defaults    Esc cancels":
                Keybinds::actions[capture].logical.mods?L"Press a shortcut    Esc cancels":L"Press a key    Esc cancels";
            keyboard=true;linger=0;dirty=true;
            return;
        }
        if(auto* page=item->sub){
            if(page->onOpen){
                page->items.clear();
                page->onOpen(*page);
            }
            path.push_back(item);
        }
        else{command=item->id;Select(-1);show=false;keyboard=false;return;}
    }
    hover=-1;first=0;dirty=true;
}
bool EngineMenu::Click(int& command){
    if(!show)return false;
    if(Capturing()){EndCapture();return true;}
    if(dragValue>=0)return true;
    if(hot>=0){Select(tab==hot?-1:hot);slide=1;return true;}
    if(!Open())return py>=0 && py<bar;
    if(const auto* item=Entry(hover);item && item->enabled && item->slider>=0){
        const int left=TrackLeft(),right=TrackRight(),radius=row/5;
        if(px>=left-radius && px<=right+radius){
            const int thumb=left+MulDiv(item->slider,right-left,100);
            grabOffset=std::abs(px-thumb)<=radius?px-thumb:0;
            linger=0;dirty=true;
            DragSlider(px);
        }
        return true;
    }
    if(hover>=0)Activate(command);
    else{Select(-1);show=false;}
    return true;
}
bool EngineMenu::Scroll(double amount){
    if(Capturing())return true;
    if(dragValue>=0)return true;
    if(!Open())return show && py>=0 && py<bar;
    first=std::clamp(first+(amount>0?-3:3),0,std::max(0,Count()-Capacity()));
    const int x=px;px=-1;dirty=true;Move(x,py);return true;
}
bool EngineMenu::Key(int key,int& command){
    if(!Open())return false;
    if(Capturing())return CaptureKey(key,0);
    if(dragValue>=0){
        if(key==GLFW_KEY_ESCAPE)FinishSlider(false);
        return true;
    }
    keyboard=true;
    if(const auto* item=Entry(hover);item && item->enabled && item->slider>=0 &&
        (key==GLFW_KEY_LEFT || key==GLFW_KEY_RIGHT || key==GLFW_KEY_HOME || key==GLFW_KEY_END)){
        const int value=key==GLFW_KEY_HOME?0:key==GLFW_KEY_END?100:
            std::clamp(item->slider+(key==GLFW_KEY_LEFT?-1:1),0,100);
        if(value!=item->slider){SetSlider(item->id,value);command=item->id;}
        return true;
    }
    const int n=int(root.items.size());
    switch(key){
    case GLFW_KEY_ESCAPE:Reset();break;
    case GLFW_KEY_LEFT:case GLFW_KEY_RIGHT:
        if(key==GLFW_KEY_LEFT && !path.empty()){hover=0;Activate(command);}
        else if(key==GLFW_KEY_RIGHT && Entry(hover) && Entry(hover)->sub)Activate(command);
        else{hot=(tab+(key==GLFW_KEY_LEFT?n-1:1))%n;Select(hot);}
        break;
    case GLFW_KEY_DOWN:case GLFW_KEY_UP:
        if(key==GLFW_KEY_DOWN && hover<0 && !path.empty())hover=0;
        for(int i=0;i<Count();++i){
            hover=key==GLFW_KEY_DOWN?(hover+1)%Count():(hover<=0?Count()-1:hover-1);
            if(!Entry(hover) || Entry(hover)->enabled)break;
        }
        first=std::clamp(first,std::max(0,hover-Capacity()+1),hover);
        dirty=true;break;
    case GLFW_KEY_ENTER:case GLFW_KEY_KP_ENTER:Activate(command);break;
    default:Reset();return false;
    }
    return true;
}

// Paint the engine's top layer in one pass, above the scene and every
// native panel. The same compositor is used by hidden interface checks.
void EngineMenu::Composite(void* target){
    if(!Visible() || width<=0 || !target)return;
    auto hwnd=static_cast<HWND>(owner);
    const int rows=std::min(Count(),Capacity());
    const int h=bar+rows*row;
    auto output=static_cast<HDC>(target);
    HDC dc=CreateCompatibleDC(output);
    const auto bitmap=CreateCompatibleBitmap(output,width,h);
    if(!bitmap){DeleteDC(dc);return;}
    const auto old=SelectObject(dc,bitmap);
    const int left=Open()?PanelX():0;
    using namespace UiTheme;
    constexpr auto center=DT_SINGLELINE|DT_VCENTER|DT_CENTER;
    Fill(dc,{0,0,width,h},Background);
    Fill(dc,{0,bar-1,width,bar},Border);
    for(int i=0;i<int(root.items.size());++i){
        RECT box{TabX(i),0,TabX(i+1),bar};
        if(i==hot || i==tab){
            Fill(dc,box,Raised);
            Fill(dc,{box.left,bar-3,box.right,bar},Accent);
        }
        TextAt(dc,hwnd,root.items[i].text,box,span/float(root.items.size())<Px(hwnd,96)?11:13,
            i==tab || i==hot?Accent:Text,FW_SEMIBOLD,center);
    }
    if(rows)Fill(dc,{left,bar,left+panel,h},Panel);
    for(int i=0;i<rows;++i){
        const int index=first+i,y=bar+i*row;
        const auto* item=Entry(index);
        const bool active=index==hover && (!item || item->enabled);
        RECT box{left,y,left+panel,y+row};
        if(active)Fill(dc,box,Raised);
        if(item && item->text.empty()){
            Fill(dc,{left+row,y+row/2,left+panel-row,y+row/2+1},Border);
            continue;
        }
        const auto color=!item?Accent:!item->enabled?Muted:active?Accent:Text;
        if(item && item->checked)TextAt(dc,hwnd,L"\u2713",{left,y,left+row,y+row},15,Accent,FW_BOLD,center);
        if(item && item->sub)TextAt(dc,hwnd,L"\u203A",{left+panel-row,y,left+panel,y+row},19,Accent,FW_NORMAL,center);
        InflateRect(&box,-row,0);
        if(item && item->binding>=0){
            if(item->binding==capture){
                TextAt(dc,hwnd,bindingMessage,box,13,Accent,FW_SEMIBOLD,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);
                continue;
            }
            if(item->binding<Keybinds::count){
                const auto chord=bindings.Current()[item->binding];
                RECT keyBox=box;
                keyBox.left=std::max(box.left,box.right-4*row);
                box.right=keyBox.left-4;
                TextAt(dc,hwnd,Keybinds::Label(chord),keyBox,13,
                    chord==Keybinds::actions[item->binding].logical?Muted:Accent,
                    FW_SEMIBOLD,DT_RIGHT|DT_SINGLELINE|DT_VCENTER);
            }
        }
        if(item && item->slider>=0){
            const int value=active && dragValue>=0?dragValue:item->slider;
            const int start=TrackLeft(),end=TrackRight(),mid=y+row/2;
            const int thumb=start+MulDiv(value,end-start,100);
            const int radius=std::max(2,row/5),half=std::max(1,row/20);
            const auto ink=item->enabled?Accent:Muted;
            Fill(dc,{start,mid-half,end,mid+half},Border);
            Fill(dc,{start,mid-half,thumb,mid+half},ink);
            Rounded(dc,{thumb-radius,mid-radius,thumb+radius,mid+radius},active?Text:ink,ink,2*radius);
            TextAt(dc,hwnd,value?std::to_wstring(value)+L"%":L"Auto",
                {end+radius,y,left+panel-row/3,y+row},13,ink,FW_SEMIBOLD,center);
            box.right=start-row/2;
        }
        const auto label=item?item->text:L"\u2039  "+path.back()->text;
        TextAt(dc,hwnd,label.find(L'(')!=std::wstring::npos?bindings.Prompts(label):label,box,13,color,FW_NORMAL,
            DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);
    }
    if(rows<Count()){
        const int x=left+panel-4;
        Fill(dc,{x,bar+first*rows*row/Count(),x+3,bar+(first+rows)*rows*row/Count()},Accent);
    }
    BitBlt(output,0,Top(),width,bar,dc,0,0,SRCCOPY);
    if(rows)BitBlt(output,left,Top()+bar,panel,rows*row,dc,left,bar,SRCCOPY);
    SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);
}

void EngineMenu::Create(void* parent){
    owner=parent;
    WNDCLASSW cls{};
    cls.hInstance=GetModuleHandleW(nullptr);
    cls.lpszClassName=L"RenderEngineMenuLayer";
    cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    cls.lpfnWndProc=+[](HWND window,UINT message,WPARAM w,LPARAM l)->LRESULT{
        auto* menu=reinterpret_cast<EngineMenu*>(GetWindowLongPtrW(window,GWLP_USERDATA));
        if(message==WM_NCCREATE){
            menu=static_cast<EngineMenu*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
            SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(menu));
        }
        if(!menu)return DefWindowProcW(window,message,w,l);
        const auto host=static_cast<HWND>(menu->owner);
        switch(message){
        case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{
            PAINTSTRUCT paint{};
            const auto dc=BeginPaint(window,&paint);
            menu->Composite(dc);
            EndPaint(window,&paint);return 0;
        }
        case WM_MOUSEMOVE:case WM_LBUTTONDOWN:case WM_LBUTTONUP:{
            POINT p{short(LOWORD(l)),short(HIWORD(l))};
            MapWindowPoints(window,host,&p,1);
            if(message==WM_LBUTTONDOWN)menu->px=-1;
            menu->Move(p.x,p.y);
            if(message==WM_LBUTTONDOWN){
                SetFocus(host);
                int command=0;
                menu->Click(command);
                if(menu->dragValue>=0){
                    SetCapture(window);
                    if(GetCapture()!=window)menu->FinishSlider(false);
                }
                if(command)PostMessageW(host,WM_COMMAND,command,0);
            }else if(message==WM_LBUTTONUP && menu->dragValue>=0){
                const int command=menu->FinishSlider(true);
                // Resume ordinary hover and dismissal at the release point.
                menu->px=-1;
                menu->Move(p.x,p.y);
                if(command)PostMessageW(host,WM_COMMAND,command,0);
            }
            return 0;
        }
        case WM_CANCELMODE:case WM_CAPTURECHANGED:menu->FinishSlider(false);return 0;
        case WM_RBUTTONDOWN:menu->Reset();return 0;
        case WM_MOUSEWHEEL:menu->Scroll(GET_WHEEL_DELTA_WPARAM(w));return 0;
        }
        return DefWindowProcW(window,message,w,l);
    };
    if(!RegisterClassW(&cls) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)
        throw std::runtime_error("Cannot register the engine menu layer");
    // An owned, non-activating surface can cover sibling dialogs without
    // becoming system-wide topmost or entering the Windows menu loop.
    layer=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,cls.lpszClassName,L"Render Engine controls",
        WS_POPUP,0,0,0,0,static_cast<HWND>(parent),nullptr,cls.hInstance,this);
    if(!layer)throw std::runtime_error("Cannot create the engine menu layer");
}
void EngineMenu::Update(float seconds,bool allowed){
    const auto host=static_cast<HWND>(owner),surface=static_cast<HWND>(layer);
    if(!surface)return;
    if(!allowed && !show && !Visible() && !shown)return;
    const auto active=GetForegroundWindow();
    if(!allowed || !IsWindowVisible(host) || IsIconic(host) || GetAncestor(active,GA_ROOTOWNER)!=host){
        if(show || Visible())Reset();
    }else{
        RECT bounds{};GetClientRect(host,&bounds);
        Resize(bounds.right,bounds.bottom,GetDpiForWindow(host));
        POINT p{};GetCursorPos(&p);ScreenToClient(host,&p);
        Move(p.x,p.y);
        Advance(seconds);
    }
    if(!Visible() || width<=0 || height<=0){
        if(shown)ShowWindow(surface,SW_HIDE);
        shown=false;
        return;
    }
    POINT origin{};ClientToScreen(host,&origin);
    const int rows=std::min(Count(),Capacity());
    const int bottom=bar+Top();
    if(bottom<1)return;
    const bool moved=lastTop!=origin.y || lastLeft!=origin.x;
    const bool animating=slide<1 || show!=shown;
    RECT previous{};GetWindowRect(surface,&previous);
    const bool reshape=!shown || dirty || previous.bottom-origin.y!=bottom+rows*row;
    if(reshape || moved || animating || active!=host){
        if(reshape){
            HRGN region=CreateRectRgn(0,0,width,bottom);
            if(rows){
                auto list=CreateRectRgn(PanelX(),bottom,PanelX()+panel,bottom+rows*row);
                CombineRgn(region,region,list,RGN_OR);DeleteObject(list);
            }
            if(!SetWindowRgn(surface,region,FALSE))DeleteObject(region);
        }
        SetWindowPos(surface,HWND_TOP,origin.x,origin.y,width,bottom+rows*row,
                     SWP_NOACTIVATE|SWP_SHOWWINDOW);
        if(reshape || animating)InvalidateRect(surface,nullptr,FALSE);
        shown=true;dirty=false;lastTop=origin.y;lastLeft=origin.x;
    }
}
void EngineMenu::Release(){
    FinishSlider(false);
    if(layer)DestroyWindow(static_cast<HWND>(layer));
    layer=owner=nullptr;
}
