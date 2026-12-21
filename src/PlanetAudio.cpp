#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#pragma comment(lib,"winmm.lib")
#endif
#include "PlanetAudio.h"
#include "Disco.h"
#include "PlanetWeather.h"
#include "PickupItems.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <mutex>
#include <optional>
#include <span>
#include <thread>

namespace PlanetAudio {
Effect PickupEffect(int model){
    using K=PickupMesh::Kind;
    if(!PickupMesh::IsItem(model))return Effect::Impact;
    switch(K(model-PickupMesh::first)){
    case K::Pulse:return Effect::Pulse;
    case K::Arc:return Effect::Arc;
    case K::Heritage:return Effect::Heritage;
    case K::Night:return Effect::Nightfall;
    case K::Ridge:return Effect::Ridge;
    case K::Vector:return Effect::Vector;
    case K::Stunner:return Effect::Stunner;
    case K::Prism:return Effect::Prism;
    case K::Nova:return Effect::Nova;
    case K::Echo:return Effect::Echo;
    case K::Shock:return Effect::Shock;
    case K::Cling:return Effect::Cling;
    case K::Flash:return Effect::Flash;
    default:return Effect::Impact;
    }
}

Environment Sample(Terrain terrain,const PlanetWeather::State& weather,const glm::dmat3& rotation,
    const glm::dvec3& radial,float altitudeMetres,float altitudeAboveGround,float waterDepth,
    float nearWater,float daylight,const glm::vec3& listenerRight,double simulationTime,
    const glm::vec3& listenerVelocity) {
    struct Air { float density,ceiling,tone,windScale; };
    constexpr Air sound[]{
        {1.f,18500,.60f,1.f},     // Temperate
        {.26f,14500,.84f,1.1f},   // Thin air and dust
        {.81f,19000,.72f,1.f},    // Desert
        {.88f,17000,.75f,1.12f},  // Ice
        {1.15f,31000,.34f,.9f},   // Dense air
        {1.12f,69000,.32f,2.1f},  // Gas giant
        {1.07f,52000,.47f,2.3f},  // Ice giant
        {1.f,22000,.56f,1.f},     // Ocean
    };
    const auto& medium=sound[static_cast<unsigned>(terrain)];
    const auto local=glm::vec3(glm::transpose(rotation)*radial);
    const auto weatherWind=PlanetWeather::SurfaceWind(weather,local);
    const float speed=glm::length(weatherWind);
    // Wind at the microphone is airflow relative to the listener, not the
    // speed of either the atmosphere or camera in isolation.
    const auto airflow=glm::vec3(rotation*glm::dvec3(weatherWind))*medium.windScale-listenerVelocity;
    const float apparentSpeed=glm::length(airflow);
    Environment result;
    result.air=medium.density*(1.f-glm::smoothstep(medium.ceiling*.12f,medium.ceiling,altitudeAboveGround));
    if(result.air<=0)return result;
    result.wind=std::min(apparentSpeed,180.f);
    result.flight=glm::smoothstep(2.f,40.f,glm::length(listenerVelocity));
    result.windTone=medium.tone;
    result.windPan=-glm::dot(airflow,listenerRight)/std::max(1.f,apparentSpeed);
    result.surf=nearWater*(1.f-glm::smoothstep(15.f,850.f,altitudeAboveGround));
    result.waveSize=glm::clamp(.18f+speed*.022f+(terrain==Terrain::Ocean?.30f:0.f),0.f,1.f);
    result.waterDepth=waterDepth;
    result.daylight=daylight;
    const auto conditions=PlanetWeather::Conditions(weather,local,altitudeMetres,simulationTime);
    result.rain=conditions.rain;
    result.snow=conditions.snow;
    result.stormsAudible=weather.stormActivity>0;
    result.thunderTime=conditions.thunderTime;
    if(conditions.thunderTime>=0){
        result.thunderRange=glm::length(conditions.bolt);
        result.thunderPan=glm::dot(glm::vec3(rotation*glm::dvec3(conditions.bolt)),listenerRight)
            /std::max(result.thunderRange,1.f);
    }
    return result;
}

namespace {
constexpr unsigned sampleRate=48000;
constexpr size_t framesPerBuffer=960;
constexpr float pi=3.14159265358979323846f;

struct BandNoise {
    uint32_t seed;
    float slow=0,low=0,mid=0,high=0;
    float Noise(){
        seed=seed*1664525u+1013904223u;
        return static_cast<float>(seed>>8)/8388608.f-1.f;
    }
    float Advance(){
        const float noise=Noise();
        slow+=.0022f*(noise-slow);
        low+=.015f*(noise-low);
        mid+=.088f*(noise-mid);
        high+=.35f*(noise-high);
        return noise;
    }
};

struct Voice {
    BandNoise air,sea,rain;
    float eddy=0,flutter=0,windLow=0,windHigh=0;
    float drop=0,dropDecay=0,dropTone=0,dropBody=0,filtered=0;
    Voice(uint32_t windSeed,uint32_t seaSeed,uint32_t rainSeed)
        :air{windSeed},sea{seaSeed},rain{rainSeed}{}

    float Rain(float level,float gust,float pan){
        const float noise=rain.Advance();
        // A diffuse shower behind individual close drops. Larger drops hit
        // harder, decay longer and have a lower cutoff than the fine spray.
        const float intensity=level*(.81f+.24f*gust)*pan;
        if(noise>1.f-.0032f*intensity){
            const float size=.5f+.5f*rain.Noise();
            drop=std::min(1.2f,drop+.28f+.68f*size);
            dropTone=.32f-.23f*size;
            dropDecay=.990f+.008f*size;
        }
        if(drop>.00001f){
            drop*=dropDecay;
            dropBody+=dropTone*(drop*rain.high-dropBody);
        }else dropBody=0;
        return .17f*intensity*(.50f*rain.high+.56f*rain.mid)+.43f*dropBody;
    }
};

struct Breaker {
    float phase,rate,level,direction;
    float crest=0,backwash=0;
    void Advance(float waveSize,BandNoise& random){
        phase+=rate/sampleRate;
        if(phase>=1.f){
            phase-=1.f;
            rate=glm::mix(.27f,.115f,waveSize)*(1.f+.33f*random.Noise());
            level=.78f+.22f*random.Noise();
            direction=random.Noise();
        }
        // A short breaking front followed by a longer retreat across the stereo field.
        crest=level*glm::smoothstep(.08f,.21f,phase)*(1.f-glm::smoothstep(.21f,.65f,phase));
        backwash=level*glm::smoothstep(.28f,.50f,phase)*(1.f-glm::smoothstep(.50f,.96f,phase));
    }
};

struct Cue {
    Effect effect{};
    float gain=0,pan=0;
    Footing footing=Footing::Padded;
    float Priority() const {
        if(effect==Effect::Walk || effect==Effect::Run)return .4f*gain;
        return gain*(effect==Effect::Explosion?3.f:1.f);
    }
};

// The same noise source and slight pitch variation drive each voice, but
// its attack, resonances and delayed reflections belong to the model.
float PickupSample(Effect effect,float t,const BandNoise& noise){
    const auto tone=[](float cycles){return std::sin(2*pi*cycles);};
    const auto decay=[t](float rate){return std::exp(-rate*t);};
    const auto tap=[&](float delay,float hz,float rate){
        const float u=t-delay;
        if(u<=0)return 0.f;
        return glm::smoothstep(0.f,.001f,u)*std::exp(-rate*u)*(.65f*tone(hz*u)+noise.high);
    };
    const float edge=noise.high-noise.mid;
    const float body=1.6f*noise.mid+2.f*noise.low;
    switch(effect){
    case Effect::Heritage:
        // Sharp dry pop, a short wooden resonance and a bright tick.
        return decay(94)*(1.55f*edge+.58f*body)+decay(32)*(.33f*tone(147*t)+.54f*body)+
               .24f*tap(.039f,1730,98);
    case Effect::Nightfall:
        // A dark, rounded knock with a soft second beat.
        return decay(52)*(.48f*edge+.74f*body)+decay(20)*(.41f*tone(81*t)+1.65f*noise.low)+
               .35f*tap(.064f,270,62);
    case Effect::Ridge:
        // Broad crack into a long, low, open-air reflection.
        return decay(58)*(1.3f*edge+.71f*body)+decay(13)*(.23f*tone(102*t)+.52f*body)+
               .49f*tap(.101f,129,27)+.18f*tap(.183f,94,18);
    case Effect::Vector:
        // A tight, treble-heavy staccato rattle.
        return decay(115)*(1.7f*edge+.47f*body)+decay(49)*(.28f*tone(224*t)+.19f*tone(473*t))+
               .48f*tap(.016f,876,121)+.19f*tap(.046f,1240,96);
    case Effect::Arc:
        return decay(11)*(.25f*tone(310*t+2550*t*t)+.14f*tone(620*t+4990*t*t)+.34f*edge);
    case Effect::Stunner:
        return decay(12)*(.65f+.35f*tone(52*t))*(.8f*edge+.21f*tone(137*t)+.19f*tone(548*t));
    case Effect::Prism:
        // Three ascending glass notes.
        return .23f*decay(10)*(tone(740*t)+.45f*tone(1479*t))+
               .29f*tap(.032f,1110,13)+.22f*tap(.069f,1665,12);
    case Effect::Nova:
        return .4f*decay(8)*tone(54*t+4*(1-decay(39)))+.77f*decay(14)*body+.19f*tap(.15f,88,10);
    case Effect::Echo:
        return .3f*decay(37)*tone(574*t-815*t*t)+.29f*tap(.094f,430,31)+.18f*tap(.188f,326,28);
    case Effect::Shock:
        return decay(14)*(.8f*edge+.5f*body+.26f*tone(68*t))+.24f*tap(.047f,166,43);
    case Effect::Cling:
        return decay(24)*(.31f*tone(235*t+3*(1-decay(74)))+.22f*noise.mid)+
               .31f*tap(.082f,880,37)+.17f*tap(.137f,1320,43);
    case Effect::Flash:
        return .97f*decay(16)*noise.high+.13f*decay(7)*tone(1046*t)+.11f*decay(9)*tone(1568*t);
    default:return 0;
    }
}

struct OneShot {
    Cue cue;
    BandNoise noise{};
    unsigned frame=0,length=0;
    float pitch=1;
    glm::vec2 stereo{};

    bool Active()const{return frame<length;}
    float Priority()const{return Active()?cue.Priority()*float(length-frame)/float(length):0.f;}
    void Start(Cue next,uint32_t seed){
        cue=next;
        frame=0;
        switch(next.effect){
        case Effect::Explosion:length=sampleRate*2;break;
        case Effect::Walk:case Effect::Run:case Effect::Impact:
        case Effect::Heritage:case Effect::Vector:case Effect::Stunner:length=sampleRate/4;break;
        case Effect::Nova:case Effect::Flash:case Effect::Prism:length=sampleRate*3/5;break;
        default:length=sampleRate*2/5;break;
        }
        noise={seed};
        pitch=1.f+.055f*noise.Noise();
        const float angle=(next.pan+1.f)*(.25f*pi);
        stereo=next.gain*glm::vec2(std::cos(angle),std::sin(angle));
    }
    glm::vec2 Next(){
        const float age=float(frame++)/sampleRate;
        const float t=age*pitch;
        const float envelope=glm::smoothstep(0.f,.0015f,age)*
            glm::smoothstep(0.f,.028f,float(length-frame)/sampleRate);
        noise.Advance();
        float value;
        if(cue.effect==Effect::Pulse){
            // Swept oscillator with a quickly fading FM shimmer.
            const float sweep=std::exp(-23.f*t);
            const float phase=2*pi*(163.f*t+45.f*(1.f-sweep));
            const float shimmer=1.65f*sweep*std::sin(2*pi*294.f*t);
            value=std::exp(-13.f*t)*(.31f*std::sin(phase+shimmer)+
                .075f*std::sin(phase*1.998f)+.18f*sweep*noise.high);
        }else if(cue.effect==Effect::Impact){
            // A short knock and a pair of inharmonic ringing partials.
            value=std::exp(-57.f*t)*(.60f*noise.high+.24f*std::sin(2*pi*156.f*t))+
                std::exp(-21.f*t)*(.14f*std::sin(2*pi*803.f*t)+.085f*std::sin(2*pi*1313.f*t));
        }else if(cue.effect==Effect::Walk || cue.effect==Effect::Run){
            // A padded heel strike, then the sole flexes and scuffs. Running
            // loads the boot harder and rolls onto the toe more quickly.
            const bool run=cue.effect==Effect::Run;
            const float toe=t-(run?.039f:.075f);
            const float roll=glm::smoothstep(-.010f,.005f,toe)*std::exp(-21.f*std::max(0.f,toe));
            const float thud=std::exp(-34.f*t);
            const float phase=2*pi*((run?62.f:77.f)*t+.75f*(1.f-std::exp(-66.f*t)));
            const float pad=.145f*std::sin(phase)+.90f*(noise.low-noise.slow)+.28f*noise.mid;
            const float sole=.22f*(noise.high-noise.mid)+.24f*noise.mid;
            const float scuff=(.38f*thud+roll)*sole;
            const float strike=thud*pad;
            switch(cue.footing){
            case Footing::Metal:
                value=strike+.55f*scuff+std::exp(-19.f*t)*(.10f*std::sin(2*pi*331*t)+.048f*std::sin(2*pi*789*t))+
                    .32f*std::exp(-90.f*t)*noise.high;
                break;
            case Footing::Stone:
                value=1.1f*strike+.4f*scuff+std::exp(-65.f*t)*(.37f*noise.high+.13f*std::sin(2*pi*211*t));
                break;
            case Footing::Gravel:
                value=strike+scuff+(.25f*thud+.35f*roll)*noise.high*std::abs(std::sin(2*pi*87*t));
                break;
            case Footing::Sand:
                value=.55f*strike+.32f*scuff+.39f*noise.mid*std::exp(-12.f*t);
                break;
            case Footing::Ice:
                value=.8f*strike+.6f*scuff+thud*(.26f*noise.high+.12f*std::sin(2*pi*1710*t))+
                    roll*.072f*std::sin(2*pi*(670*t+1490*t*t));
                break;
            case Footing::Grass:
                value=.72f*strike+.37f*scuff+(.18f*roll+.08f*thud)*(noise.high-noise.low);
                break;
            case Footing::Water:
                value=.55f*strike+.44f*noise.mid*std::exp(-14.f*t)+
                    roll*(.27f*noise.high+.105f*std::sin(2*pi*(215*t+1900*t*t)));
                break;
            default:value=strike+scuff;break;
            }
            value*=run?1.4f:.92f;
        }else if(cue.effect==Effect::Explosion){
            // Initial rupture, descending bass and a second swell of debris.
            const float phase=2*pi*(43.f*t+5.4f*(1.f-std::exp(-21.f*t)));
            const float swell=std::exp(-1.85f*t)+.44f*std::exp(-9.f*std::abs(t-.32f));
            value=.56f*std::exp(-24.f*t)*noise.high+
                .36f*std::exp(-4.3f*t)*std::sin(phase)+
                swell*(4.3f*noise.slow+1.7f*noise.low+.48f*noise.mid);
        }else value=PickupSample(cue.effect,t,noise);
        return stereo*(envelope*value);
    }
};

// Continuous suit-borne vibration and stereo airflow. Keep the phase alive
// across input changes so holding a direction never retriggers a short cue.
struct Backpack {
    BandNoise motor{267049},left{927011},right{570239};
    float level=0,phase=0,seal=0,breath=0;
    glm::vec2 Next(float thrust,bool helmet){
        level+=(thrust>level?.0013f:.00055f)*(thrust-level);
        motor.Advance();
        left.Advance();
        right.Advance();
        phase+=2*pi*(49.f+43.f*level+8.f*motor.slow)/sampleRate;
        if(phase>=2*pi)phase-=2*pi;
        const float hum=.027f*std::sin(phase)+.016f*std::sin(3*phase)+.008f*std::sin(5*phase);
        const float body=hum+.46f*motor.low+.16f*motor.mid;
        const auto jet=[](const BandNoise& n){return .16f*n.mid+.083f*(n.high-n.mid);};
        // Quiet regulator and breathing conducted through the helmet. The
        // seal fades independently, so coasting does not cut the suit mix.
        seal+=.00045f*(float(helmet)-seal);
        breath+=(.23f+.09f*level)*2*pi/sampleRate;
        if(breath>=2*pi)breath-=2*pi;
        const float inhale=std::sin(breath);
        const float air=seal*(.003f*std::sin(3*phase)+.022f*motor.low+
            (.009f+.048f*inhale*inhale)*(motor.mid-.7f*motor.low));
        return glm::vec2(air)+level*glm::vec2(body+jet(left),body+jet(right));
    }
};

// Sixteen bars per record. The masks count eighth notes from the
// downbeat. Changing key, rhythm and envelope together gives each
// selection its own bass line, drum pattern and lead instrument.
struct Club {
    struct Score {
        float root;
        unsigned kick,bass,lead;
        int changes[8],notes[8];
        float chime,decay;
    };
    static constexpr Score scores[]={
        {55.f,0x55,0xaa,0xb6,{0,0,-4,-4,-2,-2,-5,-2},{12,7,3,7,10,7,15,10},.47f,8.f},
        {49.f,0x29,0x65,0xd3,{0,3,5,0,0,3,7,5},{7,12,10,3,0,15,7,12},1.56f,13.f},
        {65.406f,0x59,0x96,0xad,{0,-2,-5,-5,-4,-2,3,0},{0,7,10,15,7,3,12,7},.21f,4.5f},
        {46.249f,0x65,0xdb,0x7a,{0,0,7,5,3,3,5,7},{15,12,10,0,7,3,10,7},2.2f,16.f}
    };
    BandNoise percussion{836787};
    double seconds=0,beatLength=1,step=0;
    float gain=0,target=0,report=-1;
    int track=0,event=-1;
    float bass=0,lead=0,third=0,fifth=0;
    glm::vec2 last{},release{};

    bool Begin(const Environment& env){
        const int id=env.clubTrack;
        const bool valid=id>=1 && id<=4 && std::isfinite(env.clubSeconds) && env.clubSeconds>=0;
        target=valid && std::isfinite(env.clubGain)?glm::clamp(env.clubGain,0.f,1.f):0.f;
        if(target==0 && gain==0 && release==glm::vec2(0)){
            track=0;
            return false;
        }
        step=1./sampleRate;
        if(target==0)return true;
        // The callback may render multiple buffers per frame. Never
        // restart a note on a repeated position. Follow small timing
        // errors gradually, reserving a short crossfade for a seek.
        if(id!=track || report!=env.clubSeconds){
            const double error=env.clubSeconds-seconds;
            if(id!=track || std::abs(error)>.20){
                release=last;
                track=id;
                gain=0;
                event=-1;
                seconds=env.clubSeconds;
                beatLength=60./Disco::Bpm(id);
            }else step*=1.+glm::clamp(.12*error,-.004,.004);
            report=env.clubSeconds;
        }
        return true;
    }

    glm::vec2 Next(){
        release*=.996f;
        if(glm::dot(release,release)<1.e-10f)release={};
        const double beats=seconds/beatLength;
        seconds+=step;
        if(beats>=64. || !track){gain=0;return last=release;}
        gain+=.0015f*(target-gain);
        if(gain<.00001f && target==0){gain=0;return last=release;}
        const auto& song=scores[track-1];
        const int tick=int(beats*2.),bar=tick/8,index=tick%8;
        const unsigned pulse=1u<<index;
        const float half=float(beatLength*.5),t=float((beats*2.-tick)*beatLength*.5);
        const float barTime=half*index+t;
        if(event!=tick){
            event=tick;
            const int shift=song.changes[bar%8];
            const float root=song.root*std::exp2(shift/12.f);
            bass=2*pi*root;
            third=4.f*bass*std::exp2((shift==-4 || shift==-2 || shift==3?4.f:3.f)/12.f);
            fifth=4.f*bass*std::exp2(7.f/12.f);
            lead=4.f*bass*std::exp2(song.notes[(index+(bar>=8?3:0))%8]/12.f);
        }
        const float attack=glm::smoothstep(0.f,.003f,t);
        const float hit=attack*glm::smoothstep(0.f,.033f,half-t);
        const float pad=glm::smoothstep(0.f,.082f,barTime)*glm::smoothstep(0.f,.123f,8*half-barTime);
        const float white=percussion.Advance();
        const float hiss=white-percussion.high;
        const bool fill=(bar%4==3 && index>=6);
        const bool drop=(bar==7 || bar==15);
        float centre=0;
        if((song.kick & pulse) && (!drop || index<4)){
            const float sweep=2*pi*(48.f*t+2.6f*(1-std::exp(-58.f*t)));
            centre+=.257f*std::exp(-16.f*t)*std::sin(sweep)+.066f*hiss*std::exp(-112.f*t);
        }
        if(index==2 || index==6 || fill){
            centre+=std::exp(-23.f*t)*(.30f*(percussion.high-percussion.low)+.072f*std::sin(2*pi*202*t));
        }
        const bool offbeat=index%2!=0;
        centre+=hiss*(offbeat?.091f:.047f)*std::exp(-(offbeat?39.f:88.f)*t);
        if(fill && t>half*.5f)centre+=.099f*hiss*std::exp(-68.f*(t-half*.5f));
        if((song.bass & pulse) && !drop){
            const float phase=bass*t*(fill?2.f:1.f);
            centre+=.158f*std::exp(-5.f*t)*(std::sin(phase)+.38f*std::sin(2*phase)+.14f*std::sin(3*phase));
        }
        glm::vec2 bus(centre);
        if((song.lead & pulse) && bar!=0){
            const float tail=std::exp(-song.decay*t);
            const float phase=lead*t*(drop?2.f:1.f);
            const float note=.090f*tail*std::sin(phase+song.chime*tail*std::sin(2*phase));
            bus+=note*(offbeat?glm::vec2(.61f,1):glm::vec2(1,.61f));
        }
        const float swell=(drop?.047f:.032f)*pad;
        const float root=std::sin(4*bass*barTime);
        const glm::vec2 chord(root+std::sin(third*barTime),root+std::sin(fifth*barTime));
        return last=release+gain*(bus*hit+chord*swell);
    }
};

struct Mixer {
    std::array<Voice,2> voices{{{370271,2801927,173831},{1725103,110503,941707}}};
    BandNoise weatherNoise{617103},seaNoise{29731};
    Environment current;
    float windGain=0,surfGain=0,rainGain=0,lifeGain=0,submerged=0;
    float gustNoise=0,transmission=1;
    std::array<Breaker,2> surfSets{{{.12f,.14f,.88f,-.56f},{.55f,.21f,.73f,.45f}}};
    float chirpClock=3.1f,chirpAge=1.f,chirpPhase=0,chirpPitch=1900,chirpPan=0;
    float thunderAge=8,thunderGain=0,thunderPan=0,thunderDistance=0,thunderEcho=.56f;
    std::array<OneShot,12> effects{};
    Backpack pack;
    Club club;
    uint32_t effectSeed=912743;

    void Play(Cue cue){
        // Prefer free voices, then quiet tails. Preserve a nearby explosion
        // when many distant cues arrive in the same network update.
        auto voice=std::min_element(effects.begin(),effects.end(),
            [](const auto& a,const auto& b){return a.Priority()<b.Priority();});
        if(voice->Priority()>cue.Priority())return;
        effectSeed=effectSeed*1664525u+1013904223u;
        voice->Start(cue,effectSeed);
    }

    void Thunder(float range,float pan){
        thunderAge=0;
        thunderDistance=glm::smoothstep(350.f,6500.f,range);
        thunderGain=glm::mix(.36f,.14f,thunderDistance);
        thunderPan=pan;
        thunderEcho=.64f+.26f*weatherNoise.Noise();
    }

    void Render(const Environment& target,std::span<int16_t> samples){
        // Soften the rush from camera motion while retaining the local wind at rest.
        const float wind=target.air*glm::smoothstep(0.f,48.f,target.wind)*(1.f-.46f*target.flight);
        const float surf=target.surf*(.27f+.73f*target.waveSize);
        const float rain=target.rain*target.air*(.40f+.60f*target.rain);
        const float life=target.wildlife*(1.f-target.rain)*(.28f+.72f*target.daylight);
        const float immersion=glm::smoothstep(0.f,1.25f,target.waterDepth);
        const bool fadeThunder=!target.stormsAudible || target.air<=0;
        const bool cues=std::any_of(effects.begin(),effects.end(),[](const auto& v){return v.Active();});
        const float thrust=target.packThrust>0?std::min(1.f,target.packThrust):0.f;
        const bool propelling=thrust>0 || pack.level>.0001f || target.helmet || pack.seal>.0001f;
        const bool music=club.Begin(target);
        if(!cues && !propelling && !music && wind+surf+rain+life+immersion<.0001f && windGain+surfGain+rainGain+lifeGain+submerged<.0001f && thunderAge>=6){
            current={};
            std::fill(samples.begin(),samples.end(),0);
            return;
        }
        const float attenuation=std::exp(-std::max(0.f,target.waterDepth)*.018f);
        const bool wet=surf+surfGain+immersion+submerged>.0001f;
        const bool raining=rain+rainGain>.0001f;
        if(!raining)for(auto& voice:voices)voice.drop=voice.dropBody=0;
        constexpr float dt=1.f/sampleRate;
        const float seconds=dt*float(samples.size()/2);
        const float toneSpeed=glm::mix(target.wind,32.f*std::tanh(target.wind/32.f),target.flight);
        current.wind=glm::mix(current.wind,toneSpeed,1.f-std::exp(-seconds/.24f));
        // Eddy size divided by apparent wind speed gives the crossing time.
        // Normalize each filter's variance so the crossing rate changes the
        // character of the gust and the separate speed curve sets its level.
        const auto coefficient=[&](float length){
            return 1.f-std::exp(-2.f*pi*dt*(.22f+current.wind/length));
        };
        const float gustRate=coefficient(44.f),eddyRate=coefficient(7.f),flutterRate=coefficient(1.1f);
        const float gustGain=std::sqrt(2.f/gustRate),eddyGain=std::sqrt(2.f/eddyRate),
            flutterGain=std::sqrt(2.f/flutterRate);
        const float windLowRate=coefficient(.09f),windHighRate=coefficient(.023f);
        const float lowGain=std::sqrt(2.f/windLowRate),highGain=std::sqrt(2.f/windHighRate);
        const float buffeting=glm::smoothstep(3.f,32.f,current.wind);
        for(size_t i=0;i<samples.size();i+=2){
            constexpr float response=.00020f;
            const float windResponse=wind>windGain?.000082f:.00012f;
            windGain+=windResponse*(wind-windGain);
            surfGain+=response*(surf-surfGain);
            rainGain+=response*(rain-rainGain);
            lifeGain+=response*.4f*(life-lifeGain);
            submerged+=response*(immersion-submerged);
            transmission+=response*(attenuation-transmission);
            current.daylight+=response*(target.daylight-current.daylight);
            current.snow+=response*(target.snow-current.snow);
            current.flight+=.00009f*(target.flight-current.flight);
            current.windPan+=.00011f*(target.windPan-current.windPan);
            current.windTone+=response*(target.windTone-current.windTone);
            const float shared=weatherNoise.Advance();
            gustNoise+=gustRate*(shared-gustNoise);
            const float gust=glm::clamp(.82f+gustNoise*gustGain*.31f,.24f,1.55f);
            float crest=0,spread=0,backwash=0;
            if(wet){
                seaNoise.Advance();
                for(auto& wave:surfSets){
                    wave.Advance(target.waveSize,seaNoise);
                    crest+=wave.crest;
                    spread+=wave.crest*wave.direction*(.68f-1.9f*wave.phase);
                    backwash+=wave.backwash;
                }
            }
            float birds=0;
            chirpClock-=dt;
            if(chirpClock<=0){
                const float varied=.5f+.5f*weatherNoise.Noise();
                chirpClock=3.5f+varied*10.f;
                chirpAge=0;
                chirpPhase=0;
                chirpPitch=1460.f+varied*1730.f;
                chirpPan=weatherNoise.Noise()*.7f;
            }
            if(chirpAge<.58f){
                const float syllable=chirpAge-std::floor(chirpAge/.192f)*.192f;
                const float shape=glm::smoothstep(.007f,.035f,syllable)*(1.f-glm::smoothstep(.063f,.112f,syllable));
                const float pitch=chirpPitch*(.75f+2.f*syllable-.35f*chirpAge);
                chirpPhase+=2.f*pi*dt*pitch;
                if(chirpPhase>2.f*pi)chirpPhase-=2.f*pi;
                birds=.027f*lifeGain*current.daylight*shape*(std::sin(chirpPhase)+.16f*std::sin(chirpPhase*2.f));
                chirpAge+=dt;
            }
            float thunder=0,crack=0;
            if(thunderAge<6.f){
                const float t=thunderAge;
                const float attack=glm::smoothstep(0.f,glm::mix(.035f,.19f,thunderDistance),t);
                const float tail=(1.f-glm::smoothstep(4.4f,6.f,t));
                const float rolls=.72f*std::exp(-t*1.22f)+.42f*std::exp(-std::abs(t-thunderEcho)*3.7f)
                    +.31f*std::exp(-std::abs(t-thunderEcho*2.8f)*2.4f);
                thunder=thunderGain*attack*tail*rolls*(6.7f*weatherNoise.slow+2.6f*weatherNoise.low);
                crack=thunderGain*(1.f-thunderDistance)*.60f*std::exp(-t*26.f)*weatherNoise.high;
                thunderAge+=dt;
                if(fadeThunder){
                    thunderGain*=.9993f;
                    if(thunderGain<.0001f)thunderAge=8;
                }
            }
            glm::vec2 fx(0);
            if(propelling)fx=pack.Next(thrust,target.helmet);
            if(music)fx+=club.Next();
            if(cues)for(auto& voice:effects)if(voice.Active())fx+=voice.Next();
            if(cues || propelling || music){
                // Soft-limit overlapping cues before adding them to the ambience.
                fx*=glm::inversesqrt(1.f+1.6f*fx*fx)*glm::mix(1.f,.35f*transmission,submerged);
            }
            for(size_t channel=0;channel<2;++channel){
                auto& voice=voices[channel];
                const float side=channel==0?-1.f:1.f;
                const float noise=voice.air.Advance();
                voice.eddy+=eddyRate*(noise-voice.eddy);
                voice.flutter+=flutterRate*(noise-voice.flutter);
                voice.windLow+=windLowRate*(noise-voice.windLow);
                voice.windHigh+=windHighRate*(noise-voice.windHigh);
                const float turbulence=glm::clamp(gust+.23f*eddyGain*voice.eddy
                    +.18f*buffeting*flutterGain*voice.flutter,.14f,1.8f);
                const float windTexture=.39f*voice.windLow*lowGain
                    +(.16f+.19f*current.windTone)*(1.f-.62f*current.snow)*
                        (voice.windHigh*highGain-voice.windLow*lowGain*.53f)
                    +.16f*buffeting*voice.air.low;
                const float gustLevel=glm::mix(turbulence,.82f,.48f*current.flight);
                const float airSound=.22f*windGain*windTexture*gustLevel*
                    (1.f+(.42f-.22f*current.flight)*side*current.windPan);
                float ocean=0,wash=0;
                if(wet){
                    voice.sea.Advance();
                    const float foam=(.24f*voice.sea.high+.76f*voice.sea.mid)*(crest+side*spread);
                    const float rumble=(voice.sea.low+.92f*seaNoise.slow)*(.62f+1.1f*crest);
                    ocean=.17f*surfGain*(rumble+foam+backwash*(.37f*voice.sea.mid+.15f*voice.sea.high));
                    wash=submerged*.14f*(voice.sea.low+2.5f*voice.sea.slow)
                        *(.14f+surfGain*.39f+crest*.23f)*(.4f+.6f*transmission);
                }
                const float rainSound=raining?voice.Rain(rainGain,gust,1.f+.22f*side*buffeting*current.windPan):0.f;
                const float landLife=.029f*lifeGain*(1.f-current.daylight)*voice.air.high*(.37f+.63f*gust)
                    +birds*(1.f+.42f*side*chirpPan);
                const float lightning=(thunder+crack)*(1.f+.56f*side*thunderPan);
                const float sound=(airSound+ocean+rainSound+landLife+lightning)*glm::mix(1.f,.31f*transmission,submerged)+wash;
                voice.filtered+=glm::mix(.82f,.009f+.01f*transmission,submerged)*(sound-voice.filtered);
                samples[i+channel]=static_cast<int16_t>(glm::clamp(voice.filtered+fx[int(channel)],-.94f,.94f)*32767);
            }
        }
    }
};
}

struct Player::Output {
    std::mutex mutex;
    Environment target;
    std::optional<std::pair<float,float>> thunder;
    std::array<Cue,24> pending{};
    size_t pendingCount=0;
    bool muted=false,clearEffects=false;
    std::atomic<unsigned> played=0;
    std::jthread worker;

    Output():worker([this](std::stop_token stop){Play(stop);}){}

    void Play(std::stop_token stop){
#ifdef _WIN32
        const HANDLE ready=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        if(!ready)return;
        HWAVEOUT device=nullptr;
        const WAVEFORMATEX format{WAVE_FORMAT_PCM,2,sampleRate,sampleRate*4,4,16,0};
        if(waveOutOpen(&device,WAVE_MAPPER,&format,reinterpret_cast<DWORD_PTR>(ready),0,CALLBACK_EVENT)!=MMSYSERR_NOERROR){
            CloseHandle(ready);
            return;
        }
        struct Buffer {
            std::array<int16_t,framesPerBuffer*2> samples{};
            WAVEHDR header{};
            bool prepared=false,queued=false;
        };
        std::array<Buffer,4> buffers;
        bool healthy=true;
        for(auto& buffer:buffers){
            buffer.header.lpData=reinterpret_cast<char*>(buffer.samples.data());
            buffer.header.dwBufferLength=static_cast<DWORD>(sizeof(buffer.samples));
            buffer.prepared=waveOutPrepareHeader(device,&buffer.header,sizeof(WAVEHDR))==MMSYSERR_NOERROR;
            healthy=healthy && buffer.prepared;
        }
        Mixer mixer;
        while(healthy && !stop.stop_requested()){
            for(auto& buffer:buffers){
                if(buffer.queued && !(buffer.header.dwFlags&WHDR_DONE))continue;
                if(buffer.queued)++played;
                Environment environment;
                {
                    const std::scoped_lock lock(mutex);
                    environment=target;
                    if(thunder)mixer.Thunder(thunder->first,thunder->second);
                    thunder.reset();
                    if(clearEffects){mixer.effects={};mixer.pack={};clearEffects=false;}
                    for(size_t i=0;i<pendingCount;++i)mixer.Play(pending[i]);
                    pendingCount=0;
                }
                mixer.Render(environment,buffer.samples);
                buffer.queued=waveOutWrite(device,&buffer.header,sizeof(WAVEHDR))==MMSYSERR_NOERROR;
                if(!buffer.queued){healthy=false;break;}
            }
            if(healthy)WaitForSingleObject(ready,30);
        }
        waveOutReset(device);
        for(auto& buffer:buffers)if(buffer.prepared)waveOutUnprepareHeader(device,&buffer.header,sizeof(WAVEHDR));
        waveOutClose(device);
        CloseHandle(ready);
#endif
    }
};

Player::Player()=default;
Player::~Player()=default;
void Player::Start(){if(!output)output=std::make_unique<Output>();}
void Player::Stop(){output.reset();}
void Player::Set(const Environment& environment,bool strike){
    if(!output)return;
    const std::scoped_lock lock(output->mutex);
    output->target=environment;
    if(output->muted){output->target.packThrust=output->target.clubGain=0;output->target.helmet=false;}
    if(!environment.stormsAudible || environment.air<=0)output->thunder.reset();
    else if(strike)output->thunder=std::pair{environment.thunderRange,environment.thunderPan};
}
void Player::Play(Effect effect,float gain,float pan,Footing footing){
    if(!output || !std::isfinite(gain) || gain<=0 || !std::isfinite(pan))return;
    const Cue next{effect,std::min(gain,1.f),glm::clamp(pan,-1.f,1.f),footing};
    const std::scoped_lock lock(output->mutex);
    if(output->muted)return;
    auto& queue=output->pending;
    if(output->pendingCount<queue.size())queue[output->pendingCount++]=next;
    else{
        auto quiet=std::min_element(queue.begin(),queue.end(),
            [](const auto& a,const auto& b){return a.Priority()<b.Priority();});
        if(quiet->Priority()<next.Priority())*quiet=next;
    }
}
void Player::MuteEffects(bool muted){
    if(!output)return;
    const std::scoped_lock lock(output->mutex);
    output->muted=muted;
    if(muted){
        output->target.packThrust=0;
        output->target.clubGain=0;
        output->target.helmet=false;
        output->pendingCount=0;
        output->clearEffects=true;
    }
}
bool Player::CheckOutput(){
    Start();
    for(int retry=0;retry<50 && output->played==0;++retry)
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    const bool completed=output->played>0;
    Stop();
    return completed;
}

// Hold random variation constant. A shared waveform, even at a different
// gain, will have unit correlation and fail the per-model check.
static bool CheckPickupAudio(){
    using K=PickupMesh::Kind;
    constexpr std::array models{K::Pulse,K::Arc,K::Heritage,K::Night,K::Ridge,K::Vector,K::Stunner,
                                K::Prism,K::Nova,K::Echo,K::Shock,K::Cling,K::Flash};
    constexpr auto n=models.size();
    std::array<OneShot,n> voices{};
    std::array<std::array<double,n>,n> product{};
    for(size_t i=0;i<n;++i){
        const auto effect=PickupEffect(PickupMesh::Id(models[i]));
        if(effect==Effect::Impact)return false;
        voices[i].Start({effect,1,-1},91857);
    }
    for(unsigned frame=0;frame<sampleRate;++frame){
        std::array<float,n> samples{};
        for(size_t i=0;i<n;++i){
            auto& voice=voices[i];
            if(!voice.Active())continue;
            const auto s=voice.Next();
            if(!std::isfinite(s.x) || s.y!=0 || (!voice.Active() && s.x!=0))return false;
            samples[i]=s.x;
            for(size_t j=0;j<=i;++j)product[i][j]+=s.x*samples[j];
        }
    }
    double peakCorrelation=0;
    for(size_t i=0;i<n;++i){
        if(voices[i].Active() || product[i][i]<1.)return false;
        for(size_t j=0;j<i;++j)
            peakCorrelation=std::max(peakCorrelation,std::abs(product[i][j])/std::sqrt(product[i][i]*product[j][j]));
    }
    std::cout<<"Pickup cues="<<n<<" maximum waveform correlation="<<peakCorrelation<<'\n';
    return peakCorrelation<.95;
}

static bool CheckClubAudio(){
    std::array<int16_t,framesPerBuffer*2> pcm{};
    const auto silent=[&](){return std::all_of(pcm.begin(),pcm.end(),[](auto v){return v==0;});};
    std::array<double,4> signatures{};
    for(int id=1;id<=4;++id){
        Mixer room;
        Environment env;
        env.clubTrack=id;
        env.clubGain=1;
        env.clubSeconds=8*60.f/Disco::Bpm(id);
        double power=0,stereo=0;
        int peak=0;
        // Stalled visual updates must not loop a single audio buffer.
        for(int block=0;block<40;++block){
            room.Render(env,pcm);
            for(size_t i=0;i<pcm.size();i+=2){
                const double l=pcm[i],r=pcm[i+1];
                power+=l*l+r*r;
                stereo+=(l-r)*(l-r);
                peak=std::max({peak,std::abs(int(pcm[i])),std::abs(int(pcm[i+1]))});
            }
        }
        const double rms=std::sqrt(power/(40*pcm.size()));
        std::cout<<Disco::names[id]<<" RMS="<<rms<<" peak="<<peak<<'\n';
        if(rms<350 || stereo<.001*power || peak>=30000 || std::abs(room.club.seconds-env.clubSeconds-.8)>.001)
            return false;
        signatures[id-1]=power;
        for(int j=0;j<id-1;++j)if(signatures[j]==power)return false;
        env.clubTrack=0;
        room.Render(env,pcm);
        if(silent())return false;
        for(int i=0;i<12;++i)room.Render(env,pcm);
        if(!silent())return false;
        env.clubTrack=id;
        env.clubSeconds=Disco::Duration(id)-.035f;
        room.Render(env,pcm);
        if(silent())return false;
        room.Render(env,pcm);
        room.Render(env,pcm);
        if(!silent())return false;
    }
    return true;
}

bool RunChecks(){
    const auto measure=[](const Environment& environment,float strikeRange=0.f){
        Mixer mixer;
        std::array<int16_t,framesPerBuffer*2> frame{};
        double power=0;
        unsigned peak=0;
        if(strikeRange>0)mixer.Thunder(strikeRange,.4f);
        for(int block=0;block<100;++block){
            mixer.Render(environment,frame);
            for(const auto value:frame){
                const auto level=static_cast<unsigned>(std::abs(int(value)));
                peak=std::max(peak,level);
                power+=static_cast<double>(value)*value;
            }
        }
        return std::pair{std::sqrt(power/(100*frame.size())),peak};
    };
    const auto weather=PlanetWeather::Make(PlanetWeather::Miller(),0);
    const auto local=Sample(Terrain::Ocean,weather,glm::dmat3(1),{1,0,0},0,0,0,1,1,{0,0,1},0);
    const auto high=Sample(Terrain::Ocean,weather,glm::dmat3(1),{1,0,0},120000,120000,0,1,1,{0,0,1},0);
    auto gale=local;gale.wind=45;
    auto rain=local;rain.rain=1;
    auto dive=gale;dive.waterDepth=25;
    const auto silence=measure({}),calm=measure(local),wind=measure(gale),storm=measure(rain),water=measure(dive);
    auto quiet=local;quiet.wind=quiet.surf=quiet.rain=0;
    const auto nearby=measure(quiet,1800),distant=measure(quiet,6300);
    const auto prevailing=PlanetWeather::SurfaceWind(weather,{1,0,0});
    const auto right=glm::normalize(prevailing);
    const auto withWind=Sample(Terrain::Ocean,weather,glm::dmat3(1),{1,0,0},0,0,0,1,1,right,0,prevailing);
    const auto againstWind=Sample(Terrain::Ocean,weather,glm::dmat3(1),{1,0,0},0,0,0,1,1,right,0,-prevailing);
    const auto overtake=Sample(Terrain::Ocean,weather,glm::dmat3(1),{1,0,0},0,0,0,1,1,right,0,prevailing*2.f);
    auto flight=Sample(Terrain::Ocean,weather,glm::dmat3(1),{1,0,0},0,0,0,0,1,right,0,-right*180.f);
    flight.rain=flight.snow=0; // Measure only the wind channel in the same airflow.
    auto unshielded=flight;unshielded.flight=0;
    const auto moving=measure(flight),raw=measure(unshielded);
    auto deep=dive;deep.waterDepth=350;
    auto drizzle=quiet;drizzle.rain=.25f;
    auto downpour=drizzle;downpour.rain=1;
    const auto abyss=measure(deep),lightRain=measure(drizzle),heavyRain=measure(downpour);
    // Isolate the surf so wind and rain cannot hide a flat or silent shore.
    auto shore=quiet;shore.surf=1;shore.waveSize=.8f;
    Mixer shoreline;
    std::array<int16_t,framesPerBuffer*2> pcm{};
    double minPower=1e12,maxPower=0;
    for(unsigned block=0;block<400;++block){
        shoreline.Render(shore,pcm);
        if(block<30)continue;
        double power=0;
        for(auto value:pcm)power+=double(value)*value;
        minPower=std::min(minPower,power/pcm.size());
        maxPower=std::max(maxPower,power/pcm.size());
    }
    shoreline.Thunder(800,0);
    for(unsigned block=0;block<8;++block)shoreline.Render(rain,pcm);
    for(unsigned block=0;block<120;++block)shoreline.Render({},pcm);
    const bool faded=std::all_of(pcm.begin(),pcm.end(),[](auto s){return s==0;});
    std::cout<<"Surf RMS range="<<std::sqrt(minPower)<<".."<<std::sqrt(maxPower)
        <<" drizzle="<<lightRain.first<<" downpour="<<heavyRain.first
        <<" deep water="<<abyss.first<<" silent after exit="<<faded<<'\n';
    std::cout<<"Fast flight wind RMS="<<moving.first<<" unshielded="<<raw.first<<" peak="<<moving.second<<'\n';
    std::cout<<"Apparent wind m/s with airflow="<<withWind.wind<<" stationary="<<local.wind
        <<" against="<<againstWind.wind<<"; passing the airflow flips pan="<<overtake.windPan<<'\n';
    std::cout<<"Environmental PCM RMS silence="<<silence.first<<" shore="<<calm.first
        <<" wind="<<wind.first<<" rain="<<storm.first<<" submerged="<<water.first
        <<" thunder near="<<nearby.first<<" far="<<distant.first<<" peak="<<nearby.second<<'\n';
    // Check the game bus with no atmosphere, including overlapping
    // events, stereo direction and silence after the tail.
    Mixer game;
    const auto energy=[&](Cue cue){
        game.Play(cue);
        game.Render({},pcm);
        glm::dvec2 power(0);
        for(size_t i=0;i<pcm.size();i+=2){
            const glm::dvec2 pair(pcm[i],pcm[i+1]);
            power+=pair*pair;
        }
        return glm::sqrt(power/double(framesPerBuffer));
    };
    const auto pulse=energy({Effect::Pulse,1,-1});
    const auto impact=energy({Effect::Impact,1,1});
    const auto blast=energy({Effect::Explosion,1,0});
    for(int i=0;i<35;++i)game.Render({},pcm);
    const bool rumbling=std::any_of(pcm.begin(),pcm.end(),[](auto s){return std::abs(int(s))>150;});
    for(int i=0;i<70;++i)game.Render({},pcm);
    const bool finished=std::all_of(pcm.begin(),pcm.end(),[](auto s){return s==0;});
    const bool effectsOk=pulse.x>500 && pulse.y==0 && impact.x>500 && impact.y>500 &&
        blast.x>500 && blast.y>500 && rumbling && finished;
    std::cout<<"Game cues RMS pulse="<<pulse.x<<" impact="<<impact.y<<" explosion="<<blast.x
        <<" rumble="<<rumbling<<" silent after tail="<<finished<<'\n';
    const bool pickupsOk=CheckPickupAudio();
    const bool musicOk=CheckClubAudio();
    // Suit sounds must work in a vacuum and return to silence after release.
    const auto walk=energy({Effect::Walk,1,-1});
    for(int i=0;i<14;++i)game.Render({},pcm);
    const auto run=energy({Effect::Run,1,1});
    bool distinct=true;
    for(auto material:{Footing::Metal,Footing::Stone,Footing::Gravel,Footing::Sand,
                       Footing::Ice,Footing::Grass,Footing::Water}){
        OneShot step,plain;
        step.Start({Effect::Walk,1,0,material},301);
        plain.Start({Effect::Walk,1,0},301);
        double difference=0;
        while(step.Active())difference+=std::abs(step.Next().x-plain.Next().x);
        distinct=distinct && difference>5;
    }
    Environment helmet;
    helmet.helmet=true;
    const auto idle=measure(helmet);
    Environment jets;
    jets.packThrust=.35f;
    const auto gentle=measure(jets);
    jets.packThrust=1;
    const auto full=measure(jets);
    for(int i=0;i<30;++i)game.Render(jets,pcm);
    game.Render({},pcm);
    const bool windingDown=std::any_of(pcm.begin(),pcm.end(),[](auto s){return std::abs(int(s))>150;});
    for(int i=0;i<25;++i)game.Render({},pcm);
    const bool stopped=std::all_of(pcm.begin(),pcm.end(),[](auto s){return s==0;});
    const bool suitOk=distinct && idle.first>20 && idle.first<gentle.first &&
        walk.x>500 && walk.y==0 && run.y>500 && run.x==0 && gentle.first>100 &&
        full.first>gentle.first*1.8 && full.second<30000 && windingDown && stopped;
    std::cout<<"Suit RMS helmet="<<idle.first<<" distinct surfaces="<<distinct
        <<" walk="<<walk.x<<" run="<<run.y<<" pack partial="<<gentle.first
        <<" full="<<full.first<<" release="<<windingDown<<" silent after release="<<stopped<<'\n';
    Player device;
    const bool playback=device.CheckOutput();
    std::cout<<"Windows audio buffers completed="<<playback<<'\n';
    return playback && effectsOk && pickupsOk && musicOk && suitOk && high.air==0 && silence.second==0 && calm.first>30 && wind.first>calm.first*1.5
        && storm.first>calm.first*1.35 && water.first<wind.first*.6
        && minPower>100 && maxPower>minPower*2 && faded && abyss.first>0 && abyss.first<water.first*.7
        && lightRain.first>10 && heavyRain.first>lightRain.first*2 && heavyRain.second<30000
        && nearby.first>distant.first*1.3 && nearby.second<30000
        && moving.first>100 && moving.first<raw.first*.65 && moving.second<20000
        && withWind.wind<.001f && std::abs(againstWind.wind-local.wind*2)<.001f
        && overtake.windPan>.99f && std::abs(overtake.waveSize-local.waveSize)<.0001f;
}
}
