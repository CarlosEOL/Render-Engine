namespace CompanionUI {
using namespace Gdiplus;
constexpr int count=5;
constexpr glm::vec2 extent(352,394);
RectF Row(int index){return {14,78.f+54*index,324,48};}

void Icon(Graphics& g,int command,bool held,float center,Color color){
    const auto state=g.Save();
    g.TranslateTransform(42,center);
    Pen p(color,2.f);
    p.SetLineJoin(LineJoinRound);
    p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    switch(command){
    case 0:{
        const int d=held?-1:1;
        g.DrawLine(&p,-10,10,10,10);
        g.DrawLine(&p,0,-10,0,5);
        g.DrawLine(&p,-6,-2-2*d,0,-2-8*d);
        g.DrawLine(&p,6,-2-2*d,0,-2-8*d);
        break;
    }
    case 1:
        for(int x:{-9,1}){
            g.DrawLine(&p,x,-8,x+8,0);
            g.DrawLine(&p,x+8,0,x,8);
        }
        break;
    case 2:
        g.DrawEllipse(&p,-11,-11,22,22);
        for(int x:{-3,3})g.DrawLine(&p,x,-4,x,4);
        break;
    case 3:
        g.DrawBezier(&p,-7,7,-15,-9,4,-6,10,-11);
        g.DrawBezier(&p,10,-11,10,3,6,10,-7,7);
        g.DrawLine(&p,-10,10,3,-2);
        break;
    case 4:
        g.DrawEllipse(&p,-8,-8,16,16);
        for(int d:{-1,1}){
            g.DrawLine(&p,0,12*d,0,5*d);
            g.DrawLine(&p,12*d,0,5*d,0);
        }
        break;
    }
    g.Restore(state);
}

void Paint(Graphics& g,const std::string& name,bool held,bool aboard,int selected){
    using namespace SuitPanel;
    const Color ink(5,28,36),amber(255,195,115);
    Box(g,{1,1,350,392},14,Color(233,6,19,31),Color(103,154,174));
    Text(g,L"COMPANION",21,21,186,13,cyan);
    Text(g,std::wstring(name.begin(),name.end()),20,49,216,25,white);
    if(held){
        Box(g,{244,35,88,27},12,Color(25,67,75));
        Text(g,L"Carried",244,48,88,14,cyan,StringAlignmentCenter);
    }
    const wchar_t* labels[count]={held?L"Set down":L"Pick up",L"Follow",L"Stay",L"Find food",L"Hunt"};
    for(int i=0;i<count;++i){
        const auto row=Row(i);
        const bool hot=i==selected,disabled=aboard && i>=3;
        const Color accent=disabled?amber:cyan;
        const float cy=row.Y+row.Height*.5f;
        Box(g,row,7,hot?accent:Color(191,20,40,56));
        Icon(g,i,held,cy,hot?ink:disabled?quiet:cyan);
        Text(g,labels[i],68,cy,140,19,hot?ink:disabled?quiet:white);
        if(disabled)Text(g,L"Surface only",210,cy,112,14,hot?ink:sub,StringAlignmentFar);
        else if(hot)Text(g,L">",291,cy,30,21,ink,StringAlignmentFar);
    }
    Text(g,L"Scroll to select    /    Left-click to confirm",16,356,320,15,white,StringAlignmentCenter);
    Text(g,L"Release F or right-click to cancel",16,377,320,14,sub,StringAlignmentCenter);
}
}

void WindowManager::CompanionPanel::Scroll(double delta){
    if(!std::isfinite(delta))return;
    // Retain fractional wheel ticks from touchpads across input events.
    wheel+=delta;
    const double steps=std::trunc(wheel+std::copysign(1e-9,wheel));
    wheel-=steps;
    constexpr int count=CompanionUI::count;
    selected=(selected-int(std::fmod(steps,count))+count)%count;
}

int WindowManager::CompanionPanel::Hit(glm::vec2 mouse)const{
    if(!open || size.x<=0 || size.y<=0)return -1;
    const auto p=(mouse-origin)*CompanionUI::extent/size;
    for(int i=0;i<CompanionUI::count;++i)if(CompanionUI::Row(i).Contains(p.x,p.y))return i;
    return -1;
}

void WindowManager::DrawCompanionPanel(glm::vec2 viewport){
    auto& panel=companionPanel;
    if(!panel.open || viewport.x<1 || viewport.y<1)return;
    const auto units=CompanionUI::extent;
    const int dpi=GetDpiForWindow(glfwGetWin32Window(window));
    const float scale=std::min({dpi/96.f,.94f*viewport.x/units.x,.90f*viewport.y/units.y});
    panel.size=glm::max(glm::vec2(1),glm::round(units*scale));
    // Leave the companion visible beside the list while aiming at it.
    panel.origin=glm::round((viewport-panel.size)*.5f);
    if(viewport.x*.5f>=panel.size.x+48*scale)panel.origin.x=std::round(viewport.x*.5f+32*scale);

    const bool held=!companionMotion.loose,aboard=RescueDeck();
    const std::string name=Hybrid::Name(companion.species);
    const auto key=name+"/"+std::to_string(panel.selected)+(held?"/held":"")+(aboard?"/deck":"");
    auto& tag=companionPrompt;
    const int w=int(panel.size.x),h=int(panel.size.y);
    if(!tag.texture || tag.width!=w || tag.height!=h || tag.label!=key){
        std::vector<unsigned char> pixels;
        if(!SuitPanel::Render(w,h,pixels,[&](auto& g){
            g.ScaleTransform(w/units.x,h/units.y);
            CompanionUI::Paint(g,name,held,aboard,panel.selected);
        }))return;
        UploadPanel(tag.texture,w,h,pixels);
        tag.label=key;tag.width=w;tag.height=h;tag.dpi=dpi;
    }
    const auto center=((2.f*panel.origin+panel.size)/viewport-1.f)*glm::vec2(1,-1);
    const auto half=panel.size/viewport;
    glUniform4f(glGetUniformLocation(overlayProgram,"bounds"),center.x,center.y,half.x,half.y);
    glUniform1f(glGetUniformLocation(overlayProgram,"opacity"),1.f);
    glBindTexture(GL_TEXTURE_2D,tag.texture);
    glDrawArrays(GL_TRIANGLES,0,6);
}
