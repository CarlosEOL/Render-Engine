// Incoming clearance is a non-modal HUD message. Keep the mouse in flight
// mode and let the pilot use shortcuts, a free pointer or the local airlock.
bool WindowManager::DockNoticeVisible()const{
    return session.Connected() && !mainMenu.Visible() && !engineMenu.Open() && !EditingText() &&
           !placement.Active() && !quantumMode;
}

void WindowManager::ReplyToDock(Multiplayer::DockStatus offer,bool accept){
    const bool sent=session.AnswerDock(offer,accept);
    dockNotice.displayed=dockNotice.door={};
    const bool pair=offer.phase==Multiplayer::DockPhase::Linked;
    ShowStatusToast(!sent?"Request no longer available":
                    pair?(accept?"Paired flight approved":"Paired flight declined   Still docked"):
                    accept?"Docking approved   Aligning ports":"Docking request declined");
    nextFlightStatus=glfwGetTime()+1.5;
    sceneCacheValid=false;
}

namespace {
constexpr float dockWidth=440,dockHeight=174;
constexpr glm::vec2 replySize(196,36);
constexpr glm::vec2 replyOrigin(int index){return {18.f+208.f*index,122.f};}
}

int WindowManager::DockNotice::Hit(glm::vec2 cursor)const{
    if(size.x<=0 || size.y<=0)return -1;
    const glm::vec2 point=(cursor-origin)/size*glm::vec2(dockWidth,dockHeight);
    for(int i=0;i<2;++i){
        const auto local=point-replyOrigin(i);
        if(local.x>=0 && local.y>=0 && local.x<replySize.x && local.y<replySize.y)return i;
    }
    return -1;
}

void WindowManager::DrawDockNotice(const Multiplayer::DockStatus& offer){
    using namespace SuitPanel;
    int w,h;
    glfwGetWindowSize(window,&w,&h);
    w-=scenePanel.Width();
    if(w<=0 || h<=0)return;
    const glm::vec2 viewport(w,h);
    const int dpi=GetDpiForWindow(glfwGetWin32Window(window));
    const float scale=std::min({InteractionList::Scale(viewport,dpi),.94f*w/dockWidth,.47f*h/dockHeight});
    auto& notice=dockNotice;
    const int pw=std::max(1,int(dockWidth*scale)),ph=std::max(1,int(dockHeight*scale));
    notice.size={pw,ph};
    notice.origin={w-pw-std::min(.03f*w,18.f*scale),std::max(.12f*h,58.f*scale)};
    int hot=-1;
    if(!mouseCaptured && !shipFocus){
        double x,y;glfwGetCursorPos(window,&x,&y);
        hot=notice.Hit({x,y});
    }
    auto hull=[&](unsigned id){
        auto name=session.ShipNickname(id);
        if(name.empty()){
            const auto s=session.ShipById(id);
            name=s?SpawnCatalog::ShipName(s->variant?SpawnCatalog::VariantId(s->variant):
                s->carrier?SpawnCatalog::Carrier:s->fighter?SpawnCatalog::Fighter:SpawnCatalog::Ship):"Ship";
        }
        return name+" #"+std::to_string(Multiplayer::ShipSlot(id)+1);
    };
    const bool pair=offer.phase==Multiplayer::DockPhase::Linked;
    const auto from=session.PlayerName(offer.pilot)+"   /   "+hull(offer.Requester());
    const auto to=hull(offer.Other(offer.Requester()));
    const auto key=(pair?"flight ":"dock ")+from+'\n'+to+'\n'+std::to_string(hot);
    auto& tag=notice.panel;
    if(!tag.texture || tag.width!=pw || tag.height!=ph || tag.label!=key){
        std::vector<unsigned char> pixels;
        if(!Render(pw,ph,pixels,[&](Graphics& g){
            g.ScaleTransform(pw/dockWidth,ph/dockHeight);
            const Color ink(5,22,32),border(55,97,112),amber(255,191,104);
            Box(g,{1,1,dockWidth-2,dockHeight-2},11,Color(247,6,22,34),border);
            Box(g,{18,17,7,7},3,amber);
            Text(g,pair?L"PAIRED FLIGHT REQUEST":L"DOCKING REQUEST",34,20,374,14,amber);
            Text(g,ChatPanel::Wide(from),18,47,404,20,white);
            Text(g,(pair?L"Docked with    ":L"Receiving ship    ")+ChatPanel::Wide(to),18,73,404,16,cyan);
            Text(g,pair?L"Allow this pilot to steer and move both ships?":
                L"Both owners share clearance until undocking.",18,98,404,15,sub);
            for(int i=0;i<2;++i){
                const auto p=replyOrigin(i);
                const auto accent=i?white:cyan;
                Box(g,{p.x,p.y,replySize.x,replySize.y},6,hot==i?accent:Color(17,47,61),i?border:cyan);
                Text(g,i?L"Decline    Alt+N":L"Accept    Alt+Y",p.x,p.y+18,replySize.x,16,
                     hot==i?ink:accent,StringAlignmentCenter);
            }
        }))return;
        UploadPanel(tag.texture,pw,ph,pixels);
        tag.width=pw;tag.height=ph;tag.dpi=dpi;tag.label=key;
    }
    notice.displayed=offer;
    const auto center=((2.f*notice.origin+notice.size)/viewport-1.f)*glm::vec2(1,-1);
    glUniform4f(overlayUniform.bounds,center.x,center.y,pw/viewport.x,ph/viewport.y);
    glUniform1f(overlayUniform.opacity,1);
    glBindTexture(GL_TEXTURE_2D,tag.texture);
    glDrawArrays(GL_TRIANGLES,0,6);
}
