#include "StationCommandPanel.inl"

// Cached storefronts share the suit inventory's text, DPI and GL/DX12 overlay.
void WindowManager::DrawConcourse(int width,int height){
#ifdef _WIN32
    using namespace SuitPanel;
    using namespace Gdiplus;
    const auto& h=concourse;
    if(h.InTransit()){
        const auto progress=h.towardShip?h.progress:1.-h.progress;
        std::string hint="Port "+HubDeck::Number(h.transitPort)+(h.towardShip?"    To ship    ":"    To concourse    ");
        if(h.shutter>0 && h.shutter<1)hint+=progress==1?"Opening doors":"Sealing airlock";
        else if(h.shutter>0)hint+=std::to_string(int(100.*glm::smoothstep(0.,1.,progress)))+"%";
        else if(h.guided)hint+="WASD to take over";
        else hint+=h.departed?"Walk out through the open door":"Step inside the lift";
        DrawReaderMessage(hint,float(width),float(height));
        return;
    }
    const auto position=HubDeck::Flat(fallingSuit.boots.pelvis);
    const auto k=h.kiosk;
    if(k==HubCommand::panel){DrawHubCommand(width,height);return;}
    const auto port=h.GroundFloor()?HubDeck::Port(position):-1,counter=h.GroundFloor()?HubDeck::Counter(position):-1;
    const bool notice=glfwGetTime()<h.noticeUntil;
    if(k<0){
        std::string hint;
        if(notice)hint=h.notice;
        else if(const auto label=HubFixtureLabel())hint=std::string("F / E    ")+label;
        else if(h.liftCar>=0 || !h.GroundFloor() || glm::length(position)<8.3){
            constexpr const char* levels[]={"01   Concourse","02   Garden promenade","03   Command","Crown   Observation deck"};
            const int floor=HubLift::Floor(h.deckY);
            const int car=h.liftCar>=0?h.liftCar:
                floor==3 || (floor==2 && position.x>6.)?HubLift::express:HubLift::central;
            const auto state=HubLift::Sample(car,h.liftSeconds);
            const auto next=HubLift::Sample(car,h.liftSeconds+.1);
            const bool ready=state.floor==floor && state.open>.75;
            if(h.liftCar>=0){
                hint=car==HubLift::express?"Crown elevator    ":"Atrium lift    ";
                if(state.floor>=0)hint+=std::string(levels[state.floor])+(ready?"    Walk off":"    Gates moving");
                else hint+=std::string(next.y>state.y?"Ascending    ":"Descending    ")+std::to_string(int(state.y))+" m";
            }else{
                hint=std::string(levels[floor])+"    ";
                hint+=car==HubLift::express?"Crown elevator":"Atrium lift";
                hint+=ready?"    Walk aboard":"    Wait for the gates";
            }
            if(floor==2 && state.floor>=0)hint+="    |    Crown lift on the east side";
        }
        else if(port>=0){
            hint="Port "+HubDeck::Number(port);
            if(AtStationAirlock()){
                hint+="    Walk to doors or F / E / Y to board";
                hint+=astronaut.Helmeted() && !astronaut.visorRaised?"    Alt+E  EVA":"    Alt+E  Exit unsealed";
            }else hint+=astronaut.Helmeted() && !astronaut.visorRaised?"    E  Exit to EVA":"    Warning   Alt+E  Exit unsealed";
        }else if(counter>=0)hint="F    "+std::string(HubDeck::names[counter]);
        else hint="Concourse    Atrium lift to Command on 03    F  Services    E  Port lift";
        if(h.GroundFloor() && h.route>=0 && port!=h.route && !notice){
            const auto to=HubDeck::axes[h.route]*HubDeck::pads-position;
            const auto view=glm::transpose(fallingSuit.boots.view)*cameraFront;
            const auto aim=HullWalk::Flat(view);
            const auto angle=glm::degrees(std::atan2(to.x*aim.y-to.y*aim.x,to.x*aim.x+to.y*aim.y));
            hint+="     |     Port "+HubDeck::Number(h.route)+"    "+std::to_string(int(glm::length(to)+.5))+" m    ";
            hint+=std::abs(angle)<8?"Ahead":std::string(angle<0?"Right ":"Left ")+std::to_string(int(std::abs(angle)))+" deg";
        }
        DrawReaderMessage(hint,float(width),float(height));
        return;
    }
    const auto wallet=CurrentWallet();
    const auto owned=session.Active()?session.StationOwned():soloKit.owned;
    const HubDeck::List list(k,owned);
    if(!list.count)return;
    const bool hair=h.fitting==Concourse::Hair;
    const int count=hair?int(CrewStyles::Count):list.count;
    const int body=std::min(list.count-1,h.selection);
    const int pick=hair?int(h.haircut):body;
    const auto item=list.items[body];
    const auto& product=StationShop::products[item];
    const int top=std::clamp(pick-2,0,std::max(0,count-5));
    auto& tag=shipPrompts.back();
    const auto key="hub/"+std::to_string(k)+"/"+std::to_string(pick)+"/"+
        std::to_string(owned)+"/"+wallet.Label()+"/"+std::to_string(h.occupied)+"/"+std::to_string(StationOutfit())+
        "/"+std::to_string(astronaut.visorRaised)+"/"+std::to_string(h.fitting)+"/"+std::to_string(body)+"/"+std::to_string(astronaut.Haircut(body))+
        (session.SalePending()?"...":notice?h.notice:"");
    if(tag.label!=key){
        constexpr int w=618;
        const int pixelsHigh=239+51*std::min(5,count);
        std::vector<unsigned char> pixels;
        if(!SuitPanel::Render(w,pixelsHigh,pixels,[&](Graphics& g){
            const Color panel(245,6,17,28),rim(60,105,129),paper(239,246,252),muted(157,188,208),
                        aqua(98,232,216),gold(255,196,110),selected(21,59,73);
            const auto text=[&](std::wstring s,float x,float y,float span,float size,Color color,bool right=false){
                Text(g,s,x,y,span,size,color,right?StringAlignmentFar:StringAlignmentNear);
            };
            const float bottom=float(pixelsHigh);
            Box(g,{1,1,w-2.f,bottom-2},19,panel,rim);
            text(L"ORBITAL    /    CONCOURSE   "+ChatPanel::Wide(HubDeck::Number(k)),26,30,340,15,aqua);
            text(hair?L"Included":std::to_wstring(wallet.credits)+L" cr",340,30,250,19,gold,true);
            text(hair?(body?L"Hairstyles   /   Female":L"Hairstyles   /   Male"):ChatPanel::Wide(HubDeck::names[k]),
                 25,70,478,32,paper);
            text(std::to_wstring(pick+1)+L" / "+std::to_wstring(count),492,70,96,16,muted,true);
            for(int i=top;i<count && i<top+5;++i){
                const float y=103.f+51.f*(i-top);
                std::wstring label,price;
                if(hair){
                    label=ChatPanel::Wide(CrewStyles::names[body][i]);
                    if(i==astronaut.Haircut(body))price=unsigned(astronaut.style)==unsigned(body)?L"Equipped":L"Saved";
                    else if(i==pick)price=L"Preview";
                }else if(k==11){
                    label=L"Port  "+ChatPanel::Wide(HubDeck::Number(i));
                    price=h.occupied&(1<<i)?L"Docked":L"Vacant";
                }else if(k==10){
                    label=i?L"Sell held item":L"Account balance";price=i?L"Market":std::to_wstring(wallet.tokens)+L" tokens";
                }else{
                    const auto index=list.items[i];
                    const auto cost=StationShop::Price(index,owned);
                    label=ChatPanel::Wide(StationShop::products[index].name);
                    price=cost?std::to_wstring(cost)+L" cr":StationShop::Owned(index,owned)?L"Owned":L"Included";
                    const auto& p=StationShop::products[index];
                    if(p.visor!=StationShop::Visor::Keep && astronaut.visorRaised==(p.visor==StationShop::Visor::Open))price=L"Active";
                    if(p.mask && (StationOutfit()&p.mask)==p.bits && (p.mask!=1 ||
                       astronaut.style==(p.bits?AstronautMesh::Style::Woman:AstronautMesh::Style::Man)))price=L"Equipped";
                    if(k==7 && i<2)label+=L"   /   "+ChatPanel::Wide(CrewStyles::names[i][astronaut.Haircut(i)]);
                }
                Box(g,{21,y,576,45},8,i==pick?selected:Color(12,31,45),i==pick?aqua:Color(0,0,0,0));
                text(label,38,y+22,378,20,i==pick?paper:muted);
                text(price,420,y+22,155,18,i==pick?aqua:muted,true);
            }
            std::wstring info;
            if(session.SalePending())info=L"Confirming with station...";
            else if(notice)info=ChatPanel::Wide(h.notice);
            else if(k==11)info=L"Select a lift to start guidance to its pad.";
            else if(k==10)info=L"Review credits or sell an eligible item at the market.";
            else if(product.kiosk==0)info=L"Delivery to a clear berth includes walking directions.";
            else if(product.kiosk==1)info=L"Eat now for five minutes of faster strides.";
            else if(product.kiosk==2)info=L"Drink now for three minutes of faster strides.";
            else if(product.kiosk==5)info=L"Upgraded helmet lights boost brightness up to the lamp limit.";
            else if(product.kiosk==6)info=product.bits==16?
                L"Heavy plating softens EVA impacts at a cost to walking speed.":L"Scout gear improves walking and running speed.";
            else if(hair)info=L"Apply to save this hairstyle and equip the model.";
            else if(k==7 && pick<2)info=h.fitting==Concourse::BaseLayer?
                L"H    Hairstyles              A / D    Rotate":L"H    Hairstyles     Preview and save a cut for this model.";
            else if(product.kiosk==7)info=L"Change visor position without removing your helmet.";
            else if(product.kiosk==9)info=L"Calibrate EVA braking for ten minutes.";
            else info=L"Purchased equipment is available at the locker.";
            text(info,27,bottom-86,568,17,notice?gold:muted);
            Box(g,{25,bottom-59,568,1},0,rim);
            const std::wstring action=k==11?L"Guide":k==10?pick?L"Sell":L"View":
                StationShop::Price(item,owned)?L"Buy":L"Apply";
            text(L"W / S    Select",28,bottom-31,137,16,muted);
            text(L"Enter    "+action,180,bottom-31,142,17,aqua);
            if(hair)text(L"A / D    Turn",329,bottom-31,115,16,aqua);
            else if(k>=3 && k<=8){
                const bool nextBody=k==7 && pick<2 && h.fitting==Concourse::CloseUp;
                text(nextBody?L"V    Full body":h.fitting?L"V    Return":L"V    Inspect",329,bottom-31,115,16,aqua);
            }
            text(hair?L"Esc    Back":L"Esc    Leave",450,bottom-31,138,16,muted,true);
        }))return;
        tag.label=key;tag.width=w;tag.height=pixelsHigh;
        UploadPanel(tag.texture,w,pixelsHigh,pixels);
    }
    const bool beside=h.fitting || width>=height*1.15f;
    const float scale=std::min({1.12f,(beside?.46f:.93f)*width/tag.width,.84f*height/tag.height});
    glUniform4f(overlayUniform.bounds,beside?-.50f:0.f,0,scale*tag.width/width,scale*tag.height/height);
    glUniform1f(overlayUniform.opacity,1);
    glBindTexture(GL_TEXTURE_2D,tag.texture);
    glDrawArrays(GL_TRIANGLES,0,6);
#endif
}
