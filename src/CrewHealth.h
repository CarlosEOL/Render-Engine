#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

// Fictional crew condition meters. All rates use active play seconds.
namespace CrewHealth {
// Order is also the save layout. Paired limb segments run from body to tip.
enum Region : unsigned {
    Head,Chest,Abdomen,LeftArm,RightArm,LeftForearm,RightForearm,LeftHand,RightHand,
    LeftThigh,RightThigh,LeftLeg,RightLeg,LeftFoot,RightFoot,Count
};
enum class Injury { Blunt,Puncture,Fracture,Missing };
enum class Remedy { Morphine,Coagulant,TraumaGel,Antidote,Stimulant };
inline constexpr const char* Name(unsigned region){
    constexpr const char* names[]={"Head","Chest","Abdomen","Left upper arm","Right upper arm",
        "Left forearm","Right forearm","Left hand","Right hand","Left thigh","Right thigh",
        "Left lower leg","Right lower leg","Left foot","Right foot"};
    static_assert(std::size(names)==Count);
    return region<Count?names[region]:"Unknown";
}
struct Part {
    double trauma=0,puncture=0,bleeding=0;
    bool fractured=false,missing=false;
    double Severity()const{
        return missing?1.:std::max({trauma,puncture,bleeding,fractured?.65:0.});
    }
};

class State {
    enum class Fatal { None,Trauma,BloodLoss,Overdose,Vacuum };
    std::array<Part,Count> parts{};
    double blood=1,alcohol=0,bone=1,fatigue=0,care=0;
    double morphine=0,overload=0,shock=0,hypoxia=0;
    bool exposed=false;
    Fatal fatal=Fatal::None;
    static constexpr double wake=4.,maxShock=24.,criticalBlood=.10,faintBlood=.23;
    static constexpr double clotSeconds=420.,stabilizeSeconds=200.;
    static constexpr double impaired=.48,blackout=.71,clearance=1./240.,sobering=.18/150.;
    static constexpr double dazed=.32,oxygenRecovery=12.;
    static constexpr double Unit(double value){return std::clamp(value,0.,1.);}
    static constexpr unsigned ChainEnd(unsigned region){return region<LeftThigh?LeftThigh:Count;}
    // These normalized inventory effects are fictional. A high active load
    // continues to build toxicity for a while, even after the last item.
    double RiskSeconds()const{return std::max(0.,(morphine-.60)/clearance);}
    double OverloadAfter(double dt)const{
        const double rise=std::min(dt,RiskSeconds());
        return std::max(0.,overload+.024*rise-.020*(dt-rise));
    }
    double ToxicityAfter(double dt)const{
        return std::max(0.,morphine-dt*clearance)*(1.+.5*std::max(0.,alcohol-dt*sobering))
               +OverloadAfter(dt);
    }
    double BloodAfter(double dt)const{
        double remaining=blood,untilClotted=0;
        for(const auto& p:parts)if(p.bleeding>0){
            untilClotted=std::max(untilClotted,p.bleeding*clotSeconds);
            const double t=std::min(dt,p.bleeding*clotSeconds);
            remaining-=t*(p.bleeding-.5*t/clotSeconds)/210.;
        }
        // Only surviving crew stabilize after the last wound clots. Count
        // the partial interval so slow frames do not delay or skip recovery.
        if(remaining>criticalBlood && remaining<.35 && dt>untilClotted)
            remaining=std::min(.35,remaining+(dt-untilClotted)/stabilizeSeconds);
        return Unit(remaining);
    }
    template<class Reached>
    static double Crossing(double end,Reached reached){
        double start=0;
        for(int i=0;i<44;++i){
            const double mid=(start+end)*.5;
            if(reached(mid))end=mid;else start=mid;
        }
        return end;
    }
public:
    // Quantize the visible marks to keep gradual healing out of the mesh
    // cache key until a shade actually changes. Hidden injuries stay local.
    std::array<std::uint8_t,4> Bruising()const{
        const auto level=[&](Region region){
            const auto& p=parts[region];
            return std::max(p.trauma,p.puncture);
        };
        const auto shade=[](double value){
            return int(std::ceil(7.*std::clamp(value,0.,1.)));
        };
        const auto pair=[&](double a,double b){return std::uint8_t(shade(a)|(shade(b)<<3));};
        const auto arm=[&](unsigned side){
            return std::max({level(Region(LeftArm+side)),level(Region(LeftForearm+side)),level(Region(LeftHand+side))});
        };
        const auto leg=[&](unsigned side){
            return std::max({level(Region(LeftThigh+side)),level(Region(LeftLeg+side)),level(Region(LeftFoot+side))});
        };
        return {std::uint8_t((100*shade(level(Head))+3)/7),pair(level(Chest),level(Abdomen)),
                pair(arm(0),arm(1)),pair(leg(0),leg(1))};
    }
    const Part& operator[](unsigned region)const{
        static constexpr Part none{};
        return region<Count?parts[region]:none;
    }
    double Blood()const{return blood;}
    double BloodLoss()const{return 1.-blood;}
    double Alcohol()const{return alcohol;}
    bool Dead()const{return fatal!=Fatal::None;}
    double Morphine()const{return morphine;}
    double Toxicity()const{return Unit(morphine*(1.+.5*alcohol)+overload);}
    double Hypoxia()const{return hypoxia;}
    // The pressure sampler calls this once per active tick, before Advance.
    // Slow the second half of the game meter to leave time for a carried
    // rescue. Crossing the blackout boundary preserves any unused time.
    void Exposure(double dt,bool vacuum){
        if(Dead() || !(dt>0 && dt<=86400))return;
        exposed=vacuum;
        if(!vacuum){
            hypoxia=std::max(0.,hypoxia-dt/oxygenRecovery);
            if(hypoxia<1.e-10)hypoxia=0;
            return;
        }
        const double elapsed=(hypoxia<.5?28.*hypoxia:14.+120.*(hypoxia-.5))+dt;
        if(elapsed>=74.-1.e-8){
            hypoxia=1;
            fatal=Fatal::Vacuum;
        }else hypoxia=elapsed<14.-1.e-8?elapsed/28.:.5+std::max(0.,elapsed-14.)/120.;
    }
    bool Unconscious()const{
        return !Dead() && (hypoxia>=.5 || shock>wake || blood<faintBlood || alcohol>=.89 || Toxicity()>=blackout);
    }
    bool Stunned()const{
        return !Dead() && !Unconscious() && (hypoxia>dazed || shock>0 || alcohol>.82 || Toxicity()>=impaired);
    }
    double Pain()const{
        if(Dead())return 0;
        double worst=0,total=0;
        for(const auto& p:parts){
            const double severity=p.Severity();
            worst=std::max(worst,severity);
            total+=severity;
        }
        return Unit(.72*worst+.14*total)*(1.-std::min(.91,3.*morphine));
    }
    // Estimate the time to regain control without outside help. Zero
    // means either no disability or no spontaneous recovery is possible.
    double RecoverySeconds()const{
        if(Dead() || (!Stunned() && !Unconscious()))return 0;
        double wait=std::max(shock,(alcohol-.82)/sobering);
        if(exposed && hypoxia+wait/28.>dazed)return 0;
        wait=std::max(wait,(hypoxia-dazed)*oxygenRecovery);
        if(Toxicity()>=impaired){
            if(ToxicityAfter(RiskSeconds())>=1.)return 0;
            wait=std::max(wait,Crossing(300.,[&](double t){return ToxicityAfter(t)<impaired;}));
        }
        if(BloodAfter(wait)<faintBlood){
            double clot=0;
            for(const auto& p:parts)clot=std::max(clot,p.bleeding*clotSeconds);
            const double low=BloodAfter(clot);
            if(low<=criticalBlood)return 0;
            wait=std::max(wait,clot+(faintBlood-low)*stabilizeSeconds);
        }
        return wait;
    }
    const char* Cause()const{
        if(fatal==Fatal::Trauma)return "Critical injury";
        if(fatal==Fatal::BloodLoss)return "Blood loss";
        if(fatal==Fatal::Overdose)return "Morphine overdose";
        if(fatal==Fatal::Vacuum || hypoxia>dazed)return "Vacuum exposure";
        if(blood<faintBlood)return "Blood loss";
        if(Toxicity()>=impaired)return "Morphine overdose";
        if(alcohol>.82)return "Intoxication";
        if(shock>0)return "Impact trauma";
        return "Stable";
    }
    double Fatigue()const{return fatigue;}
    double BoneDensity()const{return bone;}
    unsigned MissingCount()const{
        unsigned n=0;
        for(const auto& p:parts)n+=p.missing;
        return n;
    }
    unsigned FractureCount()const{
        unsigned n=0;
        for(const auto& p:parts)n+=p.fractured;
        return n;
    }
    double InternalBleeding()const{
        double total=0;
        for(const auto& p:parts)total+=p.bleeding;
        return Unit(total);
    }
    double Health()const{
        if(Dead())return 0;
        double damage=0;
        for(unsigned i=0;i<Count;++i)damage+=parts[i].Severity()*(i<LeftArm?.24:.055);
        return Unit(blood*(1.-damage));
    }
    double SpeedScale()const{
        if(Dead() || Unconscious() || Stunned())return 0;
        double legs=0;
        for(unsigned i=LeftThigh;i<Count;++i)legs+=parts[i].Severity();
        return std::max(.40,1.-.065*legs-.22*BloodLoss()-.14*alcohol-.05*fatigue-.16*Pain());
    }
    const char* Warning()const{
        if(Dead())return "Deceased";
        if(Unconscious())return "Unconscious";
        if(Stunned())return "Stunned";
        if(hypoxia>0)return exposed?"Vacuum exposure":"Low oxygen";
        if(blood<.35 || Health()<.22)return "Critical condition";
        if(InternalBleeding()>.01)return "Internal bleeding";
        if(MissingCount())return "Limb replacement needed";
        if(FractureCount())return "Fracture";
        if(blood<.99)return "Blood loss";
        if(alcohol>.55)return "Impaired";
        if(fatigue>.80)return "Exhausted";
        if(bone<.70)return "Low bone density";
        for(const auto& p:parts)if(p.puncture>0)return "Puncture";
        return Health()<.99?"Blunt trauma":"Stable";
    }
    bool Drink(double units=1){
        if(Dead() || !(units>0 && units<=10))return false;
        alcohol=Unit(alcohol+.18*units);
        if(Toxicity()>=1.)fatal=Fatal::Overdose;
        return true;
    }
    // Return false for ineffective items so callers can keep the inventory
    // slot. External aid can reach an unconscious crew member.
    bool Apply(Remedy remedy){
        if(Dead())return false;
        switch(remedy){
        case Remedy::Morphine:
            morphine=Unit(morphine+.26);
            if(Toxicity()>=1.)fatal=Fatal::Overdose;
            return true;
        case Remedy::Coagulant:
            if(InternalBleeding()<=0)return false;
            for(auto& p:parts)p.bleeding=0;
            return true;
        case Remedy::TraumaGel:{
            bool used=blood<1.;
            for(auto& p:parts){
                used|=p.trauma>0 || p.puncture>0;
                p.trauma=std::max(0.,p.trauma-.42);
                p.puncture=std::max(0.,p.puncture-.35);
            }
            blood=Unit(blood+.16);
            return used;
        }
        case Remedy::Antidote:
            if(morphine<=0 && overload<=0 && alcohol<=0)return false;
            morphine=overload=alcohol=0;
            return true;
        case Remedy::Stimulant:
            if(shock<=0 && fatigue<=0)return false;
            shock=0;
            fatigue=std::max(0.,fatigue-.65);
            return true;
        default:return false;
        }
    }
    bool Hit(unsigned region,Injury kind,double severity=1){
        if(Dead() || region>=Count || !(severity>0 && severity<=1) || parts[region].missing)return false;
        auto& p=parts[region];
        const double previous=p.trauma+p.puncture;
        switch(kind){
        case Injury::Blunt:
            p.trauma=Unit(p.trauma+severity);
            if(severity>.48+.34*bone)p.fractured=true;
            p.bleeding=Unit(p.bleeding+std::max(0.,severity-.55)*.75);
            break;
        case Injury::Puncture:
            p.puncture=Unit(p.puncture+severity);
            p.bleeding=Unit(p.bleeding+.8*severity);
            break;
        case Injury::Fracture:
            p.fractured=true;
            p.trauma=Unit(p.trauma+severity*.5);
            break;
        case Injury::Missing:
            if(region<LeftArm)return false;
            // One incident. Affected downstream sections are unavailable
            // but do not inflict separate damage events.
            for(unsigned i=region;i<ChainEnd(region);i+=2)parts[i]={0,0,0,false,true};
            p.bleeding=.6*severity;
            break;
        default:return false;
        }
        care=0;
        const double impact=kind==Injury::Missing?1.:severity*(region==Head?1.35:region<LeftArm?1.:.65);
        if(impact>=.84)shock=std::max(shock,std::min(maxShock,8.+24.*(impact-.84)));
        else if(impact>=.48)shock=std::max(shock,1.+8.*(impact-.48));
        if((region==Head && p.trauma+p.puncture>=1.) ||
           (region<LeftArm && previous+severity>=1.45) || Health()<=0)
            fatal=Fatal::Trauma;
        return true;
    }
    // Game injury weights for a failed cockpit. The restraint takes a
    // small load even when the hull breaks apart at rest. Additional
    // trauma follows the kinetic energy of motion relative to the seat.
    void HullLoss(double left,double up,double forward){
        const double energy=left*left+up*up+forward*forward;
        if(!std::isfinite(energy))return;
        const double scale=1./(energy+14.*14.);
        const double side=left*left*scale,vertical=up*up*scale,axial=forward*forward*scale;
        const double front=forward>0?axial:0.,back=axial-front;
        const double floor=up<0?vertical:0.,roof=vertical-floor;
        const auto bruise=[&](Region region,double load){
            if(load>.01)Hit(region,Injury::Blunt,std::min(1.,load));
        };
        bruise(Chest,.12+1.04*front+.53*back+.32*side+.23*vertical);
        bruise(Abdomen,.08+.58*front+.33*back+.38*side+.73*floor);
        bruise(Head,.66*front+.81*back+.58*side+1.1*roof+.21*floor);
        bruise(left>0?LeftArm:RightArm,1.06*side);
        bruise(left>0?LeftThigh:RightThigh,.72*side);
        for(const auto arm:{LeftForearm,RightForearm})bruise(arm,.42*front);
        for(const auto leg:{LeftLeg,RightLeg})bruise(leg,.32*front+1.04*floor);
        for(const auto foot:{LeftFoot,RightFoot})bruise(foot,.69*floor);
    }
    void Advance(double dt,bool zeroG,bool medbay,double exertion01=0,double externalFatigue01=0){
        if(Dead() || !(dt>0 && dt<=86400) || !std::isfinite(exertion01) || !std::isfinite(externalFatigue01))return;
        // Stop all clocks at the earliest fatal event. A large time step
        // must neither skip an overdose peak nor heal the body after death.
        if(!medbay){
            const double rising=std::min(dt,RiskSeconds());
            if(rising>0 && ToxicityAfter(rising)>=1.){
                dt=Crossing(rising,[&](double t){return ToxicityAfter(t)>=1.;});
                fatal=Fatal::Overdose;
            }
            if(blood<.35 || InternalBleeding()>0){
                const double remaining=BloodAfter(dt);
                if(remaining<=criticalBlood){
                    dt=Crossing(dt,[&](double t){return BloodAfter(t)<=criticalBlood;});
                    fatal=Fatal::BloodLoss;
                }
                blood=fatal==Fatal::BloodLoss?criticalBlood:remaining;
            }
        }
        const double exert=Unit(exertion01);
        const double target=medbay?0.:std::max(Unit(externalFatigue01),exert*.85);
        fatigue=Unit(fatigue+(target-fatigue)*-std::expm1(-dt/(medbay?5.:60.)));
        shock=std::max(0.,shock-dt*(medbay?5.:1.));
        overload=medbay?std::max(0.,overload-dt*.1):OverloadAfter(dt);
        morphine=std::max(0.,morphine-dt*(medbay?.09:clearance));
        alcohol=std::max(0.,alcohol-dt*(medbay?.04:sobering));
        // Resistance training mitigates gradual deconditioning in free fall.
        const double rate=medbay?1./30.:zeroG?(-1.+.8*exert)/10800.:(.45+exert)/7200.;
        bone=std::clamp(bone+rate*dt,.35,1.);
        if(medbay){
            care=std::min(30.,care+dt);
            blood=Unit(blood+dt/25.);
        }
        const double fade=medbay?5.:clotSeconds;
        for(auto& p:parts){
            p.bleeding=std::max(0.,p.bleeding-dt/fade);
            p.trauma=std::max(0.,p.trauma-dt/(medbay?12.:600.));
            p.puncture=std::max(0.,p.puncture-dt/(medbay?18.:1200.));
            if(medbay && care+1.e-8>=15.)p.fractured=false;
            if(medbay && care+1.e-8>=30.)p.missing=false;
        }
    }
    // Fixed-width normalized values keep a full crew record under 256
    // ASCII characters. Validate all flags and chain continuity on load.
    std::string Encode()const{
        constexpr char hex[]="0123456789abcdef";
        std::string out="2";
        auto put=[&](double value){
            const unsigned v=unsigned(value*65535.+.5);
            for(int i=12;i>=0;i-=4)out+=hex[(v>>i)&15];
        };
        for(double v:{blood,alcohol,bone,fatigue,care/30.})put(v);
        for(const auto& p:parts){
            put(p.trauma);put(p.puncture);put(p.bleeding);
            out+=p.missing?'2':p.fractured?'1':'0';
        }
        put(morphine);put(overload);put(shock/maxShock);put(hypoxia);
        out+=exposed?'1':'0';
        out+=hex[unsigned(fatal)];
        return out;
    }
    bool Decode(std::string_view in){
        constexpr size_t legacy=21+13*Count;
        if(!((in.size()==legacy && in.front()=='1') ||
             ((in.size()==legacy+13 || in.size()==legacy+18) && in.front()=='2')))return false;
        for(char c:in)if(!(c>='0' && c<='9') && !(c>='a' && c<='f'))return false;
        size_t i=1;
        auto get=[&](){
            unsigned value=0;
            for(int n=0;n<4;++n){
                const char c=in[i++];
                value=value*16+(c<='9'?c-'0':10+c-'a');
            }
            return value/65535.;
        };
        State next;
        next.blood=get();next.alcohol=get();next.bone=get();next.fatigue=get();next.care=30.*get();
        // The minimum density lies between adjacent quantization levels.
        if(next.bone<.35-.5/65535.)return false;
        next.bone=std::max(.35,next.bone);
        for(unsigned j=0;j<Count;++j){
            auto& p=next.parts[j];
            p.trauma=get();p.puncture=get();p.bleeding=get();
            const char flag=in[i++];
            if(flag>'2')return false;
            p.missing=flag=='2';p.fractured=flag=='1';
            if(p.missing && (j<LeftArm || p.trauma>0 || p.puncture>0))return false;
            if(j>=LeftForearm && j!=LeftThigh && j!=RightThigh &&
               next.parts[j-2].missing && !p.missing)return false;
        }
        if(in.front()=='2'){
            next.morphine=get();next.overload=get();next.shock=maxShock*get();
            if(in.size()==legacy+18){
                next.hypoxia=get();
                if(in[i]>'1')return false;
                next.exposed=in[i++]=='1';
            }
            if(in[i]>'4')return false;
            next.fatal=Fatal(in[i]-'0');
        }
        if(Dead() && !next.Dead())return false;
        *this=next;
        return true;
    }
#ifdef _WIN32
    bool Save(const std::wstring& file)const{
        if(file.empty())return false;
        const auto encoded=Encode();
        const std::wstring wide(encoded.begin(),encoded.end());
        return WritePrivateProfileStringW(L"Health",L"State",wide.c_str(),file.c_str())!=0;
    }
    bool Load(const std::wstring& file){
        if(file.empty())return false;
        wchar_t text[256]{};
        const auto count=GetPrivateProfileStringW(L"Health",L"State",L"",text,256,file.c_str());
        std::string encoded;
        for(unsigned i=0;i<count;++i){
            if(text[i]>127)return false;
            encoded+=char(text[i]);
        }
        return Decode(encoded);
    }
#endif
};
}
