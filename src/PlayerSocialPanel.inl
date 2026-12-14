void WindowManager::SocialPanel::Scroll(double delta){
    InteractionList::Scroll(selected,wheel,delta,count);
}

int WindowManager::SocialPanel::Hit(glm::vec2 mouse)const{
    return open?InteractionList::Layout::Hit(mouse,origin,size,count,true):-1;
}

void WindowManager::DrawSocialPanel(glm::vec2 viewport){
    auto& panel=socialPanel;
    if(!panel.open || panel.count<1 || panel.count>int(panel.labels.size()) || viewport.x<1 || viewport.y<1)return;
    const int dpi=GetDpiForWindow(glfwGetWin32Window(window));
    const auto anchor=InteractionList::Project(interactionOffset,cameraFront,cameraUp,fieldOfView,viewport);
    const InteractionList::Layout layout(panel.count,anchor,viewport,dpi,true);
    panel.size=layout.size;
    panel.origin=layout.origin;

    // A request can change while F is held. Cache the visible contents only.
    auto key=panel.title+'\n'+panel.name+'\n'+std::to_string(int(panel.state.status))+
        '/'+std::to_string(panel.selected);
    for(int i=0;i<panel.count;++i)key+='\n'+panel.labels[i];
    auto& tag=socialPrompt;
    const int w=int(panel.size.x),h=int(panel.size.y);
    if(!tag.texture || tag.width!=w || tag.height!=h || tag.label!=key){
        std::vector<unsigned char> pixels;
        if(!SuitPanel::Render(w,h,pixels,[&](auto& g){
            auto title=ChatPanel::Wide(panel.name);
            if(panel.state.status!=Multiplayer::SocialStatus::None)
                title+=L"   \u00b7   "+ChatPanel::Wide(panel.title);
            layout.Caption(g,title);
            for(int i=0;i<panel.count;++i)
                layout.Paint(g,i,ChatPanel::Wide(panel.labels[i]),panel.selected==i);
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
