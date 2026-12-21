// Refresh only while a terminal is open. Retain the hull id and generation
// across changes in range order so an arriving ship cannot steal a selection.
void WindowManager::DrawHubCommand(int width,int height){
#ifdef _WIN32
    using namespace SuitPanel;
    using namespace Gdiplus;
    const auto& h=concourse;
    const auto desk=HubCommand::DeskAt(fallingSuit.boots.pelvis);
    const auto now=glfwGetTime();
    const auto target=HubTarget(h.hub);
    const bool armed=now<h.armUntil,notice=now<h.noticeUntil;
    const auto key="command/"+std::to_string(h.hub)+"/"+std::to_string(desk)+"/"+
        std::to_string(h.track)+"/"+std::to_string(target)+"/"+std::to_string(armed)+"/"+
        std::to_string(static_cast<long long>(now*8))+(notice?h.notice:"");
    auto& tag=shipPrompts.back();
    if(tag.label!=key){
        const auto ships=WorldShips();
        const auto* hub=HubDeck::Find(ships,h.hub);
        if(!hub)return;
        const auto list=HubCommand::Traffic(*hub,ships);
        const auto* enemy=HubDeck::Find(ships,target);
        const bool owner=!session.Active() || Multiplayer::ShipPlayer(h.hub)==session.Self();
        const auto number=[](unsigned id){return L"#"+std::to_wstring(id+1);};
        const auto range=[](double d){
            if(d>=100000.)return std::to_wstring(std::llround(d/1000.))+L" km";
            if(d<1000.)return std::to_wstring(std::lround(d))+L" m";
            const auto hm=std::lround(d/100.);
            return std::to_wstring(hm/10)+L"."+std::to_wstring(hm%10)+L" km";
        };
        const int count=int(list.size());
        int pick=-1,inbound=0;
        for(int i=0;i<count;++i){
            if(list[i]->owner==h.track && h.trackGeneration==session.ShipGeneration(h.track))pick=i;
            if(!list[i]->Moored() && HubCommand::Closing(*hub,*list[i])>.5)++inbound;
        }
        constexpr int w=1052,high=608;
        std::vector<unsigned char> pixels;
        if(!SuitPanel::Render(w,high,pixels,[&](Graphics& g){
            const Color ink(249,5,16,28),rim(48,83,106),grid(33,66,84),paper(237,246,251),
                muted(149,179,201),aqua(102,235,221),gold(255,198,106),red(255,99,86);
            const auto text=[&](const std::wstring& s,float x,float y,float span,float size,Color color,bool right=false){
                Text(g,s,x,y,span,size,color,right?StringAlignmentFar:StringAlignmentNear);
            };
            Box(g,{1,1,w-2.f,high-2.f},19,ink,rim);
            text(desk==1?L"COMMAND    /    02    DEFENSE":L"COMMAND    /    01    TRAFFIC",30,32,395,16,desk?gold:aqua);
            text(std::to_wstring(inbound)+L" inbound    /    "+std::to_wstring(count)+L" contacts",30,72,395,27,paper);
            std::wstring status=L"Batteries on standby";
            if(enemy){
                const auto distance=glm::distance(hub->position,enemy->position);
                status=number(target)+(distance>Multiplayer::PulseRange?L"    Tracking":
                       HubCommand::Fire(*hub,*enemy,ships).target==target?L"    Engaging":L"    Holding fire");
                status+=L"    /    "+std::to_wstring(std::lround(enemy->health*100))+L"%";
            }
            text(status,426,34,590,24,enemy?red:aqua,true);
            text(L"Pulse range  2.5 km     /     Track limit  10 km",425,70,590,16,muted,true);
            const float cx=214,cy=291,radius=171;
            Pen line(grid,1.4f),edge(rim,1.4f),highlight(paper,2.3f);
            SolidBrush field(Color(9,27,40));
            g.FillEllipse(&field,cx-radius,cy-radius,2*radius,2*radius);
            for(float r:{radius*.25f,radius*.5f,radius*.75f,radius})
                g.DrawEllipse(r==radius?&edge:&line,cx-r,cy-r,r*2,r*2);
            for(float angle:{0.f,.785398f,1.570796f,2.356194f}){
                const float x=radius*std::sin(angle),y=radius*std::cos(angle);
                g.DrawLine(&line,cx-x,cy-y,cx+x,cy+y);
            }
            g.DrawEllipse(&highlight,cx-7.f,cy-7.f,14.f,14.f);
            text(L"01",cx-11,107,46,14,muted);
            text(L"04",cx+radius+7,cy,40,14,muted);
            text(L"07",cx-11,cy+radius+13,46,14,muted);
            text(L"10",cx-radius-26,cy,30,14,muted);
            const int top=std::clamp(pick-3,0,std::max(0,count-7));
            text(L"VESSEL",451,108,250,14,muted);
            text(L"RANGE",696,108,90,14,muted,true);
            text(L"CLOSING",801,108,115,14,muted,true);
            text(L"HULL",930,108,72,14,muted,true);
            if(!count)text(L"No ships detected in this orbital frame",451,265,541,22,muted);
            for(int i=0;i<count;++i){
                const auto& ship=*list[i];
                const auto p=HubCommand::Local(*hub,ship);
                const double d=glm::length(p),closing=HubCommand::Closing(*hub,ship);
                const float scale=float(radius/std::max(1.,glm::length(glm::dvec2(p.x,p.z)))*
                                      std::clamp(d/Multiplayer::PulseRange,.075,.98));
                const float x=cx+float(p.x)*scale,y=cy-float(p.z)*scale;
                const auto color=ship.owner==target?red:ship.Moored()?muted:closing>.5?gold:aqua;
                SolidBrush dot(color);
                g.FillEllipse(&dot,x-4.5f,y-4.5f,9.f,9.f);
                if(i==pick)g.DrawEllipse(&highlight,x-9.f,y-9.f,18.f,18.f);
                if(i<top || i>=top+7)continue;
                const float row=148.f+(i-top)*48.f;
                Box(g,{434,row-21,585,43},7,i==pick?Color(21,59,73):Color(12,31,45),i==pick?aqua:grid);
                const int model=ship.variant?SpawnCatalog::VariantId(ship.variant):
                    ship.fighter?SpawnCatalog::Fighter:ship.carrier?SpawnCatalog::Carrier:SpawnCatalog::Ship;
                auto name=session.ShipNickname(ship.owner);
                if(name.empty())name=SpawnCatalog::ShipName(model);
                text(number(ship.owner)+L"   "+ChatPanel::Wide(name),450,row,242,19,color);
                text(range(d),694,row,93,17,paper,true);
                text(ship.Moored()?L"Docked":std::to_wstring(std::llround(closing))+L" m/s",791,row,125,17,color,true);
                text(std::to_wstring(std::lround(ship.health*100))+L"%",924,row,77,17,paper,true);
            }
            text(L"Inbound",38,507,106,17,gold);
            text(L"Free flight",149,507,111,17,aqua);
            text(L"Hostile",290,507,95,17,red);
            std::wstring detail=L"W / S    Select a contact";
            if(pick>=0){
                const auto& ship=*list[pick];
                detail=number(ship.owner)+L"    ";
                if(session.Active())detail+=ChatPanel::Wide(session.PlayerName(Multiplayer::ShipPlayer(ship.owner)))+L"   /   ";
                const auto p=HubCommand::Local(*hub,ship);
                detail+=p.y>=0?range(p.y)+L" above":range(-p.y)+L" below";
                if(ship.Moored() || (session.Active() && session.HubProtected(h.hub,ship.owner)))detail+=L"   /   Protected";
                detail+=L"    ("+std::to_wstring(pick+1)+L" / "+std::to_wstring(count)+L")";
            }
            text(detail,431,506,583,17,paper,true);
            Box(g,{24,535,1004,52},9,armed?Color(78,31,32):Color(14,39,54),armed?red:rim);
            const auto prompt=notice?ChatPanel::Wide(h.notice):
                !owner?L"W / S    Select      /      Only the hub owner can flag ships":
                armed && pick>=0?L"Y    Confirm hostile "+number(h.track)+L"    /    Batteries will destroy this ship":
                L"W / S    Select       Enter    Flag hostile       Backspace    Cease fire";
            text(prompt,42,561,846,18,armed?red:paper);
            text(L"Esc    Leave",890,561,114,17,muted,true);
        }))return;
        tag.label=key;tag.width=w;tag.height=high;
        UploadPanel(tag.texture,w,high,pixels);
    }
    const float scale=std::min({1.12f,.93f*width/tag.width,.87f*height/tag.height});
    glUniform4f(overlayUniform.bounds,0,0,scale*tag.width/width,scale*tag.height/height);
    glUniform1f(overlayUniform.opacity,1);
    glBindTexture(GL_TEXTURE_2D,tag.texture);
    glDrawArrays(GL_TRIANGLES,0,6);
#endif
}
