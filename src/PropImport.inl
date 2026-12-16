// The game owns the catalog and the preview. The worker only reads local files.
void WindowManager::DropCallback(GLFWwindow* window,int count,const char** paths){
    if(!paths || count<=0)return;
    auto& manager=*static_cast<WindowManager*>(glfwGetWindowUserPointer(window));
    auto& pending=manager.propImport;
    bool accepted=false;
    for(int i=0;i<count && pending.files.size()<8;++i){
        if(!paths[i])continue;
        const std::string path(paths[i]);
        const size_t dot=path.rfind('.');
        if(dot==std::string::npos)continue;
        auto ext=path.substr(dot);
        for(auto& c:ext)c=char(std::tolower(static_cast<unsigned char>(c)));
        if(ext!=".fbx" && ext!=".obj" && ext!=".zip")continue;
        pending.files.push_back(path);
        accepted=true;
    }
    if(!accepted){manager.ShowStatusToast("Drop an OBJ, FBX or ZIP file   Queue limit 8");return;}
    manager.PollPropImport();
}

void WindowManager::PollPropImport(){
    auto& p=propImport;
    if(p.model)return;
    if(!p.loading.valid()){
        if(p.files.empty())return;
        auto path=std::move(p.files.front());
        p.files.pop_front();
        try{
            p.loading=std::async(std::launch::async,[file=std::move(path)]{
                ImportResult result;
                auto model=std::make_shared<SharedProp::Model>();
                if(PropLoader::Load(std::filesystem::path(std::u8string(file.begin(),file.end())),*model,result.error))result.model=std::move(model);
                return result;
            });
            ShowStatusToast("Reading model...");
        }catch(...){ShowStatusToast("Could not start model import");}
        return;
    }
    if(p.loading.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
    ImportResult result;
    try{result=p.loading.get();}catch(...){result.error="Could not import model";}
    if(!result.model){
        ShowStatusToast(result.error);
        std::cerr<<"[Import] "<<result.error<<"\n";
        return;
    }
    EndShipFocus();EndPilotLook();CancelPlacement();CloseSpawnMenu();SetInventoryOpen(false);
    engineMenu.Reset();typingChat=false;leaveSeatStart=-1;
    if(zoomDragging){ReleaseCapture();zoomDragging=false;}
    p.restoreMouse=mouseCaptured;
    p.restoreHome=mainMenu.Visible();
    if(p.restoreHome)mainMenu.Hide();
    if(mouseCaptured)SetMouseCaptured(false);
    p.model=std::move(result.model);
    p.online=session.Active();
    p.pressed=PropPanel::none;
    p.dirty=true;
    speedToastUntil=0;
}

void WindowManager::PropAction(int action){
    using namespace SharedProp;
    auto& p=propImport;
    if(!p.model || action==PropPanel::none)return;
    auto& m=*p.model;
    p.dirty=true;
    switch(action){
    case PropPanel::handling:
        m.handling=Handling((unsigned(m.handling)+1)%4);
        m.size=std::min(m.size,MaxSize(m.handling));
        return;
    case PropPanel::animation:
        m.animation=Animation((unsigned(m.animation)+1)%4);
        return;
    case PropPanel::size:{
        constexpr float sizes[]={.1f,.25f,.5f,.75f,1.f,1.5f,2.f,5.f,10.f};
        const auto next=std::upper_bound(std::begin(sizes),std::end(sizes),m.size);
        m.size=next==std::end(sizes) || *next>MaxSize(m.handling)?sizes[0]:*next;
        return;
    }
    case PropPanel::confirm:
        // Never publish an import confirmed on a local-only preview.
        if(p.online!=session.Active()){
            p.online=session.Active();
            ShowStatusToast("Session changed   Review sharing and confirm again");
            return;
        }
        if(p.online){
            if(!session.SubmitProp(p.model)){
                ShowStatusToast("Could not share   Check the local server connection or catalog capacity");
                return;
            }
            ShowStatusToast(session.Client()?"Upload queued   Check Tab for #custom":"Shared   Tab   #custom");
        }else{
            if(offlineProps.size()>=limit){ShowStatusToast("Local prop catalog full");return;}
            const auto model=Decode(Encode(m));
            if(!model){ShowStatusToast("Model could not be prepared");return;}
            offlineProps.push_back(model);
            ShowStatusToast("Imported   Tab   #custom");
        }
        SyncProps();
        break;
    case PropPanel::viewer:ViewProp(m);break;
    case PropPanel::cancel:break;
    default:return;
    }
    p.model.reset();
    if(action!=PropPanel::viewer){
        if(p.restoreHome)mainMenu.Show(AppMenu::Page::Home);
        else if(p.restoreMouse && isFocused)SetMouseCaptured(true);
    }
    p.restoreHome=p.restoreMouse=false;
}

void WindowManager::PropMouse(int button,int action){
    if(button!=GLFW_MOUSE_BUTTON_LEFT)return;
    int w,h;double x,y;
    glfwGetWindowSize(window,&w,&h);
    glfwGetCursorPos(window,&x,&y);
    const PropPanel::Layout l(w-scenePanel.Width(),h,GetDpiForWindow(glfwGetWin32Window(window)));
    const int hit=l.Hit(x,y);
    if(action==GLFW_PRESS)propImport.pressed=hit;
    else{
        const int pressed=propImport.pressed;
        propImport.pressed=PropPanel::none;
        if(hit==pressed)PropAction(hit);
    }
}

void WindowManager::DrawPropImport(){
    int w,h;double x,y;
    glfwGetWindowSize(window,&w,&h);
    w-=scenePanel.Width();
    if(w<1 || h<1)return;
    glfwGetCursorPos(window,&x,&y);
    const PropPanel::Layout l(w,h,GetDpiForWindow(glfwGetWin32Window(window)));
    const int hover=l.Hit(x,y);
    auto& p=propImport;
    if(p.dirty || !p.texture || p.hover!=hover || p.width!=l.w || p.height!=l.h || p.online!=session.Active()){
        std::vector<unsigned char> pixels;
        if(!PropPanel::Render(l,*p.model,session.Active(),hover,pixels))return;
        UploadPanel(p.texture,l.w,l.h,pixels);
        p.width=l.w;p.height=l.h;p.hover=hover;p.online=session.Active();p.dirty=false;
    }
    glUniform4f(glGetUniformLocation(overlayProgram,"bounds"),(2.f*l.x+l.w)/w-1,
                1-(2.f*l.y+l.h)/h,float(l.w)/w,float(l.h)/h);
    glUniform1f(glGetUniformLocation(overlayProgram,"opacity"),1);
    glBindTexture(GL_TEXTURE_2D,p.texture);
    glDrawArrays(GL_TRIANGLES,0,6);
}

void WindowManager::ViewProp(const SharedProp::Model& model){
    if(InPlayerMode()){ShowStatusToast("Leave astronaut mode before opening the model viewer");return;}
    // The standalone viewer takes position/normal pairs and a bounded set of draw ranges.
    currentModelVertices.clear();
    currentModelVertices.reserve(model.vertices.size()*6);
    modelRanges.clear();
    glm::vec3 mid(0);
    for(const auto& v:model.vertices)mid.y=std::max(mid.y,v.position.y*.5f);
    for(const auto& v:model.vertices){
        const auto a=(v.position-mid)*2.f;
        currentModelVertices.insert(currentModelVertices.end(),{a.x,a.y,a.z,v.normal.x,v.normal.y,v.normal.z});
    }
    const int count=int(model.vertices.size());
    const int chunk=3*((count/3+511)/512);
    for(int i=0;i<count;i+=chunk){
        const int n=std::min(count-i,chunk);
        glm::vec3 tint(0);
        for(int j=0;j<n;++j)tint+=model.vertices[i+j].color;
        modelRanges.push_back({i,n,{tint/float(n)}});
    }
    modelPhysics.Reset();
    showingDefaultCube=showBlackHole=inStarSystem=quantumMode=false;
    mainMenu.Hide();scenePanel.SetVisible(false);
    ResetView();UpdateTitle();
    glBindBuffer(GL_ARRAY_BUFFER,VBO);
    glBufferData(GL_ARRAY_BUFFER,currentModelVertices.size()*sizeof(float),currentModelVertices.data(),GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER,0);
}

void WindowManager::SyncProps(){
    const bool online=session.Active();
    const auto& catalog=online?session.Props():offlineProps;
    if(propsOnline==online && Fleet::shared==catalog)return;
    const auto stale=[&](int id){
        if(!SharedProp::IsId(id))return false;
        const auto index=size_t(id-SharedProp::first);
        return index>=catalog.size() || catalog[index].get()!=Fleet::Shared(id);
    };
    if(stale(placement.id))CancelPlacement();
    if(stale(vehicleFocus.model) || (itemFocus && stale(surfaceVehicles[cargoSlot].model)))EndShipFocus();
    if(stale(surfaceVehicles[cargoSlot].model))DismissVehicle(cargoSlot);
    if(std::erase_if(placedProps,[&](const auto& item){return stale(item.model);}))placedDirty=true;
    for(auto& page:peerProps)page={};
    for(auto& object:remoteVehicles)if(stale(object.model))object={};
    const bool arrived=online && catalog.size()>Fleet::shared.size();
    propsOnline=online;
    Fleet::SetShared(catalog);
    astronaut.SetSharedProps(catalog);
    inventoryHud.width=0;
    shipPrompts.front().label.clear();
    if(!spawnMenu.entries.empty())RefreshSpawnProps();
    if(arrived && !propImport.model)ShowStatusToast("New prop   Tab   #custom");
}

void WindowManager::RefreshSpawnProps(){
    auto& menu=spawnMenu;
    const int selected=menu.Selected(),top=menu.topRow;
    std::erase_if(menu.entries,[](const auto& e){return SharedProp::IsId(e.id);});
    const auto path=PlayerSettingsPath(false);
    for(size_t i=0;i<Fleet::shared.size();++i){
        const auto& m=*Fleet::shared[i];
        const int id=SharedProp::first+int(i);
        menu.Add(id,m.name,Fleet::Get(id).tags,"Imported",SharedProp::Label(m.handling),
            std::string(SharedProp::Label(m.animation))+"   "+(Fleet::Portable(id)?"E to pick up or drop. ":"")+
            "Place multiple copies without using fleet slots.",SpawnCatalog::Props);
        if(!path.empty())menu.entries.back().favorite=GetPrivateProfileIntW(L"SpawnFavorites",
            SpawnPanel::Wide(m.name).c_str(),0,path.c_str())!=0;
    }
    menu.Filter();
    for(size_t i=0;i<menu.hits.size();++i)if(menu.entries[menu.hits[i]].id==selected){
        menu.cursor=int(i);menu.topRow=top;break;
    }
    spawnHud.pressed=spawnHud.hover=SpawnPanel::Nothing;
    spawnHud.dirty=true;
}
