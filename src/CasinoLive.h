#pragma once
#include "CasinoTables.h"
#include "CasinoSlots.h"
#include "LoungeGames.h"
#include <string>

namespace Fleet::Casino {
// Render only the viewer's snapshot. A concealed hand has a public number
// of backs even when the server did not send a single card identity.
struct Spread {
    int values[12]{};
    unsigned count=0;
};
inline Spread VisibleHand(const Lounge::View& view,unsigned seat,unsigned viewer){
    Spread hand;
    const bool dealer=seat==Lounge::bot+1;
    const bool poker=view.station==Lounge::poker;
    if(!view.playing || (dealer && poker) || seat>Lounge::bot+1)return hand;
    if(!dealer && (!(view.playing&(1u<<seat)) || (view.folded&(1u<<seat))))return hand;
    const auto& cards=dealer?view.dealer:view.hands[seat];
    const bool down=poker && view.waiting && seat!=viewer;
    hand.count=dealer && view.waiting?2u:poker?5u:std::min(cards.count,12u);
    for(unsigned j=0;j<hand.count;++j){
        const bool hidden=down || (dealer && view.waiting && j!=0);
        hand.values[j]=hidden || j>=cards.count?-1:int(cards.cards[j]);
    }
    return hand;
}

// Before settlement, poker stakes sit in the pot and blackjack stakes
// stay with each hand. Net already includes the original deduction.
inline unsigned ChipsAtSeat(const Lounge::View& v,unsigned seat){
    if(seat>Lounge::bot || !(v.playing&(1u<<seat)))return 0;
    if(v.waiting)return v.station==Lounge::blackjack?Lounge::stake:0;
    return unsigned(int(Lounge::stake)+std::clamp(v.net[seat],-int(Lounge::stake),int(3*Lounge::stake)));
}
inline void Wager(Builder& b,float x,float z,unsigned chips,V color){
    // One chip per point or credit, in columns of ten.
    const unsigned stacks=(chips+9)/10;
    for(unsigned k=0;k<stacks;++k){
        Tables::Chips(b,{x+(float(k)-.5f*(stacks-1))*.059f,Tables::felt+.0012f,z},
                      int(std::min(chips-k*10,10u)),color);
    }
}

inline void Fan(Builder& b,const Spread& cards,float x,float z,float width,float span,unsigned discard=0){
    if(!cards.count)return;
    const float step=cards.count>1?std::min(.89f*width,(span-width)/(cards.count-1)):0;
    for(unsigned j=0;j<cards.count;++j){
        const float offset=(float(j)-.5f*(cards.count-1))*step;
        const bool selected=discard&(1u<<j);
        // Slide selections toward the dealer while preserving the order
        // of the overlapping edges and the visibility of each card index.
        const V center(x+offset,Tables::felt+.0006f+.002f*j,z-(selected?.015f:0));
        Card(b,center,width,0,cards.values[j]);
    }
}

inline void RoundPieces(Builder& b,const Lounge::View& v,unsigned viewer,unsigned discard,float frame){
    using namespace Tables;
    if(v.Slots()){
        if(v.round)SlotReels(b,v.reels,frame);
        return;
    }
    if(!v.playing)return;
    const bool poker=v.station==Lounge::poker;
    const unsigned seats=std::popcount(v.playing);
    if(seats>4)return;
    constexpr float middle=.097f;
    constexpr unsigned house=Lounge::bot+1;
    auto label=[&](const std::string& text,float x,float z,float height,V color){
        Lettering(b,text.c_str(),{x,felt+.0016f,z},across,away,height,color,Matte);
    };
    if(poker){
        if(v.waiting)Wager(b,middle,-.159f,std::min(v.pot,4*Lounge::stake),gold);
        else label("SHOWDOWN",middle,-.159f,.031f,print);
        label(std::to_string(v.pot),.667f,-.100f,.030f,ivory);
        label(std::to_string(seats),.667f,.136f,.030f,ivory);
    }else{
        Fan(b,VisibleHand(v,house,viewer),middle,-.162f,.106f,.612f);
        label(v.waiting?"-":std::to_string(v.dealer.Sum()),.667f,-.100f,.030f,ivory);
        const bool playing=viewer<Lounge::players && (v.playing&~v.folded&(1u<<viewer));
        label(playing?std::to_string(v.hands[viewer].Sum()):"-",.667f,.136f,.030f,ivory);
    }

    constexpr V colors[]={{.74f,.037f,.052f},{.035f,.164f,.69f},{.029f,.405f,.205f},{.42f,.08f,.54f}};
    unsigned place=0;
    for(unsigned seat=0;seat<=Lounge::bot;++seat){
        const unsigned bit=1u<<seat;
        if(!(v.playing&bit))continue;
        const bool folded=v.folded&bit,mine=viewer==seat;
        const float spacing=seats==2?.566f:seats==3?.446f:.333f;
        const float x=seats==1?middle:-.155f+spacing*(float(place)-.5f*(seats-1));
        const float span=seats==1?.62f:spacing-.026f;
        const float width=seats<=2?.096f:seats==3?.084f:.074f;
        const unsigned marked=poker && mine && (v.waiting&bit)?discard:0;
        Fan(b,VisibleHand(v,seat,viewer),x,.141f,width,span,marked);
        std::string caption=mine?"YOU":seat==Lounge::bot?"HOUSE":"P"+std::to_string(seat+1);
        if(folded)caption+=" FOLD";
        else if(!poker)caption+=" "+std::to_string(v.hands[seat].Sum());
        else if(v.Finished() && (v.winners&bit))caption+=" WIN";
        label(caption,x,.222f,.016f,mine?ivory:print);
        Wager(b,x,.409f,ChipsAtSeat(v,seat),colors[place]);
        ++place;
    }
}
}
