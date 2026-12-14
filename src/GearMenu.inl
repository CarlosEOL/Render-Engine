// The attachment panel borrows the inventory's input and cursor lifecycle.
void WindowManager::AcquireMod(int part){
    if(part<0 || part>=GearMods::skinFirst)return;
    if(!astronaut.active || eva.active || RescueBusy() || astronaut.SwimmingFully()){
        ShowStatusToast("Enter astronaut mode on dry ground first");
        return;
    }
    const unsigned amount=++gearBag.stock[part];
    ShowStatusToast(std::string(GearMods::parts[part].name)+"   "+std::to_string(amount)+" in pouch   N attachments");
}

void WindowManager::OpenMods(){
    const int model=HandViewModel();
    if(model<0 || zoomDragging)return;
    SetInventoryOpen(true);
    auto& p=modPanel;
    p.model=model;
    p.pressed=p.lastSelection=-1;
    p.scroll=0;
    p.selected=0;
    for(int i=0;i<GearMods::count;++i)if(GearMods::Compatible(model,i)){
        p.selected=i;
        if(model!=GearMods::butterfly || GearMods::Installed(surfaceVehicles[cargoSlot].modMask,i))break;
    }
    speedToastUntil=0;
}

void WindowManager::ScrollMods(double delta){
    auto& p=modPanel;
    if(!p.Open())return;
    p.scroll-=glm::clamp(delta,-12.,12.);
    const int steps=int(p.scroll);
    p.scroll-=steps;
    for(int j=0;j<std::abs(steps);++j){
        for(int k=0;k<GearMods::count;++k){
            p.selected=(p.selected+(steps>0?1:-1)+GearMods::count)%GearMods::count;
            if(GearMods::Compatible(p.model,p.selected))break;
        }
    }
}

void WindowManager::ToggleMod(int part){
    auto& item=surfaceVehicles[cargoSlot];
    if(item.model!=HandViewModel() || !GearMods::Compatible(item.model,part))return;
    if(modPanel.Open())modPanel.selected=part;
    if(!gearBag.Toggle(item.model,item.modMask,part)){
        ShowStatusToast("Tab   Search #attachment to fill the pouch");
        return;
    }
    const auto action=GearMods::Installed(item.modMask,part)?" installed":" returned to pouch";
    ShowStatusToast(std::string(GearMods::parts[part].name)+action);
    sceneCacheValid=false;
}

void WindowManager::SwitchMod(int part){
    auto& item=surfaceVehicles[cargoSlot];
    if(!modPanel.Open() || modPanel.model!=HandViewModel() || item.model!=modPanel.model)return;
    if(!GearMods::ToggleEffect(item.model,item.modMask,part))return;
    modPanel.selected=part;
    sceneCacheValid=false;
    speedToastUntil=0;
}

void WindowManager::CycleMods(int option){
    // The original B shortcuts cycle only owned looks, using the same
    // inventory transaction as clicking the panel.
    const auto& item=surfaceVehicles[cargoSlot];
    if(!PickupMesh::Wardrobe::Supports(HandViewModel()))return;
    if(option==2){
        if(GearMods::Compatible(item.model,GearMods::rail))ToggleMod(GearMods::rail);
        else ShowStatusToast("Integrated mount   N attachments");
        return;
    }
    const int begin=option?GearMods::light:GearMods::reflex;
    const int end=option?GearMods::laser:GearMods::dual;
    int current=-1;
    for(int i=begin;i<=end;++i)
        if(GearMods::Installed(item.modMask,i)){current=i;break;}
    for(int i=std::max(begin,current+1);i<=end;++i)
        if(GearMods::Compatible(item.model,i) && gearBag.stock[i]){ToggleMod(i);return;}
    if(current>=0)ToggleMod(current);
    else ShowStatusToast("N   Attachments   Tab   Search #attachment");
}

void WindowManager::ModMouse(int button,int action){
    if(button==GLFW_MOUSE_BUTTON_RIGHT && action==GLFW_PRESS){SetInventoryOpen(false);return;}
    if(button!=GLFW_MOUSE_BUTTON_LEFT)return;
    int w,h;
    double x,y;
    glfwGetWindowSize(window,&w,&h);
    glfwGetCursorPos(window,&x,&y);
    const GearPanel::Layout layout(w-scenePanel.Width(),h,GetDpiForWindow(glfwGetWin32Window(window)),modPanel.model);
    const int hit=layout.Hit(x,y,surfaceVehicles[cargoSlot].modMask);
    if(action==GLFW_PRESS){modPanel.pressed=hit;return;}
    const int pressed=modPanel.pressed;
    modPanel.pressed=GearPanel::none;
    if(pressed==hit)ModAction(hit);
}

void WindowManager::ModAction(int hit){
    if(!modPanel.Open())return;
    if(hit==GearPanel::close)SetInventoryOpen(false);
    else if(hit>=GearPanel::powerBase)SwitchMod(hit-GearPanel::powerBase);
    else if(hit>=0)ToggleMod(hit);
}

void WindowManager::DrawMods(){
    auto& p=modPanel;
    int w,h;
    double x,y;
    glfwGetWindowSize(window,&w,&h);
    w-=scenePanel.Width();
    if(w<1 || h<1)return;
    glfwGetCursorPos(window,&x,&y);
    const GearPanel::Layout layout(w,h,GetDpiForWindow(glfwGetWin32Window(window)),p.model);
    const auto mask=surfaceVehicles[cargoSlot].modMask;
    const int hover=layout.Hit(x,y,mask);
    if(!p.texture || p.w!=layout.w || p.h!=layout.h || p.hover!=hover ||
       p.selected!=p.lastSelection || mask!=p.mask || gearBag!=p.bag){
        std::vector<unsigned char> pixels;
        if(!GearPanel::Render(layout,p.model,gearBag,mask,p.selected,hover,pixels))return;
        UploadPanel(p.texture,layout.w,layout.h,pixels);
        p.w=layout.w;p.h=layout.h;p.hover=hover;p.lastSelection=p.selected;p.mask=mask;p.bag=gearBag;
    }
    glUniform4f(glGetUniformLocation(overlayProgram,"bounds"),(2.f*layout.x+p.w)/w-1,
                1-(2.f*layout.y+p.h)/h,float(p.w)/w,float(p.h)/h);
    glUniform1f(glGetUniformLocation(overlayProgram,"opacity"),1);
    glBindTexture(GL_TEXTURE_2D,p.texture);
    glDrawArrays(GL_TRIANGLES,0,6);
}
