// The world pass runs even when F is released. Read snapshots directly,
// never the last painted panel, which can belong to a different station.
void WindowManager::QueueGame(unsigned source,unsigned station,unsigned generation,const glm::mat4& transform){
    if(source>=Multiplayer::gameLimit || station>=4)return;
    const glm::vec3 distance(transform[3]);
    if(glm::dot(distance,distance)>25.f*25.f)return;
    Lounge::View view;
    float frame=Lounge::spinFrames;
    const bool online=session.Active();
    if(online){
        view=session.TableScene(source,station,frame);
        if(generation && generation!=view.generation)return;
    }else{
        const auto it=gamePanel.practice.find(Lounge::TableKey(source,station));
        if(it==gamePanel.practice.end())return;
        auto& table=it->second;
        const double now=glfwGetTime();
        table.Update(now,1,{});
        view=table.For(0,now);
        if(view.Slots())frame=Lounge::SpinFrame(table.deadline,now);
    }
    if(!view.generation || view.ship!=source || view.station!=station ||
       (view.Slots()?!view.round:!view.playing))return;
    const auto& panel=gamePanel.display;
    const unsigned discard=shipFocus && panel.ship==source && panel.station==station &&
        panel.generation==view.generation && panel.round==view.round?gamePanel.discard:0;
    if(astronaut.AddGamePieces(transform,view,online?session.Self():0,discard,frame))
        sceneCacheValid=false;
}

// The table remains part of the cabin. F only exposes its controls.
int WindowManager::NearbyGame(unsigned* source)const{
    using namespace Multiplayer;
    const bool hub=concourse.Inside(),aboard=pilot.Active() || hub;
    if(RescueBusy() || (hub?(concourse.InTransit() || fallingSuit.downed):aboard?(!RescueDeck() || cabin.seatTime>0 || cabin.amenities.Busy() ||
       !ShipAllowed(ShipOwner())):(!RescueSurface() || astronaut.Recovering())))return -1;
    const bool online=session.Active();
    const auto self=online?session.Self():0;
    if(self>=MaxPlayers)return -1;
    const auto point=hub?fallingSuit.boots.pelvis:aboard?glm::dvec3(cabin.ring.aboard?glm::transpose(cabin.ring.drive.Rotation())*cabin.Pelvis():
                                        cabin.Pelvis()):SuitInteractionPoint();
    const int body=hub?fallingSuit.body:aboard?pilot.body:inStarSystem?starSystem.LandingBody():landedPlanet;
    double reach=1.45;
    int index=-1;
    const unsigned deckOwner=aboard?PropDeck():gameLimit;
    unsigned key=deckOwner;
    auto check=[&](const ParkedVehicle& obj,unsigned owner,unsigned slot){
        if(!Fleet::Game(obj.model) || obj.cabinProp!=aboard || obj.condition.Destroyed())return;
        if(aboard?obj.deck.owner!=deckOwner:!VehicleHere(obj,body))return;
        const auto local=aboard?glm::transpose(obj.deck.axes)*(point-obj.deck.position):
                                glm::transpose(obj.axes)*(point-obj.position);
        const auto d=Fleet::GameDistance(obj.model,local);
        if(d>=reach)return;
        reach=d;index=Fleet::GameIndex(obj.model);
        key=aboard?deckGameBase+owner:surfaceGameBase+ShipId(owner,slot);
    };
    const unsigned owners=online?MaxPlayers:1u;
    for(unsigned owner=0;owner<owners;++owner){
        for(unsigned slot=aboard?cargoSlot:0;slot<(aboard?surfaceStride:cargoSlot);++slot)
            check(owner==self?surfaceVehicles[slot]:remoteVehicles[owner*surfaceStride+slot],owner,slot);
    }
    if(index<0 && !hub && aboard && cabin.GrandSalon())index=GrandDeck::Station(cabin.Pelvis());
    if(source)*source=key;
    return index;
}

void WindowManager::PlayGame(){
    using namespace Lounge;
    auto& panel=gamePanel;
    const auto& v=panel.display;
    unsigned source=0;
    const int index=NearbyGame(&source);
    if(index<0 || unsigned(index)!=v.station || v.ship!=source || panel.button<0)return;
    if(panel.button>=100){
        const unsigned next=panel.discard^(1u<<(panel.button-100));
        if(std::popcount(next)>3)return;
        panel.discard=next;
    }else{
        const Move action=Move(panel.button);
        if(session.Active()){
            if(!session.PlayTable(v.ship,index,action,panel.discard))return;
        }else{
            const Request request{v.ship,v.generation,v.station,1,v.round,action,panel.discard};
            const auto table=panel.practice.find(TableKey(v.ship,v.station));
            if(table==panel.practice.end() || action==Move::Spin || action==Move::Join)return;
            table->second.Act(0,request,glfwGetTime(),{},panel.random);
        }
    }
    if(!pilot.Active()){astronaut.panelGesture.Wrist();return;}
    if(source>=Multiplayer::deckGameBase){cabin.gesture.Wrist();return;}
    const auto& s=GrandDeck::stations[index];
    const auto delta=cabin.feet-glm::vec2(s.x,GrandDeck::origin+s.z);
    const auto nearest=glm::clamp(delta,glm::vec2(-s.hx,-s.hz),glm::vec2(s.hx,s.hz));
    const auto normal=glm::normalize(delta-nearest);
    cabin.gesture.Panel({s.x+nearest.x,GrandDeck::floor+(index<2?1.05f:1.16f),GrandDeck::origin+s.z+nearest.y},
                        {normal.x,0,normal.y});
}

WindowManager::ShipAction WindowManager::GameControls(int index,unsigned ship,glm::vec2 viewport,bool draw){
    using namespace Lounge;
    using namespace SuitPanel;
    auto& panel=gamePanel;
    const unsigned station=unsigned(index);
    const auto now=glfwGetTime();
    const bool online=session.Active();
    const unsigned me=online?session.Self():0;
    if(me>=players)return ShipAction::None;
    float reelFrame=spinFrames;
    Lounge::View v;
    if(online){
        // Only the private, focused snapshot may authorize the controls.
        v=session.TableView();
        if(v.Slots() && v.round)session.TableScene(ship,station,reelFrame);
    }else{
        auto& p=panel.practice[TableKey(ship,station)];
        if(!p.game.generation)p.Reset(ship,1,station);
        p.Update(now,1,{});
        v=p.For(0,now);
        if(v.Slots() && v.round)reelFrame=SpinFrame(p.deadline,now);
    }
    const bool ready=v.generation && v.ship==ship && v.station==station;
    if(!ready){v={};v.station=station;v.ship=ship;}
    if(v.round!=panel.seenRound || v.generation!=panel.display.generation ||
       v.ship!=panel.display.ship || v.station!=panel.display.station){
        panel.discard=0;panel.seenRound=v.round;panel.start=now;
    }else if(v.revision!=panel.seenRevision && !v.Slots())panel.start=now;
    panel.seenRevision=v.revision;
    panel.display=v;
    const unsigned bit=1u<<me;
    const bool mine=v.waiting&bit,joined=v.joined&bit,show=v.Finished();
    if(!mine)panel.discard=0;
    const int frame=!v.Slots() && v.round?std::clamp(int((now-panel.start)*animationHz),0,11):0;
    const bool spin=v.Slots() && v.round && reelFrame<spinFrames;
    // Dock the controls at the lower left so the physical game remains visible.
    const float scale=std::min({viewport.x*.92f/720.f,viewport.y*.76f/432.f,
                                std::clamp(viewport.x*.40f/720.f,.76f,1.35f)});
    const glm::vec2 size=glm::floor(glm::vec2(720,432)*scale);
    const glm::vec2 corner=glm::floor(glm::vec2(viewport.x*.018f,viewport.y*.974f-size.y));
    const auto mouse=(shipCursor-corner)/scale;
    struct Button { Move move;const wchar_t* label; };
    Button buttons[2]{};
    int count=0;
    auto add=[&](Move m,const wchar_t* label){buttons[count++]={m,label};};
    if(ready){
        if(v.Slots()){
            if(!spin){
                add(Move::FreeSpin,L"Practice spin");
                if(online)add(Move::Spin,L"Spin   10 cr");
            }
        }else if(!v.waiting){
            if(joined){
                if(v.practice || index==blackjack || std::popcount(v.joined)>1)add(Move::Deal,L"Deal");
                add(Move::Leave,L"Leave table");
            }else if(std::popcount(v.joined)<4){
                if(!v.joined || v.practice)add(Move::Practice,L"Join practice");
                if(online && (!v.joined || !v.practice))add(Move::Join,L"Join   10 cr");
            }
        }else if(mine){
            if(index==blackjack){add(Move::Hit,L"Hit");add(Move::Stand,L"Stand");}
            else{add(Move::Draw,panel.discard?L"Draw replacements":L"Keep all");add(Move::Fold,L"Fold");}
        }
    }
    auto buttonX=[&](int i){return 360.f-count*131.f+i*262.f;};
    panel.button=-1;
    for(int i=0;i<count;++i)if(mouse.y>=360 && mouse.y<406 && mouse.x>=buttonX(i) && mouse.x<buttonX(i)+249)
        panel.button=int(buttons[i].move);
    if(mine && index==poker && mouse.y>=135 && mouse.y<=237)for(int k=0;k<5;++k)
        if(mouse.x>=30+k*81 && mouse.x<100+k*81)panel.button=100+k;
    const auto hit=panel.button<0?ShipAction::None:ShipAction::Table;
    if(!draw)return hit;
    auto& tag=shipPrompts[0];
    const auto wallet=session.Balance().credits;
    // Cache the visible symbols. Fractional steps animate the drums in 3D
    // but the panel only changes when a different symbol crosses the line.
    std::array<unsigned,3> symbols{5,5,5};
    unsigned paintFrame=unsigned(frame);
    if(v.Slots() && v.round){
        paintFrame=unsigned(spin);
        for(int i=0;i<3;++i){
            symbols[i]=Fleet::Casino::ReelSymbol(v.reels,i,reelFrame);
            paintFrame=paintFrame*6+symbols[i];
        }
    }
    const decltype(panel.painted) key{ship,station,v.generation,v.revision,v.round,v.ack,
        unsigned(panel.button+1),panel.discard,paintFrame,v.seconds,std::uint64_t(wallet),me,online};
    const int width=int(size.x),height=int(size.y);
    if(tag.label!="game" || panel.painted!=key || tag.width!=width || tag.height!=height){
        std::vector<unsigned char> pixels;
        if(!SuitPanel::Render(width,height,pixels,[&](Gdiplus::Graphics& g){
            g.ScaleTransform(scale,scale);
            const Color navy(7,19,29),felt(10,49,50),trim(222,186,117),paper(245,241,223),
                        red(188,47,66),soft(165,194,193),mint(111,239,198);
            auto text=[&](std::wstring str,float x,float y,float w,float h,Color c,bool center=false){
                Text(g,str,x,y,w,h,c,center?Gdiplus::StringAlignmentCenter:Gdiplus::StringAlignmentNear);
            };
            auto name=[&](unsigned id)->std::wstring{
                if(id==me)return L"You";
                if(id==bot)return L"House bot";
                const auto label=session.PlayerName(id);
                return label.empty()?L"Player "+std::to_wstring(id+1):ChatPanel::Wide(label);
            };
            auto net=[&](int value){
                return std::wstring(value>0?L"+":L"")+std::to_wstring(value)+(v.practice?L" pts":L" cr");
            };
            Box(g,{2,2,716,428},21,navy,trim);
            Box(g,{17,67,686,232},12,index==poker?Color(43,26,47):felt);
            text(ChatPanel::Wide(names[index]),29,34,330,27,paper);
            text(online?std::to_wstring(wallet)+L" credits":L"Solo practice",463,34,230,17,trim,true);
            auto card=[&](int value,float x,float y,float w,float h,bool selected=false,bool hot=false){
                if(value<0){
                    Box(g,{x,y,w,h},5,navy,trim);
                    text(L"?",x,y+h*.5f,w,w*.51f,trim,true);return;
                }
                static constexpr const wchar_t* rank[]={L"2",L"3",L"4",L"5",L"6",L"7",L"8",L"9",L"10",L"J",L"Q",L"K",L"A"};
                const int suit=value/13%4;
                const auto ink=suit==1 || suit==2?red:navy;
                Box(g,{x,y,w,h},5,selected?trim:hot?mint:paper);
                text(rank[value%13],x+4,y+h*.23f,w-8,w*.45f,ink,true);
                text(std::wstring(1,L"\u2660\u2665\u2666\u2663"[suit]),x,y+h*.70f,w,w*.54f,ink,true);
            };
            std::wstring hint;
            if(v.Slots()){
                const wchar_t* marks[]={L"BAR",L"\u2665",L"\u2666",L"\u2663",L"\u2605",L"7"};
                for(int i=0;i<3;++i){
                    const float x=129.f+i*158;
                    const unsigned symbol=symbols[i];
                    Box(g,{x,97,146,122},10,paper,trim);
                    text(marks[symbol],x,158,146,symbol?75.f:39.f,symbol%2?red:navy,true);
                }
                text(L"Pair   1x      Triple   10x      Three sevens   36x",32,259,656,18,trim,true);
                hint=spin?L"Spinning...":v.round && v.spinner<players?name(v.spinner)+L"    "+net(v.net[v.spinner]):
                    online?L"Practice spins use points. Paid spins cost 10 credits.":L"Practice spins use points.";
            }else{
                const auto& hand=v.hands[me];
                const bool drawPoker=index==poker;
                if(drawPoker){
                    text(v.playing?L"Pot   "+std::to_wstring(v.pot)+(v.practice?L" pts":L" cr"):L"Five cards   /   One draw",32,98,401,20,trim);
                    if(hand.count==5){
                        for(int i=0;i<5;++i){
                            const bool selected=panel.discard&(1u<<i);
                            const auto travel=glm::smoothstep(0.f,7.f,float(frame-i));
                            card(hand.cards[i],30+i*81,144-(selected?11:0)-16*(1-travel),70,90,selected,panel.button==100+i);
                        }
                        text(ChatPanel::Wide(ranks[hand.Score()>>20]),30,264,390,18,paper);
                    }
                }else{
                    auto row=[&](const Hand& h,float y,bool dealer){
                        text(dealer?L"Dealer":L"You",33,y+18,80,17,soft);
                        if(h.count && (!dealer || !v.waiting))text(std::to_wstring(h.Sum()),33,y+54,78,24,paper);
                        const unsigned total=std::min(12u,h.count+unsigned(dealer && v.waiting));
                        const float pitch=std::min(54.f,275.f/std::max(1u,total-1));
                        for(unsigned i=0;i<total;++i)
                            card(i>=h.count?-1:h.cards[i],120+i*pitch,y+(i+1==total?11-frame:0),47,72);
                    };
                    row(v.dealer,97,true);row(hand,197,false);
                }
                if(!v.playing){
                    text(drawPoker?L"Replace up to three cards." : L"Beat the dealer without passing 21.",32,166,376,20,paper);
                    text(drawPoker?L"Highest hand wins. Ties split the pot.":L"Dealer stands on 17. Blackjack pays 3 to 2.",32,202,379,16,soft);
                }
                Box(g,{453,80,236,204},9,navy);
                text(v.waiting?L"Time left    "+std::to_wstring(v.seconds)+L" s":show?L"Results":L"Up to four players",467,100,205,16,trim);
                int row=0;
                for(unsigned i=0;i<=bot;++i)if((v.joined|v.playing)&(1u<<i)){
                    const float y=130+row++*42.f;
                    text(name(i),467,y,120,16,i==me?mint:paper);
                    const bool out=v.folded&(1u<<i);
                    text(show?net(v.net[i]):out?L"Out":v.waiting&(1u<<i)?L"Playing":L"Ready",582,y,95,14,soft,true);
                    const auto& h=v.hands[i];
                    if(out)text(L"Folded",467,y+18,207,13,soft);
                    else if(h.count){
                        std::wstring line;
                        for(unsigned j=0;j<std::min(12u,h.count);++j){
                            line+=L"23456789TJQKA"[h.cards[j]%13];line+=L"\u2660\u2665\u2666\u2663"[h.cards[j]/13%4];line+=L" ";
                        }
                        text(line,467,y+18,207,14,v.winners&(1u<<i)?trim:soft);
                    }
                }
                if(!row)text(L"Waiting for players",466,164,205,16,soft);
                if(show)hint=(v.playing&bit)?L"Round complete     "+net(v.net[me]):L"Round complete";
                else if(mine)hint=drawPoker?L"Select up to three cards to replace, or keep all five.":L"Hit for another card or stand to keep your total.";
                else if(v.waiting)hint=L"Waiting for the other players. The clock ends the hand.";
                else if(joined)hint=count==1?L"A second player must join before dealing.":
                    !online?L"Click Deal to start a practice hand.":L"Wait for friends to join, then deal to everyone.";
                else hint=online?L"Practice is free. A paid deal costs 10 credits per player.":L"Practice mode   /   No credits spent";
            }
            if(!ready)hint=L"Connecting to the table...";
            else if(v.result==Result::Funds)hint=L"Check each player's credit balance before dealing.";
            else if(v.result==Result::NeedTwo)hint=L"Paid poker requires at least two players.";
            else if(v.result==Result::Full)hint=L"This table is full.";
            text(hint,24,329,672,17,paper,true);
            for(int i=0;i<count;++i){
                const bool hot=panel.button==int(buttons[i].move);
                const float x=buttonX(i);
                Box(g,{x,360,249,46},9,hot?mint:felt,hot?mint:trim);
                text(buttons[i].label,x+6,382,237,18,hot?navy:paper,true);
            }
        }))return hit;
        UploadPanel(tag.texture,width,height,pixels);
        tag.label="game";panel.painted=key;tag.width=width;tag.height=height;
    }
    glUniform4f(overlayUniform.bounds,(2*corner.x+size.x)/viewport.x-1,
                1-(2*corner.y+size.y)/viewport.y,size.x/viewport.x,size.y/viewport.y);
    glUniform1f(overlayUniform.opacity,1);
    glBindTexture(GL_TEXTURE_2D,tag.texture);glDrawArrays(GL_TRIANGLES,0,6);
    return hit;
}
