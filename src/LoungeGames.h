#pragma once
#include "Economy.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <random>

namespace Lounge {
using Card=std::uint8_t;
constexpr unsigned players=8,bot=players,stake=10;
constexpr int blackjack=0,poker=1;
constexpr int spinFrames=36;
constexpr double animationHz=24.;
constexpr double spinDuration=spinFrames/animationHz;
inline constexpr int ReelStop(int index){return 19+index*8;}
inline float SpinFrame(double deadline,double now){
    return float(std::clamp(spinFrames-(deadline-now)*animationHz,0.,double(spinFrames)));
}
constexpr unsigned TableKey(unsigned source,unsigned station){return source*4+station;}
constexpr const char* names[]={"Blackjack","Five-card draw","Gold slots","Ice slots"};
enum class Move:unsigned { None,Practice,Join,Deal,Leave,Hit,Stand,Draw,Fold,Spin,FreeSpin };
enum class Result:unsigned { Ok,Unavailable,Changed,Funds,Wait,NeedTwo,Full };
struct Request {
    unsigned ship=0,generation=0,station=0,serial=0,round=0;
    Move move=Move::None;
    unsigned discard=0;
};
struct Hand {
    std::array<Card,12> cards{};
    unsigned count=0;
    bool operator==(const Hand&)const=default;
    int Sum()const{
        int total=0,aces=0;
        for(unsigned i=0;i<count && i<cards.size();++i){
            const int rank=cards[i]%13+2;
            total+=rank==14?11:std::min(rank,10);aces+=rank==14;
        }
        while(total>21 && aces-->0)total-=10;
        return total;
    }
    bool Natural()const{return count==2 && Sum()==21;}
    // High nibble is hand class. Remaining nibbles break ties by group
    // size, then by descending rank. Suits never break a poker tie.
    unsigned Score()const{
        int n[15]{};
        bool flush=true;
        for(int i=0;i<5;++i){++n[cards[i]%13+2];flush&=cards[i]/13==cards[0]/13;}
        n[1]=n[14];
        int run=0,straight=0,pairs=0;
        for(int i=1;i<=14;++i){
            run=n[i]?run+1:0;
            if(run>=5)straight=i;
            if(i>1 && n[i]==2)++pairs;
        }
        if(straight)return ((flush?8u:4u)<<20)+straight;
        unsigned score=0,kind=flush?5:pairs;
        for(int k=4;k>0;--k)for(int rank=14;rank>=2;--rank)if(n[rank]==k){
            if(k==4)kind=7;
            if(k==3)kind=pairs?6:3;
            score=(score<<4)+rank;
        }
        return (kind<<20)+score;
    }
};
constexpr const char* ranks[]={"High card","One pair","Two pair","Three of a kind","Straight","Flush","Full house","Four of a kind","Straight flush"};
using Accounts=std::array<Economy::Wallet*,players>;
struct View {
    unsigned ship=0,generation=0,station=0,round=0,revision=0,ack=0;
    Result result=Result::Ok;
    unsigned joined=0,playing=0,waiting=0,folded=0,winners=0,seconds=0;
    unsigned practice=1,spinner=players;
    std::array<Hand,players+1> hands{};
    Hand dealer{};
    std::array<unsigned,3> reels{};
    std::array<int,players+1> net{};
    unsigned pot=0;
    bool operator==(const View&)const=default;
    bool Finished()const{return playing && !waiting;}
    bool Slots()const{return station>=2;}
};
struct Table {
    View game;
    std::array<Card,52> deck{};
    unsigned next=0;
    double deadline=0;
    void Reset(unsigned ship,unsigned generation,unsigned station){
        *this={};
        game.ship=ship;game.generation=generation;game.station=station;
    }
    View For(unsigned who,double now)const{
        auto v=game;
        if(v.waiting){
            v.seconds=unsigned(std::clamp(deadline-now+.99,0.,45.));
            if(v.station==blackjack){v.dealer.count=1;v.dealer.cards[1]=0;}
        }
        for(unsigned i=0;i<=bot;++i){
            if(i!=who && v.station==poker && (v.waiting || (v.folded&(1u<<i))))v.hands[i]={};
        }
        return v;
    }
    static unsigned Multiplier(std::array<unsigned,3> r){
        if(r[0]==r[1] && r[1]==r[2])return r[0]==5?36:10;
        return (r[0]==r[1] || r[1]==r[2] || r[0]==r[2])?1:0;
    }
    void Give(Hand& hand){
        if(next<deck.size() && hand.count<hand.cards.size())hand.cards[hand.count++]=deck[next++];
    }
    void Pay(unsigned id,unsigned amount,const Accounts& accounts){
        if(!amount)return;
        game.net[id]+=int(amount);
        if(id<players && !game.practice)accounts[id]->Add(amount);
    }
    void Finish(const Accounts& accounts){
        auto& v=game;
        const auto active=v.playing&~v.folded;
        if(v.station==blackjack){
            while(v.dealer.Sum()<17 && next<deck.size())Give(v.dealer);
            for(unsigned i=0;i<players;++i)if(active&(1u<<i)){
                auto& h=v.hands[i];
                const int a=h.Sum(),b=v.dealer.Sum();
                unsigned amount=0;
                if(h.Natural())amount=v.dealer.Natural()?stake:stake*5/2;
                else if(a<=21 && !v.dealer.Natural())amount=b>21 || a>b?stake*2:a==b?stake:0;
                if(amount>stake)v.winners|=1u<<i;
                Pay(i,amount,accounts);
            }
        }else{
            unsigned high=0;
            for(unsigned i=0;i<=bot;++i)if(active&(1u<<i)){
                const auto score=v.hands[i].Score();
                if(score>high){v.winners=0;high=score;}
                if(score==high)v.winners|=1u<<i;
            }
            const unsigned count=std::popcount(v.winners);
            if(count){
                unsigned remainder=v.pot%count;
                for(unsigned i=0;i<=bot;++i)if(v.winners&(1u<<i)){
                    Pay(i,v.pot/count+(remainder?1:0),accounts);
                    if(remainder)--remainder;
                }
            }
        }
        v.waiting=v.joined=0;
        ++v.revision;
    }
    void Update(double now,unsigned nearby,const Accounts& accounts){
        auto& v=game;
        if(v.joined&~nearby){v.joined&=nearby;++v.revision;}
        if(!v.waiting)return;
        v.waiting&=~v.folded;
        const auto lost=v.playing&~nearby&~(1u<<bot)&~v.folded;
        if(lost){v.folded|=lost;v.waiting&=~lost;++v.revision;}
        if(!v.waiting || now>=deadline || (v.station==poker && std::popcount(v.playing&~v.folded)<=1))
            Finish(accounts);
    }
    Result Act(unsigned id,const Request& request,double now,const Accounts& accounts,std::mt19937& rng){
        auto& v=game;
        if(id>=players || request.ship!=v.ship || request.generation!=v.generation ||
           request.station!=v.station || request.round!=v.round)return Result::Changed;
        const auto move=request.move;
        const auto bit=1u<<id;
        auto funded=[&](unsigned i){
            const auto c=accounts[i]->credits;
            return c>=stake && c<=Economy::Wallet::limit-36*stake;
        };
        if(v.Slots()){
            if(move!=Move::Spin && move!=Move::FreeSpin)return Result::Unavailable;
            if(now<deadline)return Result::Wait;
            if(move==Move::Spin && !funded(id))return Result::Funds;
            v.practice=move==Move::FreeSpin;
            if(!v.practice)accounts[id]->credits-=stake;
            v.net={};v.net[id]=-int(stake);
            for(auto& symbol:v.reels)symbol=std::uniform_int_distribution<unsigned>(0,5)(rng);
            v.spinner=id;
            Pay(id,stake*Multiplier(v.reels),accounts);
            ++v.round;++v.revision;deadline=now+spinDuration;
            return Result::Ok;
        }
        if(!v.waiting){
            if(move==Move::Leave){
                v.joined&=~bit;++v.revision;
                return Result::Ok;
            }
            if(move==Move::Join || move==Move::Practice){
                const bool free=move==Move::Practice;
                if(v.joined && bool(v.practice)!=free)return Result::Changed;
                if(!free && !funded(id))return Result::Funds;
                if(std::popcount(v.joined)>=4)return Result::Full;
                if(!v.joined){v.hands={};v.dealer={};v.playing=v.folded=v.winners=v.pot=0;v.net={};}
                v.practice=free;v.joined|=bit;++v.revision;
                return Result::Ok;
            }
            if(move!=Move::Deal || !(v.joined&bit))return Result::Unavailable;
            if(!v.practice){
                if(v.station==poker && std::popcount(v.joined)<2)return Result::NeedTwo;
                for(unsigned i=0;i<players;++i)if((v.joined&(1u<<i)) && !funded(i))return Result::Funds;
            }
            for(unsigned i=0;i<deck.size();++i)deck[i]=Card(i);
            std::shuffle(deck.begin(),deck.end(),rng);
            next=0;v.playing=v.waiting=v.joined;
            if(v.station==poker && std::popcount(v.playing)==1)v.playing|=1u<<bot;
            ++v.round;deadline=now+45;
            for(unsigned i=0;i<=bot;++i)if(v.playing&(1u<<i)){
                if(!v.practice)accounts[i]->credits-=stake;
                v.net[i]=-int(stake);v.pot+=stake;
                auto& h=v.hands[i];
                for(int j=0;j<(v.station==poker?5:2);++j)Give(h);
                if(v.station==blackjack && h.Natural())v.waiting&=~(1u<<i);
            }
            if(v.station==blackjack){Give(v.dealer);Give(v.dealer);if(v.dealer.Natural())v.waiting=0;}
            else if(v.playing&(1u<<bot)){
                auto& h=v.hands[bot];
                const auto score=h.Score()>>20;
                if(score<4){
                    int n[13]{},swaps=0;
                    for(int k=0;k<5;++k)++n[h.cards[k]%13];
                    for(int k=0;k<5 && swaps<3;++k)if(n[h.cards[k]%13]==1 && h.cards[k]%13<11){
                        h.cards[k]=deck[next++];++swaps;
                    }
                }
            }
        }else{
            if(!(v.waiting&bit) || now>=deadline)return Result::Wait;
            auto& h=v.hands[id];
            if(v.station==blackjack){
                if(move==Move::Hit)Give(h);
                else if(move!=Move::Stand)return Result::Unavailable;
                if(move==Move::Stand || h.Sum()>=21 || h.count>=h.cards.size())v.waiting&=~bit;
            }else{
                if(move==Move::Fold)v.folded|=bit;
                else if(move==Move::Draw && request.discard<32 && std::popcount(request.discard)<=3){
                    for(int i=0;i<5;++i)if(request.discard&(1u<<i))h.cards[i]=deck[next++];
                }else return Result::Unavailable;
                v.waiting&=~bit;
            }
        }
        ++v.revision;
        if(!v.waiting || (v.station==poker && std::popcount(v.playing&~v.folded)<=1))Finish(accounts);
        return Result::Ok;
    }
};
} // namespace Lounge
