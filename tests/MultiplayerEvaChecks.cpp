#include <iostream>
#include <chrono>
#include <thread>
#include <stdexcept>
#include <glm/gtc/quaternion.hpp>
#include "FleetCollision.h"
#include "ShipDocking.h"
#include "StationDock.h"
#include "StationShop.h"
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
void localStation(){
    using Economy::Result;
    ShipState hub;
    hub.variant=StationHub;hub.body=2;hub.position={0,6900000,0};hub.owner=ShipId(0,0);
    Economy::Wallet wallet{250000};
    unsigned owned=0;
    std::uint8_t outfit=0;
    std::vector<ShipState> fleet{hub};
    const auto purchase=[&](unsigned item,unsigned slot){
        const auto kiosk=StationShop::products[item].kiosk;
        return StationShop::Purchase({Economy::Action::Buy,item,slot,0,hub.owner},wallet,owned,outfit,
            hub,HubDeck::Lift(HubDeck::axes[kiosk]*9.5,.91),fleet,0);
    };
    for(unsigned i=0;i<StationShop::products.size();++i){
        const auto& product=StationShop::products[i];
        const auto before=wallet.credits;
        const auto receipt=purchase(i,i+1);
        check(receipt.result==Result::Accepted && before-wallet.credits==product.price &&
              (outfit&product.mask)==product.bits,"offline counter");
        if(product.kiosk)continue;
        auto ship=StationShop::Delivery(receipt,hub,0);
        check(ship.owner==ShipId(0,i+1) && ship.variant==product.variant && ship.stationPort==i &&
              ship.stationParent==hub.owner,"berth allocation");
        fleet.push_back(ship);
    }
    const auto before=wallet.credits;
    check(purchase(0,4).result==Result::Limit,"space quota");
    fleet.resize(1);
    for(unsigned port=0;port<HubPorts;++port){
        auto module=hub;
        module.variant=StationLab;module.owner=ShipId(1,port);module.stationParent=hub.owner;
        module.stationPort=std::uint8_t(port);StationDock::Follow(module,hub);
        fleet.push_back(module);
    }
    check(purchase(0,1).result==Result::Occupied && wallet.credits==before,"no charge without delivery");
}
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
        const Pose prior=p;
        auto expectCut=[&](unsigned expected){
            settle();
            for(auto* observer:{&host,&b}){
                const auto guests=observer->Visitors();
                auto guest=std::find_if(guests.begin(),guests.end(),[&](const auto& v){return v.id==a.Self();});
                check(guest!=guests.end() && guest->pose.style==p.style && guest->pose.haircut==expected &&
                      guest->pose.controls.keys==p.controls.keys,"hair choice and vehicle controls");
            }
        };
        p.controls.keys=63;
        p.haircut=3;expectCut(3);
        p.haircut=2;expectCut(2);
        p.style=unsigned(AstronautMesh::Style::Woman);
        p.haircut=1;expectCut(1);
        p.haircut=255;expectCut(0);
        p.style=unsigned(AstronautMesh::Style::Girl);
        p.haircut=3;expectCut(0);
        p=prior;
        std::cout<<"Adult hairstyle replication, fallback and vehicle controls passed"<<std::endl;
    }
    {
        const unsigned owner=a.Self();
        std::vector<PropPose> props(27);
        for(unsigned i=0;i<props.size();++i){
            auto& item=props[i];
            item.model=i==0?PickupMesh::end:Fleet::firstGame+int(i%3);
            item.body=p.body;item.system=p.system;
            item.position=hull.position+V(i*4.,0,14.);
        }
        auto invalid=props.back();invalid.driver=owner;
        props.push_back(invalid);
        invalid.driver=MaxPlayers;invalid.model=0;
        props.push_back(invalid);
        a.PublishPlacedProps(props);
        props.resize(27);
        settle(90);
        check(host.PlacedProps(owner).size()==27 && b.PlacedProps(owner).size()==27 &&
              b.PlacedProps(owner).back().position==props.back().position,"paged ground scenery");
        const unsigned version=b.PlacedRevision(owner);
        a.PublishPlacedProps(props);
        check(a.PlacedRevision(owner)==1 && version==1,"duplicate scenery revisions");
        Session late;
        check(late.Join("127.0.0.1",host.BoundPort()),"late scenery join");
        double t=0;int r=0;bool live=true;
        for(int i=0;i<140 && late.PlacedProps(owner).size()!=27;++i){
            late.Tick(q,t,r,live);settle(1);
            check(late.PlacedProps(owner).empty() || late.PlacedProps(owner).size()==27,
                  "partial scenery published during join");
        }
        check(late.PlacedProps(owner).size()==27,"late scenery snapshot");
        props.resize(13);
        a.PublishPlacedProps(props);settle();
        check(b.PlacedProps(owner).size()==13 && b.PlacedRevision(owner)==version+1,"remove archived props");
        props.push_back(props.back());props.back().position.x+=42.;
        a.PublishPlacedProps(props);settle();
        check(b.PlacedProps(owner).size()==14 && b.PlacedProps(owner).back().position==props.back().position,
              "append archived prop");
        a.PublishPlacedProps({});settle();
        check(host.PlacedProps(owner).empty() && b.PlacedProps(owner).empty() &&
              b.PlacedRevision(owner)==version+3,"clear archived props");
    }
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
        to.owner=ShipId(b.Self(),13);to.variant=EnduranceHull;to.position.z+=80.;to.powered=1;
        p.walking=from.owner+1;p.crew={0,-.17f,PilotSeat::stand};
        p.position=(from.position+V(p.crew))/Astronomy::metresPerAu;
        a.PublishShip(from);b.PublishShip(to);settle();
        auto request=[&](bool automatic){
            check(a.RequestDock(from.owner,to.owner,automatic)!=0,"send dock request");
            settle();
            const auto offer=b.IncomingDock();
            check(offer.token && offer.target==to.owner && offer.source==from.owner &&
                  !host.IncomingDock().token && !a.IncomingDock().token,"owner-only notification");
            return offer;
        };
        const auto first=request(false);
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
        const auto second=request(true);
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
        // A descending receiver can travel 19 m in the time its pose takes
        // to reach the pilot and the pilot's sample takes to come back.
        path.Pose(to,path.duration*.63,from.position,axes);
        from.axes=glm::mat3(axes);
        p.position=(from.position+axes*V(p.crew))/Astronomy::metresPerAu;
        a.SetDockApproach(from,to);
        a.PublishShip(from);settle();
        auto displayed=to;
        displayed.position.y-=19.;
        displayed.axes=glm::mat3_cast(glm::angleAxis(.018f,glm::vec3(1,0,0)));
        V expected;
        path.Pose(displayed,path.duration*.63,expected,axes);
        for(auto* viewer:{&host,&b}){
            auto poses=viewer->Ships();
            // Exercise both the local helm and the merged unattended hull.
            if(viewer==&host)for(auto& other:poses)if(other.owner==to.owner)other=displayed;
            viewer->AlignDockingView(poses,viewer==&b?displayed:ShipState{});
            bool seen=false;
            for(const auto& other:poses)if(other.owner==from.owner){
                seen=true;
                check(glm::distance(other.position,expected)<.0001 &&
                      glm::distance(V(other.axes[1]),axes[1])<.00001 &&
                      glm::distance(V(other.axes[2]),axes[2])<.00001,"approach drifted off receiver");
            }
            check(seen && glm::distance(viewer->ShipById(from.owner)->position,from.position)<.0001 &&
                  viewer->Docking(to.owner).phase==DockPhase::Approved &&
                  !viewer->CanAccess(to.owner,a.Self()),"visual alignment changed authority");
        }
        auto ownView=a.Ships();
        a.AlignDockingView(ownView,displayed);
        for(const auto& other:ownView)if(other.owner==from.owner)
            check(glm::distance(other.position,from.position)<.0001,"pilot pose double corrected");
        auto aboard=from;
        aboard.position=expected;
        aboard.axes=glm::mat3(axes);
        auto passengerView=host.Ships();
        host.AlignDockingView(passengerView,aboard);
        for(const auto& other:passengerView)if(other.owner==to.owner)
            check(glm::distance(other.position,displayed.position)<.0001 &&
                  glm::distance(other.axes[2],displayed.axes[2])<.00001,"passenger receiver drift");
        path.Pose(to,path.duration,from.position,axes);
        from.axes=glm::mat3(axes);from.floorDock=1;
        p.position=(from.position+axes*V(p.crew))/Astronomy::metresPerAu;
        a.SetDockApproach(from,to);
        a.PublishShip(from);settle();
        for(auto* peer:{&host,&a,&b})
            check(peer->Docking(to.owner).phase==DockPhase::Linked && peer->CanAccess(to.owner,a.Self()) &&
                  peer->CanAccess(from.owner,b.Self()),"approved dock did not share both owners' clearance");
        const auto priorQ=q;
        q.walking=to.owner+1;q.crew={0,-.17f,PilotSeat::stand};
        q.position=(to.position+V(q.crew))/Astronomy::metresPerAu;
        check(!b.SetDockControl(to.owner,true) && !host.SetDockControl(from.owner,true),"unseated flight claim");
        b.RequestPilot(to.owner);settle();
        const auto verifyPair=[&](unsigned controller){
            for(auto* peer:{&host,&a,&b}){
                const auto left=peer->Docking(from.owner),right=peer->Docking(to.owner);
                const auto x=peer->ShipById(from.owner),y=peer->ShipById(to.owner);
                check(left.phase==DockPhase::Linked && left.token==right.token &&
                      left.Controller()==controller && right.Controller()==controller &&
                      x && y && ShipDocking::Joined(*x,*y) && ShipDocking::Stable(*x,*y),
                      "pair helm or port motion diverged");
            }
        };
        verifyPair(MaxShips);
        const double initial=a.ShipById(to.owner)->fuel;
        a.BurnDockJets(from.owner,.1);
        check(a.SetDockControl(from.owner,true),"request pair flight");settle();
        check(host.ShipById(to.owner)->fuel==initial,"pending helm spent assisting fuel");
        const auto declined=b.IncomingDock();
        check(declined.Requester()==from.owner && declined.Recipient()==to.owner &&
              !a.IncomingDock().token && !a.AnswerDock(declined,true) &&
              b.AnswerDock(declined,false),"pair owner decline");settle();
        verifyPair(MaxShips);
        check(a.SetDockControl(from.owner,true),"request again");settle();
        const auto cancelled=b.IncomingDock();
        check(cancelled.token && !b.AnswerDock(declined,true) && a.SetDockControl(from.owner,false),
              "pair cancellation or old reply");settle();
        check(!b.IncomingDock().token && a.SetDockControl(from.owner,true),"retry pair flight");settle();
        check(!b.AnswerDock(cancelled,true) && b.AnswerDock(b.IncomingDock(),true),"approve source helm");settle();
        verifyPair(from.owner);
        check(!b.SetDockControl(to.owner,true),"occupied pair control was stolen");
        from=*a.ShipById(from.owner);
        b.BurnDockJets(from.owner,.25);
        a.BurnDockJets(from.owner,.125);
        a.BurnDockJets(from.owner,.25);
        check(a.ShipById(to.owner)->fuel==initial-.375,"pending jet burns did not accumulate");
        from.position+=V(14,0,-3);
        from.velocity={3,-90,8};from.angularVelocity={0,.06,0};
        from.axes=glm::mat3_cast(glm::angleAxis(.08f,glm::vec3(0,1,0)))*from.axes;
        a.PublishShip(from);
        // A stale receiver motion packet must not steer the pair or break the seal.
        to.position.x-=20;b.PublishShip(to);settle();
        verifyPair(from.owner);
        for(auto* peer:{&host,&a,&b})
            check(peer->ShipById(to.owner)->fuel==initial-.375 && peer->ShipById(from.owner)->fuel==from.fuel,
                  "jet debit lost, repeated, or taken from wrong hull");
        to.inertial=1;b.PublishShip(to);settle();
        a.BurnDockJets(from.owner,.125);settle();
        check(host.ShipById(to.owner)->fuel==initial-.375,"inertial hull spent assisting fuel");
        check(glm::distance(host.ShipById(from.owner)->position,from.position)<.0001 &&
              b.SetDockControl(to.owner,false),"receiver veto or source motion");settle();
        verifyPair(MaxShips);
        check(b.SetDockControl(to.owner,true),"request receiver helm");settle();
        const auto reverse=a.IncomingDock();
        check(reverse.Requester()==to.owner && reverse.Recipient()==from.owner && a.AnswerDock(reverse,true),
              "approve receiver helm");settle();
        verifyPair(to.owner);
        b.BurnDockJets(to.owner,.125);
        to=*b.ShipById(to.owner);to.position+=V(2,1,0);b.PublishShip(to);settle();
        verifyPair(to.owner);
        check(host.ShipById(from.owner)->fuel==from.fuel-.125,"reverse helm jet debit");
        check(glm::distance(host.ShipById(to.owner)->position,to.position)<.0001,"receiver motion lost");
        b.RequestPilot(MaxShips);settle();verifyPair(MaxShips);
        q=priorQ;
        a.CancelDock(from.owner,to.owner,second.request);settle();
        check(!a.CanAccess(to.owner,a.Self()) && !b.CanAccess(from.owner,b.Self()) &&
              !b.IncomingDock().token,"undocking retained access or revived an invitation");
        for(auto* peer:{&host,&a,&b})check(!ShipDocking::Deployed(*peer->ShipById(from.owner)) &&
              !ShipDocking::Deployed(*peer->ShipById(to.owner)),"undock left a deployed port");
        a.RequestPilot(MaxShips);a.DismissShip(from.owner);b.DismissShip(to.owner);p=prior;settle();
        std::cout<<"Dock responses, receiver-relative rendering, approval, paired flight and release passed"<<std::endl;
    }
    {
        Session::SetBodyCheck([](int system,int body,double metres,bool){
            return system==-2 && body==2 && metres>6500000.;
        });
        auto hub=hull;
        hub.owner=ShipId(a.Self(),19);hub.variant=StationHub;
        auto module=hub;
        module.owner=ShipId(a.Self(),18);module.variant=StationHabitat;
        auto low=module;
        low.position.y=6400000;
        a.PublishShip(low);a.PublishShip(hub);settle();
        check(!host.ShipById(low.owner) && host.ShipById(hub.owner),"atmospheric station spawn");
        module.stationParent=hub.owner;module.stationPort=4;
        StationDock::Follow(module,hub);
        a.PublishShip(module);settle();
        const auto moored=[&](const ShipState& child,const ShipState& parent){
            for(auto* peer:{&a,&b,&host}){
                auto actual=peer->ShipById(child.owner);
                check(actual && actual->stationParent==parent.owner &&
                      actual->stationPort==child.stationPort,"station link diverged");
                auto expected=child;StationDock::Follow(expected,parent);
                check(glm::distance(actual->position,expected.position)<.001 &&
                      glm::distance(actual->velocity,expected.velocity)<.001,"station rigid pose");
            }
        };
        moored(module,hub);
        {
            const Pose prior=q;
            auto visit=[&](unsigned kiosk){
                const double a=glm::two_pi<double>()*kiosk/12.;
                q.walking=std::uint8_t(hub.owner+1);
                q.crew={float(10.*std::sin(a)),.91f,float(10.*std::cos(a))};
                q.position=(hub.position+glm::dmat3(hub.axes)*V(q.crew))/Astronomy::metresPerAu;
                q.outfit=255; // Remote poses must use verified equipment.
                settle();
            };
            const auto buy=[&](unsigned product,Economy::Result result){
                const Economy::Order order{Economy::Action::Buy,product,7,b.ShipGeneration(hub.owner),hub.owner};
                check(b.Buy(order) && !b.Buy(order),"station order pending");
                Economy::Receipt receipt;
                for(int i=0;i<150 && !b.TakeSale(receipt);++i)settle(1);
                check(receipt.order.serial && receipt.order.item==product && receipt.result==result &&
                      !b.SalePending(),"station receipt");
                return receipt;
            };
            visit(7);
            buy(0,Economy::Result::Missing);
            buy(14,Economy::Result::Accepted);
            check(b.StationOutfit()==1,"changing pod");
            q.style=unsigned(AstronautMesh::Style::Woman);
            q.haircut=3;
            visit(0);
            const auto guests=a.Visitors();
            auto guest=std::find_if(guests.begin(),guests.end(),[&](const auto& v){return v.id==b.Self();});
            check(guest!=guests.end() && guest->pose.walking==hub.owner+1 && guest->pose.outfit==1 &&
                  guest->pose.haircut==3,
                  "public station visitor and verified outfit");
            buy(0,Economy::Result::Denied);
            if(!dedicated){
                unsigned move=0;
                check(host.SubmitChat("/addcurrency credits "+std::to_string(b.Self()+1)+" 15000",move),
                      "fund station buyer");
                settle();
                const auto paid=buy(0,Economy::Result::Accepted);
                const auto ship=StationShop::Delivery(paid,hub,b.Self());
                check(paid.delivery && b.ShipGeneration(ship.owner)==paid.delivery &&
                      b.Balance().credits==1000,"delivery charge and generation");
                b.PublishShip(ship);settle();moored(ship,hub);
                b.PublishShip(ship);settle();moored(ship,hub);
                visit(5);buy(9,Economy::Result::Accepted);
                check(b.StationOutfit()==3 && b.Balance().credits==680,"purchase helmet");
                visit(8);buy(17,Economy::Result::Accepted);
                check(b.StationOutfit()==1,"reset gear retains body");
                buy(9,Economy::Result::Accepted);
                check(b.StationOutfit()==3 && b.Balance().credits==680 &&
                      StationShop::Owned(9,b.StationOwned()),"free re-equip");
                b.DismissShip(ship.owner);
            }
            q=prior;settle();
            std::cout<<"Public station access, outfit sync and purchase checks passed"<<std::endl;
        }
        auto cycle=hub;
        cycle.stationParent=module.owner;cycle.stationPort=1;
        auto duplicate=module;
        duplicate.owner=ShipId(b.Self(),0);
        a.PublishShip(cycle);b.PublishShip(duplicate);a.RequestPilot(hub.owner);settle();
        check(!host.ShipById(duplicate.owner) && !host.ShipById(hub.owner)->Moored() &&
              host.ShipById(hub.owner)->pilot==MaxPlayers,"station cycle, pilot or occupied socket");
        a.RequestPilot(MaxShips);b.DismissShip(duplicate.owner);
        auto visitor=hull;
        visitor.owner=ShipId(b.Self(),1);visitor.stationParent=module.owner;visitor.stationPort=1;
        StationDock::Follow(visitor,module);
        auto free=visitor;
        free.stationParent=MaxShips;free.stationPort=0;b.PublishShip(free);settle();
        b.PublishShip(visitor);settle();moored(visitor,module);
        hub.position.x+=64.;hub.angularVelocity={0,.02,0};
        hub.axes=glm::mat3_cast(glm::angleAxis(.18f,glm::vec3(0,1,0)));
        a.PublishShip(hub);settle();
        StationDock::Follow(module,hub);
        moored(module,hub);moored(visitor,module);
        StationDock::Release(module);a.PublishShip(module);settle();
        check(!host.ShipById(module.owner)->Moored(),"module release");
        moored(visitor,module);
        a.DismissShip(module.owner);settle();
        for(auto* peer:{&a,&b,&host})check(!peer->ShipById(visitor.owner)->Moored(),"orphaned station child");
        a.DismissShip(hub.owner);b.DismissShip(visitor.owner);settle();
        Session::SetBodyCheck(nullptr);
        std::cout<<"Orbital station validation, nested mooring and release passed"<<std::endl;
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
    station.position.z=200;station.powered=1;station.inertial=0;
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
    ranger.powered=ranger.floorDock=1;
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
    check(host.Docking(ranger.owner).phase==DockPhase::Linked && a.SetDockControl(ranger.owner,true),
          "premounted Ranger did not register");settle();
    a.BurnDockJets(ranger.owner,.25);a.PublishShip(station);settle();
    check(host.ShipById(station.owner)->fuel==station.fuel-.25 &&
          b.ShipById(station.owner)->fuel==station.fuel-.25,"same-owner jet debit");
    check(host.Docking(station.owner).Controller()==ranger.owner && !a.IncomingDock().token &&
          a.SetDockControl(ranger.owner,false),"same-owner helm needs no approval");settle();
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
    check(!host.ShipById(yacht.owner) && !b.ShipById(yacht.owner),"fourth ship in space was accepted");
    a.DismissShip(yacht.owner);
    a.DismissShip(hull.owner);settle();
    a.PublishShip(yacht);settle();
    check(host.ShipById(yacht.owner).has_value(),"space quota did not free a replacement berth");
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
    a.PublishPlacedProps({p.prop});
    p.prop={};settle(66);
    check(b.PlacedProps(a.Self()).size()==1 && b.PlacedProps(a.Self()).front().DeckShip()==yacht.owner,
          "archive a deck fixture without occupying the active slot");
    a.PublishPlacedProps({});
    check(!a.TableView().generation,"packed table retained focus");
    std::cout<<"Yacht boardroom reservation and release passed"<<std::endl;
    std::cout<<(dedicated?"Dedicated":"Player hosted")<<" two clients: permission, hatch, ramp, cabin, close passed"<<std::endl;
}
int main(){try{
    check(FleetArt::Load("assets/fleet/finish.bin"),"fleet");localStation();run(false);run(true);
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}}
