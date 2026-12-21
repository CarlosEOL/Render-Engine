#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "SpaTelevision.h"
#include "SpaMediaUrl.h"
#include "Multiplayer.h"
#include <glad/glad.h>
#include <objbase.h>
#include "UiFont.h"
#include <wrl.h>
#include <WebView2.h>
#include <shlwapi.h>
#include <wincodec.h>
#include <shlobj.h>
#include <atomic>
#include <mutex>
#include <thread>
#include <chrono>
#include <utility>
#include <cmath>
#include <cstdio>

#pragma comment(lib,"WebView2LoaderStatic.lib")
#pragma comment(lib,"windowscodecs.lib")
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"oleaut32.lib")
#pragma comment(lib,"version.lib")
#pragma comment(lib,"shlwapi.lib")
#pragma comment(lib,"shell32.lib")

using Microsoft::WRL::ComPtr;
using Microsoft::WRL::Callback;
namespace {
using Clock=std::chrono::steady_clock;
using Playback=Multiplayer::TvState;
constexpr int width=960,height=540,bar=104;
constexpr UINT openControls=WM_APP+405;
constexpr wchar_t origin[]=L"https://com.github.carloseol.render-engine/player";
enum Control {Address=101,Share,Join,Play,Pause,Back,Forward,Match,Stop,Leave,Cabin,Status};
double seconds(){return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();}
std::wstring wide(const std::string& url){
    std::wstring s(url.size(),0);
    const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,url.data(),int(url.size()),s.data(),int(s.size()));
    s.resize(n);return s;
}
std::string utf8(const std::wstring& url){
    std::string s(1024,0);
    const int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,url.data(),int(url.size()),s.data(),int(s.size()),nullptr,nullptr);
    s.resize(n);return s;
}
// Serve the embed page locally under the app identity. Only the validated
// eleven-character video identifier is interpolated into this document.
std::string youtube(const std::string& id){
    return R"html(<!doctype html><meta name="referrer" content="strict-origin-when-cross-origin">
<style>html,body{width:100%;height:100%;margin:0;overflow:hidden;background:#070b10}#video{width:100%;height:100%;border:0}</style>
<div id="video"></div><script>
function onYouTubeIframeAPIReady(){
 window.crewVideoId=')html"+id+R"html(';
 window.tv=new YT.Player('video',{videoId:window.crewVideoId,
 playerVars:{autoplay:1,playsinline:1,origin:location.origin}});
}</script><script src="https://www.youtube.com/iframe_api"></script>)html";
}
}
struct SpaTelevision::Worker final : std::enable_shared_from_this<Worker> {
    std::thread thread;
    std::atomic<HWND> handle=nullptr;
    std::atomic_bool closing=false;
    std::mutex mutex;
    std::vector<unsigned char> frame;
    bool frameValid=false,changed=false,online=false,rejected=false,visible=false;
    Playback shared;
    std::optional<Playback> command;
    double sharedAt=0;

    // Only touched by the WebView apartment below.
    HWND game=nullptr,window=nullptr;
    ComPtr<ICoreWebView2Environment> env;
    ComPtr<ICoreWebView2Controller> controller;
    ComPtr<ICoreWebView2> web;
    ComPtr<IWICImagingFactory> wic;
    std::vector<unsigned char> pixels;
    std::string page;
    Playback local,offer;
    double localAt=0,lastSample=0,actualAt=0,nextCapture=0,actual=-1,offerAt=0;
    double correctAfter=0;
    unsigned epoch=0,syncEpoch=0,controls=~0u;
    UINT interval=0;
    bool panel=true,busy=false,polling=false,networked=false,following=false,loaded=false;
    bool playing=false,enforce=false,settling=false,ended=false,initialized=false;
    Playback CurrentOffer(double now)const{
        auto result=offer;
        if(result.playing)result.seconds+=std::max(0.,now-offerAt);
        return result;
    }
    void StatusText(const wchar_t* message){SetDlgItemTextW(window,Status,message);}
    void SetCadence(UINT ms){
        if(interval!=ms && SetTimer(window,1,ms,nullptr))interval=ms;
    }
    void DetachPage(){
        if(!following)return;
        // Only the URL reviewed by the crew may drive its clock. Navigation
        // in this private player never republishes the new address.
        following=enforce=settling=ended=false;actual=-1;++epoch;
        StatusText(L"Page changed. Playback is private. Join crew TV to return or share a new link.");
        UpdateControls();
    }
    void UpdateControls(){
        const bool hasVideo=!local.url.empty();
        const bool join=networked && !offer.url.empty() && (!following || offer.url!=local.url);
        const unsigned state=unsigned(networked) | unsigned(hasVideo)<<1 |
                             unsigned(join)<<2 | unsigned(following)<<3;
        if(controls==state)return;
        controls=state;
        SetDlgItemTextW(window,Share,networked?L"Play / Share URL":L"Play URL");
        EnableWindow(GetDlgItem(window,Share),TRUE);
        EnableWindow(GetDlgItem(window,Join),join);
        for(int id=Play;id<=Forward;++id)EnableWindow(GetDlgItem(window,id),hasVideo);
        EnableWindow(GetDlgItem(window,Match),following);
        EnableWindow(GetDlgItem(window,Stop),following);
        EnableWindow(GetDlgItem(window,Leave),hasVideo);
    }
    void Show(){
        RECT owner{};GetWindowRect(game,&owner);
        RECT r{};GetWindowRect(window,&r);
        const int x=owner.left+std::max(0L,(owner.right-owner.left-(r.right-r.left))/2);
        const int y=owner.top+std::max(0L,(owner.bottom-owner.top-(r.bottom-r.top))/2);
        panel=true;
        SetWindowPos(window,HWND_TOP,x,y,0,0,SWP_SHOWWINDOW|SWP_NOSIZE);
        SetForegroundWindow(window);
        SetFocus(GetDlgItem(window,Address));
        if(controller)controller->NotifyParentWindowPositionChanged();
    }
    void Return(){
        // Keep the controller visible for compositor frames while the
        // operator window lives outside the virtual desktop.
        panel=false;
        SetWindowPos(window,nullptr,GetSystemMetrics(SM_XVIRTUALSCREEN)-width-128,0,0,0,
                     SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
        if(controller)controller->NotifyParentWindowPositionChanged();
        SetForegroundWindow(game);
    }
    static LRESULT CALLBACK Proc(HWND h,UINT msg,WPARAM w,LPARAM l){
        if(msg==WM_NCCREATE)SetWindowLongPtrW(h,GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams));
        auto* self=reinterpret_cast<Worker*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(self)switch(msg){
        case WM_COMMAND:if(HIWORD(w)==BN_CLICKED)self->Click(LOWORD(w));return 0;
        case openControls:self->Show();return 0;
        case WM_CLOSE:self->Return();return 0;
        case WM_TIMER:self->Tick();return 0;
        case WM_CTLCOLORSTATIC:
            SetTextColor(HDC(w),RGB(165,228,235));SetBkMode(HDC(w),TRANSPARENT);
            return LRESULT(GetStockObject(BLACK_BRUSH));
        }
        return DefWindowProcW(h,msg,w,l);
    }
    void Run(){
        const HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        if(FAILED(init))return;
        WNDCLASSW cls{};cls.lpfnWndProc=Proc;cls.hInstance=GetModuleHandleW(nullptr);
        cls.lpszClassName=L"RenderEngineSpaTV";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        cls.hbrBackground=HBRUSH(GetStockObject(BLACK_BRUSH));RegisterClassW(&cls);
        RECT r{0,0,width,height+bar};
        constexpr auto style=WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN;
        AdjustWindowRectEx(&r,style,FALSE,WS_EX_TOOLWINDOW);
        window=CreateWindowExW(WS_EX_TOOLWINDOW,cls.lpszClassName,L"Solenne   /   Spa cinema",style,
            0,0,r.right-r.left,r.bottom-r.top,nullptr,nullptr,cls.hInstance,this);
        if(!window){CoUninitialize();return;}
        handle=window;
        const HFONT controlFont=UiFont::Native(-14);
        auto add=[&](int id,const wchar_t* title,int x,int y,int w){
            const bool edit=id==Address,label=id==Status;
            HWND item=CreateWindowExW(0,edit?L"EDIT":label?L"STATIC":L"BUTTON",title,
                WS_VISIBLE|WS_CHILD|(edit?WS_BORDER|ES_AUTOHSCROLL:label?SS_LEFT:BS_PUSHBUTTON),
                x,y,w,26,window,HMENU(INT_PTR(id)),cls.hInstance,nullptr);
            SendMessageW(item,WM_SETFONT,WPARAM(controlFont),TRUE);
        };
        add(Address,L"",10,9,655);
        SendDlgItemMessageW(window,Address,EM_SETLIMITTEXT,1024,0);
        add(Share,L"Play / Share URL",674,9,140);add(Join,L"Join crew TV",820,9,130);
        add(Back,L"-10 s",10,42,68);add(Play,L"Play",83,42,72);add(Pause,L"Pause",160,42,74);
        add(Forward,L"+10 s",239,42,68);add(Match,L"Sync from here",312,42,143);
        add(Stop,L"Stop for all",460,42,116);add(Leave,L"Leave TV",581,42,118);
        add(Cabin,L"Watch on wall   /   Back to ship",707,42,243);
        add(Status,L"Starting Microsoft Edge WebView2...",12,77,938);
        for(int id=Share;id<=Leave;++id)EnableWindow(GetDlgItem(window,id),FALSE);
        Show();
        if(!Start())StatusText(L"WebView2 unavailable. Install the Microsoft WebView2 Evergreen Runtime.");
        SetCadence(100);
        MSG m{};
        while(!closing && GetMessageW(&m,nullptr,0,0)>0){
            if(m.message==WM_KEYDOWN && m.wParam==VK_ESCAPE){Return();continue;}
            TranslateMessage(&m);DispatchMessageW(&m);
        }
        KillTimer(window,1);
        handle=nullptr;
        if(controller)controller->Close();
        web.Reset();controller.Reset();env.Reset();wic.Reset();
        DestroyWindow(window);window=nullptr;
        DeleteObject(controlFont);
        CoUninitialize();
    }
    bool Start(){
        if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic))))return false;
        PWSTR path=nullptr;
        if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&path)))return false;
        const auto folder=std::wstring(path)+L"\\Render-Engine\\SpaTV";
        CoTaskMemFree(path);
        return SUCCEEDED(CreateCoreWebView2EnvironmentWithOptions(nullptr,folder.c_str(),nullptr,
          Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [weak=weak_from_this()](HRESULT hr,ICoreWebView2Environment* environment)->HRESULT{
                const auto me=weak.lock();if(!me || me->closing)return S_OK;
                if(FAILED(hr) || !environment || !me->CreatePlayer(environment))
                    me->StatusText(L"Could not load a private WebView2 player. Update the Evergreen Runtime.");
                return S_OK;
            }).Get()));
    }
    bool CreatePlayer(ICoreWebView2Environment* environment){
        env=environment;
        ComPtr<ICoreWebView2Environment10> modern;
        ComPtr<ICoreWebView2ControllerOptions> options;
        if(FAILED(env.As(&modern)) || FAILED(modern->CreateCoreWebView2ControllerOptions(&options)) ||
           FAILED(options->put_IsInPrivateModeEnabled(TRUE)))return false;
        return SUCCEEDED(modern->CreateCoreWebView2ControllerWithOptions(window,options.Get(),
            Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                [weak=weak_from_this()](HRESULT hr,ICoreWebView2Controller* view)->HRESULT{
                    auto me=weak.lock();if(!me || me->closing)return S_OK;
                    if(FAILED(hr) || !view || !me->Configure(view)){
                        if(me->controller)me->controller->Close();
                        me->web.Reset();me->controller.Reset();
                        me->StatusText(L"Unable to initialize the private video player.");
                    }
                    return S_OK;
                }).Get()));
    }

    bool Configure(ICoreWebView2Controller* view){
        controller=view;
        if(FAILED(view->get_CoreWebView2(&web)))return false;
        ComPtr<ICoreWebView2Settings> settings;
        ComPtr<ICoreWebView2_18> modern;
        if(FAILED(web.As(&modern)) || FAILED(web->get_Settings(&settings)))return false;
        settings->put_IsWebMessageEnabled(FALSE);
        settings->put_AreHostObjectsAllowed(FALSE);
        settings->put_AreDevToolsEnabled(FALSE);
        settings->put_AreDefaultScriptDialogsEnabled(FALSE);
        settings->put_AreDefaultContextMenusEnabled(FALSE);
        settings->put_IsStatusBarEnabled(FALSE);
        settings->put_IsZoomControlEnabled(FALSE);
        EventRegistrationToken token{};
        if(FAILED(web->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>(
            [](ICoreWebView2*,ICoreWebView2NewWindowRequestedEventArgs* a){return a->put_Handled(TRUE);}).Get(),&token)) ||
           FAILED(web->add_PermissionRequested(Callback<ICoreWebView2PermissionRequestedEventHandler>(
            [](ICoreWebView2*,ICoreWebView2PermissionRequestedEventArgs* a){return a->put_State(COREWEBVIEW2_PERMISSION_STATE_DENY);}).Get(),&token)) ||
           FAILED(modern->add_DownloadStarting(Callback<ICoreWebView2DownloadStartingEventHandler>(
            [](ICoreWebView2*,ICoreWebView2DownloadStartingEventArgs* a){return a->put_Cancel(TRUE);}).Get(),&token)) ||
           FAILED(modern->add_LaunchingExternalUriScheme(Callback<ICoreWebView2LaunchingExternalUriSchemeEventHandler>(
            [](ICoreWebView2*,ICoreWebView2LaunchingExternalUriSchemeEventArgs* a){return a->put_Cancel(TRUE);}).Get(),&token)))return false;
        if(FAILED(web->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>(
            [](ICoreWebView2*,ICoreWebView2NavigationStartingEventArgs* a)->HRESULT{
                PWSTR raw=nullptr;
                a->get_Uri(&raw);
                const bool ok=raw && (!wcscmp(raw,L"about:blank") || !wcscmp(raw,origin) || !SpaMediaUrl::Normalize(raw).empty());
                CoTaskMemFree(raw);
                return a->put_Cancel(!ok);
            }).Get(),&token)))return false;
        if(FAILED(web->AddWebResourceRequestedFilter(origin,COREWEBVIEW2_WEB_RESOURCE_CONTEXT_DOCUMENT)) ||
           FAILED(web->add_WebResourceRequested(Callback<ICoreWebView2WebResourceRequestedEventHandler>(
            [weak=weak_from_this()](ICoreWebView2*,ICoreWebView2WebResourceRequestedEventArgs* a)->HRESULT{
                auto me=weak.lock();if(!me || me->closing)return S_OK;
                ComPtr<IStream> data;
                data.Attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(me->page.data()),UINT(me->page.size())));
                ComPtr<ICoreWebView2WebResourceResponse> response;
                HRESULT result=me->env->CreateWebResourceResponse(data.Get(),200,L"OK",
                    L"Content-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\nX-Frame-Options: DENY",&response);
                return SUCCEEDED(result)?a->put_Response(response.Get()):result;
            }).Get(),&token)))return false;
        if(FAILED(web->add_SourceChanged(Callback<ICoreWebView2SourceChangedEventHandler>(
            [weak=weak_from_this()](ICoreWebView2*,ICoreWebView2SourceChangedEventArgs*)->HRESULT{
                if(auto me=weak.lock();me && !me->closing && me->loaded)me->DetachPage();
                return S_OK;
            }).Get(),&token)) || FAILED(web->add_ContentLoading(Callback<ICoreWebView2ContentLoadingEventHandler>(
            [weak=weak_from_this()](ICoreWebView2*,ICoreWebView2ContentLoadingEventArgs*)->HRESULT{
                if(auto me=weak.lock())me->loaded=true;
                return S_OK;
            }).Get(),&token)) || FAILED(view->put_Bounds(RECT{0,bar,width,bar+height})) ||
            FAILED(view->put_IsVisible(TRUE)))return false;
        StatusText(L"Paste a public HTTPS video URL. Use Join crew TV to review a shared link.");
        return true;
    }
    void Clear(bool blank=true){
        ++epoch;local={};actual=-1;following=enforce=settling=ended=loaded=false;page.clear();
        if(web){web->Stop();if(blank)web->Navigate(L"about:blank");}
        std::lock_guard lock(mutex);
        changed=true;frameValid=false;
    }
    void StartVideo(Playback state,bool sharedPlayback){
        const auto url=SpaMediaUrl::Normalize(wide(state.url));
        if(url.empty() || !web)return;
        Clear(false);
        local=std::move(state);localAt=seconds();following=sharedPlayback;
        const auto id=SpaMediaUrl::YouTubeId(url);
        if(!id.empty())page=youtube(utf8(id));
        const auto result=web->Navigate(page.empty()?url.c_str():origin);
        if(FAILED(result)){Clear();StatusText(L"The player could not open that URL.");return;}
        enforce=true;lastSample=nextCapture=0;
        SetCadence(15);
        SetDlgItemTextW(window,Address,url.c_str());
        StatusText(L"If playback is blocked, click Play inside the video. Use Sync from here after seeking.");
    }
    void Publish(bool stop=false){
        // Only a confirmed share or join permits subsequent crew commands.
        // Connecting to a session must never publish a private playback URL.
        if(!networked || !following)return;
        std::lock_guard lock(mutex);
        command=stop?Playback{}:local;
    }
    void Click(int id){
        if(id==Cabin){Return();return;}
        if(!initialized || id==Address)return;
        if(id==Leave || id==Stop){
            if(id==Stop)Publish(true);
            Clear();
            StatusText(id==Stop?L"Playback stopped.":L"You left the TV.");return;
        }
        if(id==Share || id==Join){
            Playback chosen;
            if(id==Share){
                wchar_t input[1025]{};
                GetDlgItemTextW(window,Address,input,1025);
                chosen.url=utf8(SpaMediaUrl::Normalize(input));chosen.playing=true;
                if(chosen.url.empty()){StatusText(L"Use a public HTTPS link of up to 1024 UTF-8 bytes.");return;}
            }else{
                if(!networked || offer.url.empty()){StatusText(L"No video shared on this ship.");return;}
                chosen=offer;
            }
            if(networked){
                const auto question=std::wstring(id==Join?L"Open this link from the yacht crew in a private player?\n\n":
                    L"Share this full link with the yacht crew? Avoid personal or signed links.\n\n")+wide(chosen.url);
                if(MessageBoxW(window,question.c_str(),L"Solenne   /   Crew TV",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
            }
            if(id==Join){
                // Refresh the clock after confirmation but never swap in a different URL.
                if(!networked || offer.url!=chosen.url){StatusText(L"The programme changed. Please review the new link.");return;}
                chosen=CurrentOffer(seconds());
            }
            StartVideo(chosen,networked);
            if(id==Share && !local.url.empty())Publish();
            return;
        }
        if(local.url.empty())return;
        if(id==Match){
            if(!following || !loaded)return;
            // Sample after the user's seek. An older poll or a subsequent
            // programme change cannot publish the wrong position.
            syncEpoch=++epoch;lastSample=0;
            return;
        }
        const double now=seconds();
        local.seconds=actual>=0?actual+(playing?now-actualAt:0.):local.seconds+(local.playing?now-localAt:0.);
        if(id==Back || id==Forward)local.seconds=std::max(0.,local.seconds+(id==Back?-10.:10.));
        if(id==Play && ended)local.seconds=0;
        if(id==Play || id==Pause)local.playing=id==Play;
        ended=settling=false;
        ++epoch;localAt=now;enforce=true;lastSample=nextCapture=0;actual=-1;
        Publish();
    }
    void Poll(double now){
        // Treat the native playback controls as local until the viewer
        // chooses Sync. The server never accepts commands from a web page.
        double target=local.seconds+(local.playing?now-localAt:0.);
        const bool sync=syncEpoch && std::exchange(syncEpoch,0u)==epoch;
        const bool apply=!sync && (enforce || (following && (!panel || settling)));
        // Correct a drifting viewer without repeatedly seeking while a
        // slow connection refills its buffer. Crew commands take priority.
        double tolerance=local.playing?.60:.12;
        if(enforce)tolerance=local.playing?.20:.08;
        else if(now<correctAfter)tolerance=-1.;
        wchar_t args[128]{};
        swprintf_s(args,L"%.3f,%d,%d,%.2f",target,int(local.playing),int(apply),tolerance);
        std::wstring script=LR"js(((target,play,apply,tolerance)=>{
          const yt=window.crewVideoId && window.tv && typeof tv.getCurrentTime==="function" ? tv : null;
          const videoId=yt && yt.getVideoData?.()?.video_id;
          if(videoId && videoId!==window.crewVideoId)return "changed";
          const v=document.querySelector("video,audio");
          if(!yt && (!v || v.readyState===0))return null;
          const at=yt?yt.getCurrentTime():v.currentTime;
          const state=yt?yt.getPlayerState():0;
          if(apply && (yt?state===3:v.seeking))return "loading";
          const running=yt?state===1:!v.paused;
          const duration=yt?yt.getDuration():v.duration;
          if(!Number.isFinite(at) || (yt && !duration))return null;
          if(apply){
            let changed=false,seek=false;
            if(Number.isFinite(duration) && target>=duration){
              if(at<duration-1.5){if(yt)yt.seekTo(duration,true);else v.currentTime=duration;}
              return [duration,2];
            }
            if(tolerance>=0 && Number.isFinite(duration) && Math.abs(at-target)>tolerance){
              if(yt)yt.seekTo(target,true);else v.currentTime=target;
              seek=true;
            }
            if(play!==Number(running)){
              if(yt){if(play)yt.playVideo();else yt.pauseVideo();}
              else if(play)v.play().catch(()=>{});else v.pause();
              changed=true;
            }
            // A player can complete seeks asynchronously. Use the requested
            // clock until the next poll returns a fresh observation.
            if(seek)return "seeking";
            if(changed)return "pending";
          }
          return [at,(yt?state===0:v.ended)?2:Number(running)];
        })()js";
        script+=args;script+=L")";
        polling=true;lastSample=now;
        const auto hr=web->ExecuteScript(script.c_str(),Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
            [weak=weak_from_this(),id=epoch,sync](HRESULT status,LPCWSTR result)->HRESULT{
                auto me=weak.lock();if(!me || me->closing)return S_OK;
                me->polling=false;if(me->epoch!=id)return S_OK;
                if(FAILED(status) || !result)return S_OK;
                if(!wcscmp(result,L"\"changed\"")){me->DetachPage();return S_OK;}
                if(!wcscmp(result,L"\"loading\"")){me->actual=-1;return S_OK;}
                const bool sought=!wcscmp(result,L"\"seeking\"");
                if(sought || !wcscmp(result,L"\"pending\"")){
                    // A late join may still need a user gesture to start.
                    // Keep following until we observe the requested state.
                    if(sought)me->correctAfter=seconds()+3.;
                    me->actual=-1;me->enforce=false;me->settling=me->following;
                    return S_OK;
                }
                double t=0;int state=0;
                if(swscanf_s(result,L"[%lf,%d]",&t,&state)==2 && t>=0 && t<1.e9 && state>=0 && state<=2){
                    me->actual=t;me->actualAt=seconds();me->playing=state==1;me->ended=state==2;
                    me->enforce=me->settling=false;
                    if(sync && me->following){
                        me->local.seconds=t;me->local.playing=me->playing;me->localAt=me->actualAt;
                        me->Publish();
                    }
                }else if(sync)me->StatusText(L"Wait for the video to load or choose a compatible link.");
                return S_OK;
            }).Get());
        if(FAILED(hr))polling=false;
    }
    void Decode(IStream* stream){
        // The camera may have moved during the asynchronous capture.
        // Avoid decoding a discarded frame or overwriting an unread one.
        {
            std::lock_guard lock(mutex);
            if(!visible || changed)return;
        }
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> source;
        ComPtr<IWICFormatConverter> convert;
        if(FAILED(stream->Seek({},STREAM_SEEK_SET,nullptr)) ||
           FAILED(wic->CreateDecoderFromStream(stream,nullptr,WICDecodeMetadataCacheOnDemand,&decoder)) ||
           FAILED(decoder->GetFrame(0,&source)) || FAILED(wic->CreateFormatConverter(&convert)) ||
           FAILED(convert->Initialize(source.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,
                                      WICBitmapPaletteTypeCustom)))return;
        UINT w=0,h=0;
        if(FAILED(convert->GetSize(&w,&h)) || !w || !h)return;
        // A change of monitor DPI can change the captured pixel dimensions.
        IWICBitmapSource* image=convert.Get();
        ComPtr<IWICBitmapScaler> scaled;
        if(w!=width || h!=height){
            if(FAILED(wic->CreateBitmapScaler(&scaled)) ||
               FAILED(scaled->Initialize(image,width,height,WICBitmapInterpolationModeLinear)))return;
            image=scaled.Get();
        }
        pixels.resize(width*height*4);
        if(FAILED(image->CopyPixels(nullptr,width*4,UINT(pixels.size()),pixels.data())))return;
        std::lock_guard lock(mutex);
        pixels.swap(frame);frameValid=true;changed=true;
    }
    void Capture(){
        ComPtr<IStream> stream;
        if(FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)))return;
        busy=true;
        const auto hr=web->CapturePreview(COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_JPEG,stream.Get(),
            Callback<ICoreWebView2CapturePreviewCompletedHandler>(
                [weak=weak_from_this(),stream,id=epoch](HRESULT result)->HRESULT{
                    auto me=weak.lock();if(!me || me->closing)return S_OK;
                    me->busy=false;
                    if(SUCCEEDED(result) && me->epoch==id)me->Decode(stream.Get());
                    return S_OK;
                }).Get());
        if(FAILED(hr))busy=false;
    }
    void Tick(){
        if(!web || closing)return;
        const double now=seconds();
        bool show=false,unread=false,denied=false;
        {
            std::lock_guard lock(mutex);
            if(!sharedAt)return;
            if(offerAt!=sharedAt){offer=shared;offerAt=sharedAt;}
            if(networked && !online){
                following=enforce=settling=false;++epoch;
            }
            networked=online;show=visible;unread=changed;denied=std::exchange(rejected,false);
        }
        initialized=true;
        if(denied){
            following=false;StatusText(L"Unable to share this video. Playback is local.");
        }
        if(following && offer.revision && offerAt>localAt){
            if(offer.url!=local.url){
                Clear();StatusText(offer.url.empty()?L"The crew stopped the video.":L"Video changed. Select Join crew TV to review the new link.");
            }else{
                if(offer.revision!=local.revision){
                    ++epoch;enforce=true;settling=ended=false;lastSample=nextCapture=0;actual=-1;
                }
                local=offer;localAt=offerAt;
            }
        }
        UpdateControls();
        if(!loaded || local.url.empty()){SetCadence(100);return;}
        if(!polling && now-lastSample>.55)Poll(now);
        const bool paused=(ended || !local.playing) && !enforce && actual>=0 && !playing;
        SetCadence(paused || !show?100:15);
        if(!busy && show && !unread && now>=nextCapture){
            // Accumulate the cadence so timer quantization doesn't halve the
            // wall frame rate. Never queue catch-up frames after a stall.
            nextCapture=paused?now+.5:(nextCapture<now-1./24.?now:nextCapture)+1./24.;
            Capture();
        }
    }
};

void SpaTelevision::Open(void* window,unsigned owner){
    if(worker && owner!=ship)Release();
    if(worker){
        if(const auto h=worker->handle.load())PostMessageW(h,openControls,0,0);
        return;
    }
    ship=owner;
    worker=std::make_shared<Worker>();
    worker->game=static_cast<HWND>(window);
    worker->thread=std::thread([state=worker]{state->Run();});
}

bool SpaTelevision::Tick(Multiplayer::Session& network,unsigned owner,bool screenVisible){
    if(!worker)return false;
    if(ship!=owner || owner==~0u){Release();return true;}
    const auto current=network.ShipGeneration(owner);
    if(generation && current && current!=generation){Release();return true;}
    if(current)generation=current;
    auto& w=*worker;
    const auto now=seconds();
    std::optional<Playback> action;
    const bool refresh=now>=nextState;
    Playback latest;
    const bool connected=network.Active() && (!network.Client() || network.Connected()) &&
                         network.CanAccess(owner,network.Self());
    if(refresh && connected)latest=network.ShipTv(owner);
    bool update=false;
    {
        std::unique_lock lock(w.mutex,std::try_to_lock);
        if(!lock)return false;
        w.visible=screenVisible;
        if(refresh || w.online!=connected){
            w.online=connected;
            w.shared=std::move(latest);w.sharedAt=now;nextState=now+.2;
        }
        action.swap(w.command);
        if(action){
            // The snapshot above predates this command. Wait for its receipt
            // and the matching room revision before correcting local playback.
            w.shared={};w.sharedAt=now;nextState=0;
        }
        update=std::exchange(w.changed,false) && (screenVisible || !w.frameValid);
        if(update){
            ready=w.frameValid;
            if(ready)upload.swap(w.frame);
        }
    }
    if(action && (!connected || !network.SetShipTv(owner,action->url,action->seconds,action->playing))){
        std::lock_guard lock(w.mutex);
        w.rejected=true;
    }
    if(!update || !ready)return update;
    GLint unit=0,old=0;
    glGetIntegerv(GL_ACTIVE_TEXTURE,&unit);
    glActiveTexture(GL_TEXTURE1);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&old);
    const bool create=texture==0;
    if(create)glGenTextures(1,&texture);
    glBindTexture(GL_TEXTURE_2D,texture);
    if(create){
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    }
#ifndef RENDER_ENGINE_DX12
    if(!create)glTexSubImage2D(GL_TEXTURE_2D,0,0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,upload.data());
    else
#endif
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,upload.data());
    glBindTexture(GL_TEXTURE_2D,old);glActiveTexture(unit);
    return true;
}

void SpaTelevision::Release(){
    if(worker){
        worker->closing=true;
        if(const auto h=worker->handle.load()){
            if(const auto dialog=GetLastActivePopup(h);dialog && dialog!=h)PostMessageW(dialog,WM_CLOSE,0,0);
            PostMessageW(h,WM_NULL,0,0);
        }
        if(worker->thread.joinable())worker->thread.join();
        worker.reset();
    }
    if(texture)glDeleteTextures(1,&texture);
    texture=0;ready=false;ship=~0u;generation=0;nextState=0;upload.clear();
}

SpaTelevision::~SpaTelevision(){Release();}
