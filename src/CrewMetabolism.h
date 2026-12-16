#pragma once
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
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

// Fictional survival-game balance. Only adult avatars participate. The caller
// supplies active play seconds and distance travelled relative to the deck
// or terrain. No calendar, offline interval or simulation time rate is used.
namespace CrewMetabolism {
class State {
    static constexpr double buffer=700, capacity=5200, stomach=1900, counter=1.e9;
    double recent=0,energy=0,stored=0,fitness=0,fatigue=0,burned=0,cold=0;
    static double Unit(double v){return std::clamp(v,0.,1.);}
    static bool Active(double dt){return dt>0 && dt<=86400;}
    // Exact solution of d/dt x = gain * (1-x) - loss * x for this interval.
    static void Approach(double& x,double gain,double loss,double dt){
        const double rate=gain+loss;
        x=Unit(x+(gain/rate-x)*-std::expm1(-rate*dt));
    }
public:
    double Bloat()const{return Unit((recent-buffer)/850.);}
    double FatGain()const{return stored/(capacity-buffer);}
    double Fitness()const{return fitness;}
    double Fatigue()const{return fatigue;}
    double Cold()const{return cold;}
    double Energy()const{return energy;}
    double Burned()const{return burned;}
    double SpeedScale(double load=0)const{
        const double chill=Unit((cold-.35)/.65);
        return 1.+.075*fitness-.11*fatigue-.06*Unit(std::isfinite(load)?load:0.)-.12*chill*chill;
    }
    bool Feed(double kcal,bool adult=true){
        if(!adult || !(kcal>0 && kcal<=2000))return false;
        recent=std::min(stomach,recent+kcal);
        energy=std::min(capacity,energy+kcal);
        return true;
    }
    void Advance(double seconds,double distanceMetres,bool sprint,bool swimming,bool workout,
                 double load=0,bool adult=true){
        if(!adult || !Active(seconds) || !std::isfinite(load) || !std::isfinite(distanceMetres))return;
        // Ignore discontinuities such as entering a new coordinate frame.
        if(distanceMetres<0 || distanceMetres>8.*seconds)distanceMetres=0;
        const double movement=distanceMetres/seconds*(swimming?.24:sprint?.15:.10);
        const double work=std::max(movement,workout?.80:0.)*(1.+.30*Unit(load));
        const double rate=.16+work;
        burned=std::min(counter,burned+rate*seconds);
        recent=std::max(0.,recent-3.*seconds);

        // Body changes lag sustained surplus. Integrate a linearly falling
        // target until the food reserve reaches the threshold, then fade.
        // This also handles crossing it halfway through a slow frame.
        constexpr double lag=900.;
        const double extra=std::max(0.,energy-buffer);
        const double t=std::min(seconds,extra/rate);
        const double f=-std::expm1(-t/lag);
        stored+=(extra-stored)*f-rate*(t-lag*f);
        if(t<seconds)stored*=std::exp(-(seconds-t)/lag);
        stored=std::clamp(stored,0.,capacity-buffer);
        energy=std::max(0.,energy-rate*seconds);

        const double effort=Unit(work/.80);
        Approach(fitness,effort/2800.,1./28800.,seconds);
        Approach(fatigue,effort/80.,(1.-.85*effort)/40.,seconds);
    }
    void Exposure(double dt,double celsius,double windMps,bool wet,bool sheltered,bool suited,
                  double bodyFat01,double exertion01,bool adult=true){
        if(!adult || !Active(dt) || !std::isfinite(celsius) || !std::isfinite(windMps) ||
           !std::isfinite(bodyFat01) || !std::isfinite(exertion01))return;
        const double wind=Unit(windMps/20.);
        const double chill=sheltered || suited?0.:
            Unit((10.-celsius+wind*8.+(wet?12.:0.)-6.*Unit(exertion01))/35.);
        const double loss=chill*(1.-.22*Unit(bodyFat01))/90.;
        const double warmth=(1.-chill)/(sheltered || suited?38.:65.);
        Approach(cold,loss,warmth,dt);
    }

    // One versioned, locale-independent record. A truncated or invalid save
    // cannot partially overwrite the live state. No appearance data here.
    std::string Encode()const{
        std::string result="1";
        for(double v:{recent,energy,stored,fitness,fatigue,burned,cold}){
            char value[32];
            const auto n=std::to_chars(value,value+sizeof(value),v);
            result+=',';
            result.append(value,n.ptr);
        }
        return result;
    }
    bool Decode(std::string_view record){
        if(!record.starts_with("1,"))return false;
        record.remove_prefix(2);
        constexpr std::array limits{stomach,capacity,capacity-buffer,1.,1.,counter,1.};
        std::array<double,limits.size()> v{};
        for(size_t i=0;i<v.size();++i){
            const bool last=i+1==v.size();
            const auto field=record.substr(0,record.find(','));
            if(field.empty() || field.size()>32 || last!=(field.size()==record.size()))return false;
            const auto end=field.data()+field.size();
            const auto n=std::from_chars(field.data(),end,v[i]);
            if(n.ec!=std::errc{} || n.ptr!=end || !(v[i]>=0 && v[i]<=limits[i]))return false;
            if(!last)record.remove_prefix(field.size()+1);
        }
        recent=v[0];energy=v[1];stored=v[2];fitness=v[3];fatigue=v[4];burned=v[5];cold=v[6];
        return true;
    }
#ifdef _WIN32
    bool Save(const std::wstring& file)const{
        if(file.empty())return false;
        const auto value=Encode();
        const std::wstring wide(value.begin(),value.end());
        return WritePrivateProfileStringW(L"Fitness",L"State",wide.c_str(),file.c_str())!=0;
    }
    bool Load(const std::wstring& file){
        if(file.empty())return false;
        wchar_t text[256]{};
        const auto count=GetPrivateProfileStringW(L"Fitness",L"State",L"",text,256,file.c_str());
        if(!count || count>=255)return false;
        std::string value;
        for(unsigned i=0;i<count;++i){
            if(text[i]>127)return false;
            value+=char(text[i]);
        }
        return Decode(value);
    }
#endif
};
}
