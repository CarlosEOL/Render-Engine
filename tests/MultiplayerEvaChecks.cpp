#include <iostream>
#include <chrono>
#include <thread>
#include <stdexcept>
#include <glm/gtc/quaternion.hpp>
#include "FleetCollision.h"
#include "ShipDocking.h"
#include "ExplorerInteraction.h"
#include "SurfaceFleet.h"
#include "Astronomy.h"

// Exercise two real loopback clients, without a renderer. The owner supplies
// hull animation and suit poses, as WindowManager does in a normal session.
// Check both the host and the observer, since pending switches are predicted
// on the requesting client before the host accepts them.
using namespace Multiplayer;
using V=glm::dvec3;
void check(bool pass,const char* why){if(!pass)throw std::runtime_error(why);}
void run(bool dedicated){
    Session host,a,b;
    check(host.Host(0,dedicated,true),"listen");
    check(a.Join("127.0.0.1",host.BoundPort()) && b.Join("127.0.0.1",host.BoundPort()),"join");
    Pose p{},q{},server{};
    server.mode=dedicated?Pose::Hidden:Pose::Camera;
    p.mode=Pose::Suit;p.body=2;p.rescuable=1;p.bones.fill(glm::mat4(1));
    ShipState hull;hull.body=2;hull.position={0,6900000,0};
    auto at=[&](Pose& suit,V r,bool aboard=false){
        suit.walking=aboard?hull.owner+1:0;
        suit.crew=aboard?glm::vec3(r):glm::vec3(0);
        suit.position=(hull.position+r)/Astronomy::metresPerAu;
    };
    at(p,{.32,5,.3});q=p;at(q,{0,-.2,-6.});
    double clock=100,ta=0,tb=0;bool play=true,ca=true,cb=true;int rate=0,ra=0,rb=0;
    // Allow snapshots to arrive and interpolation to finish before sampling.
    auto settle=[&](int n=46){
        for(int i=0;i<n;++i){
            a.Tick(p,ta,ra,ca);b.Tick(q,tb,rb,cb);host.Tick(server,clock,rate,play);
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    };
    settle(90);check(a.Connected() && b.Connected() && a.Self()!=b.Self(),"two clients");
    {
        const auto before=p,other=q;
        SurfaceFleet games{};
        for(unsigned i=0;i<3;++i){
            auto& obj=games[i+1];
            obj.model=Fleet::firstGame+int(i);obj.body=p.body;obj.system=p.system;
            obj.position=hull.position+V(7.*i,0,0);
        }
        a.PublishVehicles(games);
        auto approach=[&](unsigned i){
            const auto centre=games[i+1].position;
            p.position=(centre+V(-.48,.88,-1.21))/Astronomy::metresPerAu;
            q.position=(centre+V(.48,.88,-1.21))/Astronomy::metresPerAu;
            settle(65);
            const unsigned key=surfaceGameBase+ShipId(a.Self(),i+1);
            for(auto* client:{&a,&b})check(client->TableView().ship==key && client->TableView().station==i,
                "spawned station proximity or replication");
            return key;
        };
        using Lounge::Move;
        const auto cards=approach(1);
        check(a.PlayTable(cards,1,Move::Practice) && b.PlayTable(cards,1,Move::Practice),"join poker");
        settle();
        check(std::popcount(a.TableView().joined)==2 && b.PlayTable(cards,1,Move::Deal),"deal poker");
        settle();
        auto av=a.TableView(),bv=b.TableView();
        check(av.hands[a.Self()].count==5 && !av.hands[b.Self()].count &&
              bv.hands[b.Self()].count==5 && !bv.hands[a.Self()].count,"private poker hands");
        check(a.PlayTable(cards,1,Move::Draw,3) && b.PlayTable(cards,1,Move::Draw,0),"draw poker");
        settle();
        av=a.TableView();bv=b.TableView();
        check(av.Finished() && av.winners && av.winners==bv.winners && av.hands[b.Self()].count==5 &&
              av.net[a.Self()]+av.net[b.Self()]==0,"shared poker showdown");
        const auto blackjack=approach(0);
        check(a.PlayTable(blackjack,0,Move::Practice) && b.PlayTable(blackjack,0,Move::Practice),"join blackjack");
        settle();
        check(a.PlayTable(blackjack,0,Move::Deal),"deal blackjack");settle();
        for(auto* client:{&a,&b})if(client->TableView().waiting&(1u<<client->Self())){
            check(client->TableView().dealer.count==1 && !client->TableView().dealer.cards[1],"dealer hole card");
            check(client->PlayTable(blackjack,0,Move::Stand),"blackjack stand");
        }
        settle();
        check(a.TableView().Finished() && b.TableView().dealer.Sum()==a.TableView().dealer.Sum(),"shared blackjack result");
        const auto slots=approach(2);
        check(a.PlayTable(slots,2,Move::FreeSpin),"spin reels");settle();
        check(b.TableView().round==1 && b.TableView().reels==a.TableView().reels &&
              b.TableView().spinner==a.Self(),"slot result did not replicate");
        a.PublishVehicles({});p=before;q=other;settle();
        std::cout<<"Spawned slots, blackjack and private five-card draw passed"<<std::endl;
    }
    {
        // An off-ship owner still gets the popup. Only their receiving
        // hull gets the additional rows when they approach a door panel.
        const auto prior=p;
        auto from=hull,to=hull;
        from.owner=ShipId(a.Self(),12);from.variant=RangerHull;from.pilot=a.Self();from.powered=1;
        to.owner=ShipId(b.Self(),13);to.variant=EnduranceHull;to.position.z+=80.;
        p.walking=from.owner+1;p.crew={0,-.17f,PilotSeat::stand};
        p.position=(from.position+V(p.crew))/Astronomy::metresPerAu;
        a.PublishShip(from);b.PublishShip(to);settle();
        auto request=[&](){
            check(a.RequestDock(from.owner,to.owner)!=0,"send dock request");
            settle();
            const auto offer=b.IncomingDock();
            check(offer.token && offer.target==to.owner && offer.source==from.owner &&
                  !host.IncomingDock().token && !a.IncomingDock().token,"owner-only notification");
            return offer;
        };
        const auto first=request();
        check(!a.AnswerDock(first,true) && !host.AnswerDock(first,true),"non-owner accepted request");
        ExplorerCabin cabin;
        cabin.walking=true;cabin.feet={0,-4.f};cabin.StandOn(ExplorerCabin::deck);
        ExplorerInteraction menu;
        menu.Layout(cabin,false,false,false,false,{0,0,-1},68,{1280,720});
        check(!menu.AddDockReply(cabin,to.owner,a.Self(),first) &&
              !menu.AddDockReply(cabin,ShipId(b.Self(),14),b.Self(),first),"wrong door offered clearance");
        const int doors=menu.count;
        check(menu.AddDockReply(cabin,to.owner,b.Self(),first) && menu.count==doors+2 &&
              menu.targets[doors].action==ExplorerInteraction::Action::AcceptDock &&
              menu.targets[doors+1].action==ExplorerInteraction::Action::DeclineDock &&
              menu.Quick({1280,720})==ExplorerInteraction::Action::Hatch,"door reply or quick tap");
        check(b.AnswerDock(first,false) && !b.IncomingDock().token,"decline popup");
        settle();
        check(host.Docking(to.owner).phase==DockPhase::Idle && !host.ShipById(to.owner)->open,"decline opened port");
        const auto second=request();
        check(!b.AnswerDock(first,true) && b.IncomingDock().token==second.token,"stale popup accepted replacement");
        check(b.AnswerDock(second,true) && !b.AnswerDock(second,false),"door response duplicated");
        settle();
        check(!b.IncomingDock().token && host.Docking(to.owner).phase==DockPhase::Approved &&
              host.ShipById(to.owner)->open && !a.CanAccess(to.owner,a.Self()),"approval must wait for lock");
        to=*b.ShipById(to.owner);
        to.hatch=to.ramp=1;
        b.PublishShip(to);
        ShipDocking path;
        path.Begin(from,to,b.ShipGeneration(to.owner),false);
        glm::dmat3 axes;
        path.Pose(to,path.duration,from.position,axes);
        from.axes=glm::mat3(axes);from.floorDock=1;
        p.position=(from.position+axes*V(p.crew))/Astronomy::metresPerAu;
        a.PublishShip(from);settle();
        for(auto* peer:{&host,&a,&b})
            check(peer->Docking(to.owner).phase==DockPhase::Linked && peer->CanAccess(to.owner,a.Self()) &&
                  peer->CanAccess(from.owner,b.Self()),"approved dock did not share both owners' clearance");
        a.CancelDock(from.owner,to.owner,second.request);settle();
        check(!a.CanAccess(to.owner,a.Self()) && !b.CanAccess(from.owner,b.Self()) &&
              !b.IncomingDock().token,"undocking retained access or revived an invitation");
        a.RequestPilot(MaxShips);a.DismissShip(from.owner);b.DismissShip(to.owner);p=prior;settle();
        std::cout<<"Owner popup, door controls, decline, stale response and approval passed"<<std::endl;
    }
    hull.owner=ShipId(a.Self(),0);a.PublishShip(hull);settle();
    auto ship=[&](Session& peer){
        auto list=peer.Ships();check(list.size()==1 && list[0].owner==hull.owner,"ship replication");return list[0];
    };
    auto guest=[&](const ShipState& deck,V point,bool admitted){
        q.walking=deck.owner+1;q.crew=glm::vec3(point);
        q.position=(deck.position+glm::dmat3(deck.axes)*point)/Astronomy::metresPerAu;
        settle();
        for(auto* viewer:{&host,&a}){
            bool seen=false;
            for(const auto& visitor:viewer->Visitors())if(visitor.id==b.Self()){
                check(visitor.pose.walking==(admitted?deck.owner+1:0),"wrong guest attachment");
                seen=true;
            }
            check(seen && !viewer->CanAccess(deck.owner,b.Self()),"guest missing or granted controls");
        }
    };
    auto observe=[&](V point,bool aboard){
        for(auto* viewer:{&host,&b}){
            bool seen=false;
            for(const auto& visitor:viewer->Visitors())if(visitor.id==a.Self()){
                const auto& pose=visitor.pose;
                check(pose.walking==(aboard?hull.owner+1:0),"attachment mismatch");
                check(glm::distance(pose.position*Astronomy::metresPerAu-hull.position,point)<.01,"world position mismatch");
                if(aboard)check(glm::distance(V(pose.crew),point)<.01,"deck position mismatch");
                seen=true;
            }
            check(seen,"missing remote suit");
        }
    };
    const auto s=ship(a);
    check(s.pilot==MaxPlayers && !s.grounded && !s.open && !s.hatch && !s.rampEnabled && !s.ramp,
          "expected a sealed, unpiloted ship in flight");
    V v(0,-160,0),target=s.position+V(.32,-3,.3);
    check(FleetCollision::Sweep(s,s.position+V(.32,5,.3),target,v,{0,1,0},.05),"roof");
    auto roof=target-s.position;check(roof.y>2 && roof.y<5,"roof height");
    at(p,roof);settle();observe(roof,false);
    std::cout<<"roof replicated y="<<roof.y<<std::endl;
    a.SetHatch(hull.owner,true);a.SetRamp(hull.owner,true);a.SetDockPort(hull.owner,true);settle();
    check(!ship(host).open && !ship(host).rampEnabled,"roof operated airlock");
    b.SetHatch(hull.owner,true);b.SetRamp(hull.owner,true);settle();
    check(!ship(host).open && !ship(host).rampEnabled,"unauthorized guest operated airlock");
    guest(hull,{0,-.17,-3},false);
    V ramp(0,-.2,-6.);
    at(p,ramp);settle();observe(ramp,false);
    check(FleetCollision::AtAirlock(ramp) && !FleetCollision::OnBridge(ship(a),ramp),"closed airlock");
    a.SetHatch(hull.owner,true);settle();
    for(auto* view:{&host,&a,&b})check(ship(*view).open && !ship(*view).rampEnabled,"doors moved ramp");
    hull.open=1;hull.hatch=.5f;a.PublishShip(hull);settle();
    check(std::abs(ship(b).hatch-.5f)<.01f,"partial hatch not replicated");
    check(!FleetCollision::OnBridge(ship(b),ramp),"early attachment");
    guest(hull,{0,-.17,-3},false);
    hull.hatch=1;a.PublishShip(hull);settle();
    check(!FleetCollision::OnBridge(ship(b),ramp),"open doors created a platform");
    guest(hull,{0,-.17,PilotSeat::stand},true);
    b.RequestPilot(hull.owner);b.RequestSeat(hull.owner,HelmSeat);b.SetGravity(hull.owner,true);settle();
    check(ship(host).pilot==MaxPlayers && host.SeatOf(b.Self())<0 && !ship(host).gravity,"guest took controls");
    b.RequestPilot(MaxShips);
    a.SetRamp(hull.owner,true);settle();
    hull.rampEnabled=1;hull.ramp=.5f;a.PublishShip(hull);settle();
    check(std::abs(ship(b).ramp-.5f)<.01f && ship(b).hatch==1 && !FleetCollision::OnBridge(ship(b),ramp),
          "partial ramp or door mismatch");
    hull.ramp=1;a.PublishShip(hull);settle();
    for(auto* view:{&host,&a,&b})check(FleetCollision::OnBridge(ship(*view),ramp),"extended ramp mismatch");
    at(p,ramp,true);settle();observe(ramp,true);
    a.SetHatch(hull.owner,false);a.SetRamp(hull.owner,false);settle();
    auto stale=hull;stale.open=stale.rampEnabled=0;stale.hatch=stale.ramp=0;
    a.PublishShip(stale);settle();
    guest(hull,{0,-.17,-3},true); // Sealing the hatch does not evict anyone.
    at(q,ramp);settle();
    for(auto* view:{&host,&a,&b}){
        auto current=ship(*view);
        check(!current.open && !current.hatch && current.rampEnabled && current.ramp==1,
              "door blocked or occupied platform retracted");
    }
    a.SetHatch(hull.owner,true);settle();a.PublishShip(hull);settle();
    at(p,{0,-.17,ExplorerCabin::sill},true);settle();
    a.SetHatch(hull.owner,false);settle();check(ship(host).open,"doors closed on suit");
    ExplorerCabin c;c.walking=c.open=c.rampEnabled=true;c.door=c.ramp=1;c.feet={0,-6};
    for(int i=0;i<120 && !c.Inside();++i)c.Walk(1.f/60,{0,1},{0,1},false,9.81f,[](glm::vec2){return -2.25f;});
    check(c.Inside(),"walk to cabin");
    at(p,V(c.Pelvis()),true);settle();observe(V(c.Pelvis()),true);
    at(p,{0,-.17,-3},true);settle();a.SetRamp(hull.owner,false);settle();
    for(auto* view:{&host,&a,&b})check(ship(*view).open && !ship(*view).rampEnabled,"retraction closed doors");
    a.SetHatch(hull.owner,false);settle();
    hull=stale;a.PublishShip(hull);settle();
    for(auto* view:{&host,&a,&b})check(!ship(*view).open && !ship(*view).ramp && !ship(*view).hatch &&
                                       ship(*view).pilot==MaxPlayers,"close or pilot");
    // A second slot carries the station. Exercise the host's permission
    // and geometry checks independently from local switch prediction.
    ShipState station=hull;
    station.variant=EnduranceHull;station.owner=ShipId(a.Self(),1);
    station.position.z=200;
    station.hatch=station.ramp=1;station.open=station.rampEnabled=1;station.rampFoot=ExplorerCabin::deck;
    a.PublishShip(station);settle();
    auto stopped=[&](bool expected){
        for(auto* view:{&host,&a,&b}){
            bool found=false;
            for(auto& remote:view->Ships())if(remote.owner==station.owner){
                check(bool(remote.rotor.off)==expected && bool(remote.gravity)!=expected,
                      "gravity and centrifuge state mismatch");found=true;
            }
            check(found,"station missing");
        }
    };
    p.walking=station.owner+1;p.crew={26.12f,RingDrive::axisHeight,0};
    p.position=(station.position+V(p.crew))/Astronomy::metresPerAu;
    settle();
    stopped(true);
    b.SetCentrifuge(station.owner,true);settle();stopped(true);
    a.SetCentrifuge(station.owner,true);settle();stopped(false);
    a.SetCentrifuge(station.owner,false);settle();stopped(true);
    auto ranger=station;
    ranger.variant=RangerHull;ranger.owner=ShipId(a.Self(),2);
    ranger.hatch=ranger.ramp=0;ranger.open=ranger.rampEnabled=0;
    ranger.floorDock=1;
    ranger.position.z-=80;
    ShipDocking link;
    link.Begin(ranger,station,a.ShipGeneration(station.owner));
    glm::dmat3 aligned;
    link.Pose(station,link.duration,ranger.position,aligned);
    ranger.axes=glm::mat3(aligned);
    check(ShipDocking::Joined(ranger,station),"port alignment");
    a.PublishShip(ranger);
    p.walking=ranger.owner+1;p.crew={0,-.17f,-2};
    p.position=(ranger.position+glm::dmat3(ranger.axes)*V(p.crew))/Astronomy::metresPerAu;
    settle();
    a.SetCentrifuge(station.owner,true);settle();stopped(false);
    // The pilot must be able to actuate both port endpoints in one update,
    // even if one endpoint has already started closing when the other checks it.
    p.crew.z=PilotSeat::stand;
    p.position=(ranger.position+glm::dmat3(ranger.axes)*V(p.crew))/Astronomy::metresPerAu;
    a.RequestPilot(ranger.owner);settle();
    guest(station,{0,-.17,-8},true);
    ranger.pilot=a.Self();ranger.floorDock=0;a.PublishShip(ranger);a.SetDockPort(station.owner,false);
    settle();
    for(auto id:{station.owner,ranger.owner}){
        auto port=host.ShipById(id);
        check(port && ShipDocking::Deployed(*port),"closed occupied bridge");
    }
    guest(station,{0,-.17,-2},true);
    for(bool open:{false,true}){
        ranger.floorDock=open;a.PublishShip(ranger);a.SetDockPort(station.owner,open);
        settle();
        for(auto* view:{&host,&a,&b}){
            int count=0;
            for(auto& s:view->Ships())if(s.owner==ranger.owner || s.owner==station.owner){
                check(ShipDocking::Deployed(s)==open,"paired dock controls");
                if(s.owner==ranger.owner)check(!s.open && !s.rampEnabled,"floor port opened aft hatch");
                ++count;
            }
            check(count==2,"missing dock endpoint");
        }
    }
    a.RequestPilot(MaxShips);settle();
    ranger.position.x+=5;a.PublishShip(ranger);p.position.x+=5./Astronomy::metresPerAu;settle();
    a.SetCentrifuge(station.owner,false);settle();stopped(false);
    std::cout<<"Centrifuge state, remote access and undocking passed"<<std::endl;
    auto yacht=station;
    yacht.position.z=520;yacht.owner=ShipId(a.Self(),3);yacht.carrier=1;
    yacht.variant=MeridianHull;
    yacht.open=yacht.rampEnabled=0;yacht.hatch=yacht.ramp=0;yacht.cargoOpen=1;
    a.PublishShip(yacht);settle();
    guest(yacht,{0,-1,CargoDeck::rear-2},true);
    yacht.cargoOpen=0;a.PublishShip(yacht);settle();
    check(host.ShipById(yacht.owner)->cargoOpen,"closed occupied loading gate");
    guest(yacht,{0,-.77,-22},true);
    a.PublishShip(yacht);settle();
    check(!host.ShipById(yacht.owner)->cargoOpen,"clear loading gate blocked");
    p.walking=yacht.owner+1;p.variant=yacht.variant;p.carrier=1;
    p.crew=GrandDeck::Stand(0)+glm::vec3(0,.88f,0);
    p.position=(yacht.position+V(p.crew))/Astronomy::metresPerAu;
    settle();
    a.RequestSeat(yacht.owner,PassengerSeats::count);settle();
    for(auto* view:{&host,&a,&b})check(view->SeatOf(a.Self())==PassengerSeats::count,"boardroom reservation");
    a.RequestSeat(MaxShips,0);settle();
    check(b.SeatOf(a.Self())<0,"boardroom release");
    const auto& table=GrandDeck::stations[1];
    p.crew={table.x,GrandDeck::floor+.88f,GrandDeck::origin+table.z-1.2f};
    p.position=(yacht.position+V(p.crew))/Astronomy::metresPerAu;
    settle(66);
    check(a.TableView().ship==yacht.owner && a.TableView().station==1,"salon poker");
    p.crew={3,CargoDeck::floor+.88f,-22};
    p.position=(yacht.position+V(p.crew))/Astronomy::metresPerAu;
    p.deckSpawn={3,CargoDeck::floor,-20.6f};
    p.prop.model=Fleet::firstGame;p.prop.position=V(p.deckSpawn);
    p.prop.system=yacht.system;p.prop.body=yacht.body;
    p.prop.SetDeckShip(yacht.owner,a.ShipGeneration(yacht.owner));
    settle(66);
    check(a.TableView().ship==deckGameBase+a.Self() && a.TableView().station==0,"deck blackjack");
    p.prop={};settle(66);
    check(!a.TableView().generation,"packed table retained focus");
    std::cout<<"Yacht boardroom reservation and release passed"<<std::endl;
    std::cout<<(dedicated?"Dedicated":"Player hosted")<<" two clients: permission, hatch, ramp, cabin, close passed"<<std::endl;
}
int main(){try{
    check(FleetArt::Load("assets/fleet/finish.bin"),"fleet");run(false);run(true);
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}}
