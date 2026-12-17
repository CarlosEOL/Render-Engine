namespace CompanionUI {
constexpr int count=5;
}

void WindowManager::CompanionPanel::Scroll(double delta){
    InteractionList::Scroll(selected,wheel,delta,CompanionUI::count);
}

int WindowManager::CompanionPanel::Hit(glm::vec2 mouse)const{
    return open?InteractionList::Layout::Hit(mouse,origin,size,CompanionUI::count,true):-1;
}

void WindowManager::DrawCompanionPanel(glm::vec2 viewport){
    auto& panel=companionPanel;
    if(!panel.open || viewport.x<1 || viewport.y<1)return;
    const int dpi=GetDpiForWindow(glfwGetWin32Window(window));
    const auto anchor=InteractionList::Project(interactionOffset,cameraFront,cameraUp,fieldOfView,viewport);
    const InteractionList::Layout layout(CompanionUI::count,anchor,viewport,dpi,true);
    panel.size=layout.size;
    panel.origin=layout.origin;

    const bool held=!companionMotion.loose,aboard=RescueDeck();
    const std::string name=Hybrid::Name(companion.species);
    const auto key=name+"/"+std::to_string(panel.selected)+(held?"/held":"")+(aboard?"/deck":"");
    auto& tag=companionPrompt;
    const int w=int(panel.size.x),h=int(panel.size.y);
    if(!tag.texture || tag.width!=w || tag.height!=h || tag.label!=key){
        std::vector<unsigned char> pixels;
        if(!SuitPanel::Render(w,h,pixels,[&](auto& g){
            layout.Caption(g,ChatPanel::Wide(name)+(held?L"   \u00b7   Carried":L""));
            const wchar_t* labels[CompanionUI::count]={held?L"Set down":L"Pick up",L"Follow",L"Stay",
                aboard?L"Find food (surface only)":L"Find food",aboard?L"Hunt (surface only)":L"Hunt"};
            for(int i=0;i<CompanionUI::count;++i)
                layout.Paint(g,i,labels[i],i==panel.selected,!aboard || i<3);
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

// Cache the lettering and four independent sprites. The moving shell,
// pulse and confirmation mark only change their transforms each frame.
void WindowManager::DrawHybridFeedback(glm::vec2 viewport,float seconds){
    using namespace SuitPanel;
    using namespace Gdiplus;
    const bool hatched=!companion.readyAt;
    const unsigned label=companion.species+(hatched?Hybrid::speciesCount:0);
    constexpr glm::vec2 card(354,94),icon(72,72);
    const Color mint(106,248,207),gold(255,204,114);
    for(unsigned layer=0;layer<hybridLayers.size();++layer){
        auto& texture=hybridLayers[layer];
        if(texture && (layer || label==hybridLabel))continue;
        const auto size=layer?icon:card;
        const int w=int(2*size.x),h=int(2*size.y);
        std::vector<unsigned char> pixels;
        if(!Render(w,h,pixels,[&](Graphics& g){
            g.ScaleTransform(2,2);
            if(!layer){
                const std::string name=Hybrid::Name(companion.species);
                Box(g,{1,1,352,92},14,Color(241,6,21,34),Color(133,76,174,179));
                Text(g,hatched?L"COMPANION HATCHED":L"SCAN SUCCESSFUL",94,21,248,13,hatched?gold:mint);
                Text(g,std::wstring(name.begin(),name.end())+L" hybrid",93,46,245,22,white);
                Text(g,hatched?L"Hold F for commands":L"Incubating for 60 s     N for status",94,72,245,14,sub);
                return;
            }
            g.TranslateTransform(36,36);
            if(layer==1 || layer==2){
                GraphicsPath shell;
                shell.AddLine(-17,1,-10,-3);
                shell.AddLine(-3,3,3,-3);
                shell.AddLine(10,2,17,1);
                if(layer==1)shell.AddBezier(17,1,15,-30,-15,-30,-17,1);
                else shell.AddBezier(17,1,17,26,-17,26,-17,1);
                shell.CloseFigure();
                SolidBrush surface(layer==1?Color(29,108,122):Color(16,65,85));
                Pen edge(cyan,1.7f);
                edge.SetLineJoin(LineJoinRound);
                g.FillPath(&surface,&shell);
                g.DrawPath(&edge,&shell);
            }else if(layer==3){
                Pen tick(gold,3.6f);
                tick.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
                g.DrawLine(&tick,-10,0,-3,7);
                g.DrawLine(&tick,-3,7,11,-8);
            }else{
                Pen rim(mint,1.5f);
                g.DrawEllipse(&rim,-33,-33,66,66);
            }
        }))return;
        UploadPanel(texture,w,h,pixels);
    }
    hybridLabel=label;
    const float scale=std::min({GetDpiForWindow(glfwGetWin32Window(window))/96.f,
                                .92f*viewport.x/card.x,.22f*viewport.y/card.y});
    const float enter=glm::smoothstep(0.f,.28f,seconds);
    const float fade=glm::smoothstep(3.9f,4.5f,seconds);
    const glm::vec2 center(viewport.x*.5f,viewport.y*.74f+scale*(16*(1-enter)+8*fade));
    const auto sprite=[&](unsigned layer,float y,float zoom,float opacity){
        const auto at=center+glm::vec2(layer?-130.f:0.f,y)*scale;
        const auto ndc=(2.f*at/viewport-1.f)*glm::vec2(1,-1);
        const auto half=(layer?icon:card)*(scale*zoom)/viewport;
        glUniform4f(glGetUniformLocation(overlayProgram,"bounds"),ndc.x,ndc.y,half.x,half.y);
        glUniform1f(glGetUniformLocation(overlayProgram,"opacity"),opacity*enter*(1-fade));
        glBindTexture(GL_TEXTURE_2D,hybridLayers[layer]);
        glDrawArrays(GL_TRIANGLES,0,6);
    };
    sprite(0,0,1,1);
    const float reveal=glm::smoothstep(.64f,1.13f,seconds);
    const float pulse=glm::fract(seconds*.82f);
    sprite(4,0,.62f+.48f*pulse,.72f*(1-pulse));
    // The scanner seals the pod during the scan gesture. On hatching the
    // shell splits and recedes, revealing the confirmation mark.
    const float split=hatched?reveal:1.f-reveal;
    const float shake=hatched?2.f*std::sin(seconds*30.f)*(1-reveal):0.f;
    const float shellOpacity=hatched?1.f-.85f*reveal:1.f-.55f*reveal;
    sprite(1,shake-13*split,1,shellOpacity);
    sprite(2,shake+13*split,1,shellOpacity);
    sprite(3,0,.35f+(hatched?1.18f:.65f)*reveal+.18f*std::sin(reveal*3.14159f),reveal);
}
