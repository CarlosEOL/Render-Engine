// The pilot's combiner sits above the three slanted cockpit displays. Project
// it in hull space like ExplorerInteraction so even distant systems stay pickable.
namespace FlightGlass {
constexpr glm::vec2 units(672,272);
Gdiplus::RectF Button(int control){
    if(control==6)return {492,9,48,40};
    if(control==7)return {608,9,48,40};
    if(control==8)return {462,213,194,47};
    return {16.f+216*(control%3),58.f+76*(control/3),208,68};
}
}

glm::vec2 WindowManager::FlightNavigation::Center(int control)const{
    const auto b=FlightGlass::Button(control);
    return origin+size*glm::vec2(b.X+b.Width*.5f,b.Y+b.Height*.5f)/FlightGlass::units;
}

bool WindowManager::CanUseFlightNav()const{
    return shipFocus && pilot.Active() && !cabin.walking && !replica && !pilotPending &&
        riding==Multiplayer::MaxShips && !flight.active && Multiplayer::FtlEquipped(shipVariant,fighterHull);
}

void WindowManager::PrepareFlightNav(){
    auto& nav=flightNav;
    nav={};
    shipPrompts.back().label.clear();
    const int here=inStarSystem?activeSystemTarget:0;
    const auto addSystem=[&](int id,const auto& planets,const std::string& host){
        nav.targets.reserve(nav.targets.size()+planets.size()+3);
        for(int i=0;i<int(planets.size());++i){
            const auto& p=planets[i];
            const bool mouth=id==-2 && i==WormholePhysics::SaturnIndex;
            if((id==here && i==pilot.body) || p.wormhole || (p.gas && !mouth))continue;
            nav.targets.push_back({id,i,mouth?"Saturn wormhole":p.name,host,p.color});
        }
    };
    // Include the system selected in the finder as well as the local system
    // and the two permanent routes. Resolve full catalogue data only on burn.
    if(inStarSystem && !starSystem.IsCore())
        addSystem(here,starSystem.Planets(),here==-2?"Solar System":starSystem.Host().name);
    if(pendingSystemTarget!=here && pendingSystemTarget!=0 && pendingSystemTarget!=-2 &&
       previewSystem.Host().id==pendingSystemTarget && !previewSystem.IsCore())
        addSystem(pendingSystemTarget,previewSystem.Planets(),previewSystem.Host().name);
    for(int i=0;i<3;++i){
        if(!here && i==pilot.body)continue;
        const auto& p=InterstellarWorlds::Get(i);
        nav.targets.push_back({0,i+1,p.name,"Gargantua",p.color});
    }
    if(here!=-2)addSystem(-2,StarSystem::SolarCatalogue().Planets(),"Solar System");
    if(navigationSelectionValid){
        const auto it=std::find_if(nav.targets.begin(),nav.targets.end(),[&](const auto& target){
            return target.system==navigationSelection.system && target.body==navigationSelection.body;
        });
        if(it!=nav.targets.end())std::rotate(nav.targets.begin(),it,it+1);
    }
}

void WindowManager::ClickFlightNav(){
    auto& nav=flightNav;
    if(!CanUseFlightNav())return;
    if(nav.targets.empty()){
        PrepareFlightNav();
        return;
    }
    if(nav.hot<0)return;
    if(nav.hot==nav.previous || nav.hot==nav.next){
        const int pages=(int(nav.targets.size())+nav.perPage-1)/nav.perPage;
        nav.page=(nav.page+pages+(nav.hot==nav.next?1:-1))%pages;
        nav.selected=-1;
    }else if(nav.hot<nav.perPage){
        nav.selected=nav.page*nav.perPage+nav.hot;
    }else if(nav.hot==nav.burn && nav.selected>=0){
        const auto& target=nav.targets[nav.selected];
        if(FlightBlockReason(target.system))return;
        const auto entry=navigationCatalog.Object(target.system,target.body,simulationTime);
        if(entry.kind!=NavigationEntry::Kind::Planet || entry.system!=target.system ||
           entry.body!=target.body || !navigationCatalog.Visible(entry)){
            EndShipFocus();
            ShowStatusToast("FTL destination unavailable");
            return;
        }
        EndShipFocus();
        ActivateNavigation(NavigationPanel::Action::Select,entry);
        BeginSystemFlight(&entry,true,true);
    }
}

bool WindowManager::FlightNavPanel(glm::vec2 viewport,bool draw){
    using namespace SuitPanel;
    using FlightGlass::Button;
    using FlightGlass::units;
    auto& nav=flightNav;
    const auto look=ExplorerInteraction::CockpitLook();
    const auto offset=ExplorerInteraction::FlightNavScreen()-ExplorerInteraction::CockpitEye();
    const float fov=ExplorerInteraction::PanelFov(viewport.x/viewport.y);
    const float scale=.5f*viewport.y/(std::tan(glm::radians(.5f*fov))*glm::dot(offset,look));
    const auto up=glm::vec3(0,look.z,-look.y);
    nav.size=units*(1.15f*scale/units.x);
    nav.origin=.5f*(viewport-nav.size)-glm::vec2(0,glm::dot(offset,up)*scale);
    const auto p=(shipCursor-nav.origin)*units/nav.size;
    const bool inside=p.x>=0 && p.y>=0 && p.x<units.x && p.y<units.y;
    const int first=nav.page*nav.perPage;
    const int count=std::min(nav.perPage,int(nav.targets.size())-first);
    nav.hot=-1;
    if(inside)for(int i=0;i<=nav.burn;++i){
        if(i>=count && i<nav.perPage)continue;
        if(Button(i).Contains(p.x,p.y))nav.hot=i;
    }
    if(!draw)return inside;

    auto& tag=shipPrompts.back();
    const auto* selected=nav.selected>=0?&nav.targets[nav.selected]:nullptr;
    const char* reason=selected?FlightBlockReason(selected->system):nullptr;
    const int w=std::max(1,int(nav.size.x)),h=std::max(1,int(nav.size.y));
    const int fuel=int(pilot.fuel),here=inStarSystem?activeSystemTarget:0;
    const auto key=std::to_string(nav.page)+"/"+std::to_string(nav.hot)+"/"+
        std::to_string(nav.selected)+"/"+std::to_string(fuel)+"/"+(reason?reason:"");
    if(tag.width==w && tag.height==h && tag.label==key)return inside;
    std::vector<unsigned char> pixels;
    if(!Render(w,h,pixels,[&](Graphics& g){
        g.ScaleTransform(w/units.x,h/units.y);
        const Color line(87,149,164),ink(5,26,34),amber(255,193,105);
        const auto kg=[](int n){return std::to_wstring(n)+L" kg";};
        Box(g,{1,1,670,270},12,Color(224,5,20,32),line);
        Text(g,L"FTL NAVIGATION",20,29,216,22,cyan);
        Text(g,L"FUEL   "+kg(fuel),240,29,225,19,white,StringAlignmentFar);
        for(int i:{nav.previous,nav.next}){
            const auto b=Button(i);
            Box(g,b,6,nav.hot==i?cyan:ink,line);
            Text(g,i==nav.previous?L"<":L">",b.X,28,b.Width,24,nav.hot==i?ink:cyan,StringAlignmentCenter);
        }
        const int pages=(int(nav.targets.size())+nav.perPage-1)/nav.perPage;
        Text(g,std::to_wstring(nav.page+1)+L" / "+std::to_wstring(pages),540,29,68,17,white,StringAlignmentCenter);
        for(int i=0;i<count;++i){
            const auto& target=nav.targets[first+i];
            const auto b=Button(i);
            const bool chosen=nav.selected==first+i,hot=nav.hot==i;
            Box(g,b,7,chosen?Color(18,80,88):hot?Color(24,59,75):Color(202,13,38,53),
                chosen || hot?cyan:Color(53,84,100));
            const auto rgb=glm::clamp(target.color*255.f,0.f,255.f);
            SolidBrush globe(Color(BYTE(rgb.r),BYTE(rgb.g),BYTE(rgb.b)));
            g.FillEllipse(&globe,b.X+11,b.Y+24,20.f,20.f);
            const int cost=int(Multiplayer::FtlCostKg(here,target.system));
            Text(g,SpawnPanel::Wide(target.name),b.X+42,b.Y+22,156,19,white);
            Text(g,SpawnPanel::Wide(target.host)+L"   /   "+kg(cost),b.X+42,b.Y+46,156,15,
                fuel<cost?amber:chosen?cyan:sub);
        }
        const int cost=selected?int(Multiplayer::FtlCostKg(here,selected->system)):0;
        const auto info=reason?SpawnPanel::Wide(reason):selected?
            SpawnPanel::Wide(selected->name)+L"   /   "+kg(fuel-cost)+L" left":L"Select a destination";
        Text(g,info,20,236,424,18,reason?amber:white);
        const bool ready=selected && !reason;
        const auto b=Button(nav.burn);
        Box(g,b,7,ready?(nav.hot==nav.burn?white:cyan):ink,ready?cyan:line);
        Text(g,selected?L"BURN   "+kg(cost):L"BURN FTL",b.X,236,b.Width,19,ready?ink:quiet,StringAlignmentCenter);
    }))return inside;
    UploadPanel(tag.texture,w,h,pixels);
    tag.label=key;tag.width=w;tag.height=h;
    return inside;
}
