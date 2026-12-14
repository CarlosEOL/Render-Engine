namespace SocialUI {
using namespace Gdiplus;

glm::vec2 Extent(int rows){
    const float bottom=CompanionUI::extent.y-CompanionUI::Row(CompanionUI::count).Y;
    return {CompanionUI::extent.x,CompanionUI::Row(rows).Y+bottom};
}

void Icon(Graphics& g,Multiplayer::SocialStatus status,int row,int rows,float cy,Color color){
    const auto saved=g.Save();
    g.TranslateTransform(42,cy);
    Pen p(color,2.f);
    p.SetLineJoin(LineJoinRound);
    p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    if(status==Multiplayer::SocialStatus::Pending && rows==2 && row==0){
        g.DrawLine(&p,-10,0,-3,7);
        g.DrawLine(&p,-3,7,10,-7);
    }else if(status!=Multiplayer::SocialStatus::None){
        g.DrawLine(&p,-7,-7,7,7);
        g.DrawLine(&p,7,-7,-7,7);
    }else if(row==0){
        g.DrawEllipse(&p,-12,-7,15,14);
        g.DrawEllipse(&p,-3,-7,15,14);
    }else if(row==1){
        g.DrawBezier(&p,0,10,-24,-5,-5,-16,0,-6);
        g.DrawBezier(&p,0,10,24,-5,5,-16,0,-6);
    }else{
        for(int d:{-1,1}){
            g.DrawEllipse(&p,7*d-3,-10,6,6);
            g.DrawBezier(&p,12*d,6,13*d,0,9*d,-2,7*d,-2);
        }
        g.DrawEllipse(&p,-3,-2,6,6);
        g.DrawArc(&p,-6,6,12,9,180,180);
    }
    g.Restore(saved);
}

void Paint(Graphics& g,const auto& panel){
    using namespace SuitPanel;
    const auto extent=Extent(panel.count);
    const auto status=panel.state.status;
    const bool pending=status==Multiplayer::SocialStatus::Pending;
    const Color ink(5,28,36),amber(255,195,115);
    Box(g,{1,1,extent.x-2,extent.y-2},14,Color(233,6,19,31),Color(103,154,174));
    Text(g,ChatPanel::Wide(panel.title),21,21,212,13,pending?amber:cyan);
    Text(g,ChatPanel::Wide(panel.name),20,49,312,25,white);
    if(status!=Multiplayer::SocialStatus::None){
        const auto badge=pending?(panel.count==2?L"Incoming":L"Sent"):L"Active";
        Text(g,badge,237,21,94,13,pending?amber:cyan,StringAlignmentFar);
    }
    for(int i=0;i<panel.count;++i){
        const auto row=CompanionUI::Row(i);
        const bool hot=i==panel.selected;
        const float cy=row.Y+row.Height*.5f;
        Box(g,row,7,hot?cyan:Color(191,20,40,56));
        Icon(g,status,i,panel.count,cy,hot?ink:cyan);
        Text(g,ChatPanel::Wide(panel.labels[i]),68,cy,220,19,hot?ink:white);
        if(hot)Text(g,L">",291,cy,30,21,ink,StringAlignmentFar);
    }
    Text(g,panel.count==1?L"Left-click to confirm":L"Scroll to select    /    Left-click to confirm",
         16,extent.y-38,320,15,white,StringAlignmentCenter);
    Text(g,L"Release F or right-click to close",16,extent.y-17,320,14,sub,StringAlignmentCenter);
}
}

void WindowManager::SocialPanel::Scroll(double delta){
    if(count<2){selected=0;wheel=0;return;}
    if(!std::isfinite(delta))return;
    wheel+=delta;
    const double steps=std::trunc(wheel+std::copysign(1e-9,wheel));
    wheel-=steps;
    selected=(selected-int(std::fmod(steps,count))+count)%count;
}

int WindowManager::SocialPanel::Hit(glm::vec2 mouse)const{
    if(!open || size.x<=0 || size.y<=0)return -1;
    const auto p=(mouse-origin)*SocialUI::Extent(count)/size;
    for(int i=0;i<count;++i)if(CompanionUI::Row(i).Contains(p.x,p.y))return i;
    return -1;
}

void WindowManager::DrawSocialPanel(glm::vec2 viewport){
    auto& panel=socialPanel;
    if(!panel.open || panel.count<1 || panel.count>int(panel.labels.size()) || viewport.x<1 || viewport.y<1)return;
    const auto units=SocialUI::Extent(panel.count);
    const int dpi=GetDpiForWindow(glfwGetWin32Window(window));
    const float scale=std::min({dpi/96.f,.94f*viewport.x/units.x,.90f*viewport.y/units.y});
    panel.size=glm::max(glm::vec2(1),glm::round(units*scale));
    panel.origin=glm::round((viewport-panel.size)*.5f);
    if(viewport.x*.5f>=panel.size.x+48*scale)panel.origin.x=std::round(viewport.x*.5f+32*scale);

    // A request can change while F is held. Cache the visible contents only.
    auto key=panel.title+'\n'+panel.name+'\n'+std::to_string(int(panel.state.status))+
        '/'+std::to_string(panel.selected);
    for(int i=0;i<panel.count;++i)key+='\n'+panel.labels[i];
    auto& tag=socialPrompt;
    const int w=int(panel.size.x),h=int(panel.size.y);
    if(!tag.texture || tag.width!=w || tag.height!=h || tag.label!=key){
        std::vector<unsigned char> pixels;
        if(!SuitPanel::Render(w,h,pixels,[&](auto& g){
            g.ScaleTransform(w/units.x,h/units.y);
            SocialUI::Paint(g,panel);
        }))return;
        UploadPanel(tag.texture,w,h,pixels);
        tag.label=std::move(key);tag.width=w;tag.height=h;tag.dpi=dpi;
    }
    const auto center=((2.f*panel.origin+panel.size)/viewport-1.f)*glm::vec2(1,-1);
    const auto half=panel.size/viewport;
    glUniform4f(glGetUniformLocation(overlayProgram,"bounds"),center.x,center.y,half.x,half.y);
    glUniform1f(glGetUniformLocation(overlayProgram,"opacity"),1.f);
    glBindTexture(GL_TEXTURE_2D,tag.texture);
    glDrawArrays(GL_TRIANGLES,0,6);
}
