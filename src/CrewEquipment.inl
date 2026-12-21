// Parts use the same +Z forward, metre-scale bind pose as the baked suit.
// Every vertex belongs to exactly one joint, including the visor and face.
V CrewSkin(bool woman,const Appearance::Look& look){
    // Keep the authored complexion at the centre of either slider. The
    // face, neck and exposed arms all sample these same linear albedos.
    struct Stop {int man,woman;V albedo;};
    static constexpr Stop tones[]={
        {0,0,{.844f,.550f,.456f}}, {18,31,{.703f,.389f,.276f}},
        {27,50,{.63f,.335f,.231f}}, {39,60,{.554f,.265f,.134f}},
        {50,67,{.45f,.218f,.136f}}, {54,70,{.423f,.225f,.129f}},
        {67,79,{.352f,.147f,.075f}}, {85,90,{.207f,.082f,.048f}},
        {100,100,{.105f,.041f,.029f}}
    };
    static_assert(Appearance::options[Appearance::Skin].Slider());
    const int value=look[Appearance::Skin];
    auto pos=[woman](const Stop& s){return woman?s.woman:s.man;};
    V base=tones[std::size(tones)-1].albedo;
    for(size_t i=1;i<std::size(tones);++i){
        const auto& a=tones[i-1];const auto& b=tones[i];
        if(value<=pos(b)){
            base=glm::mix(a.albedo,b.albedo,float(value-pos(a))/(pos(b)-pos(a)));
            break;
        }
    }
    // Keep shade and undertone independent, including on the hands. An
    // unchanged profile goes through the original ramp with unit gain.
    constexpr V undertone[]={{1,1,1},{1.04f,.91f,1.11f},{1.05f,1.13f,.79f},
        {.90f,1.11f,.84f},{.90f,.99f,1.28f},{1.08f,.80f,.69f},{.91f,1.04f,1.1f}};
    static_assert(std::size(undertone)==Appearance::options[Appearance::Undertone].Max()+1);
    const auto tone=look[Appearance::Undertone];
    const auto tint=[&]{
        switch(look[Appearance::Species]){
        case Appearance::Vampire:return glm::mix(base,base.r*V(.98f,.80f,.91f),.68f);
        case Appearance::Fairy:return glm::mix(base,base.r*V(.82f,.64f,1.08f),.64f);
        case Appearance::Genie:return glm::mix(base,base.r*V(.058f,.65f,1.24f),.91f);
        case Appearance::Succubus:return glm::mix(base,base.r*V(.89f,.128f,.262f),.84f);
        case Appearance::Orc:return glm::mix(base,base.r*V(.32f,.65f,.25f),.90f);
        case Appearance::Merfolk:return glm::mix(base,base.r*V(.13f,.88f,.72f),.91f);
        case Appearance::Sylvan:return glm::mix(base,base.r*V(.64f,.60f,.21f),.66f);
        default:return base;
        }
    }();
    return glm::min(V(1),tint*undertone[tone<std::size(undertone)?tone:0]);
}

static auto BodyShape(Style style,const Appearance::Look& look,bool suit){
    const float muscle=look.Unit(Appearance::Muscle),fat=look.Unit(Appearance::Fat);
    const float chest=look.Unit(Appearance::Chest),breast=look.Unit(Appearance::Breast);
    const float abdomen=look.Unit(Appearance::Abdomen);
    const float shoulders=look.Unit(Appearance::Shoulders),hips=look.Unit(Appearance::Hips);
    const float thighs=look.Unit(Appearance::Thighs),calves=look.Unit(Appearance::Calves);
    const bool woman=style==Style::Woman;
    // One continuous field for all layers, including the accessories. Waist,
    // thigh and knee bands overlap deliberately so they meet at the joints.
    return [=](V p,bool arm){
        const float x=std::abs(p.x),y=p.y,z=p.z,s=p.x<0?-1.f:1.f;
        auto band=[&](float bottom,float peak,float top){
            const float t=glm::clamp((y-peak)/(y<peak?bottom-peak:top-peak),0.f,1.f);
            return 1.f-t*t*(3.f-2.f*t);
        };
        const float shoulder=band(1.19f,1.472f,1.636f),rib=band(1.095f,1.348f,1.54f);
        const float waist=band(.90f,1.144f,1.38f),pelvis=band(.61f,.94f,1.20f);
        if(arm){
            const float t=glm::clamp((1.47f-y)*3.15f,0.f,1.f);
            const float centre=suit?.29f+.05f*t:(woman?.157f:.176f)+.048f*t;
            const float biceps=band(1.15f,1.31f,1.51f),forearm=band(.93f,1.069f,1.17f);
            const float change=muscle*(.18f*biceps+.11f*forearm+.08f*shoulder)+fat*(.09f*biceps+.07f*forearm+.066f*shoulder);
            const float spread=(.025f*shoulders+.009f*muscle+.008f*fat)*shoulder+
                .011f*chest*rib+.021f*std::max(fat,0.f)*waist;
            p.x+=s*(spread+change*(x-centre));
            p.z+=change*(z+.01f)+muscle*.007f*biceps;
            if(woman && !suit){
                // Round the shoulder into the upper arm, then taper towards
                // the elbow and wrist. Change radii around the civilian rig
                // axes so the elbow, cuff and hand grips stay in place.
                const float upper=glm::clamp((y-1.17f)/.284f,0.f,1.f);
                const float lower=glm::clamp((1.17f-y)/.236f,0.f,1.f);
                const float axis=.209f-.052f*upper+.036f*lower;
                const float depth=-.034f+.015f*upper+.087f*lower;
                const float cap=band(1.365f,1.444f,1.523f);
                const float taper=.085f*band(1.156f,1.316f,1.427f)
                                 +.066f*band(.946f,1.065f,1.165f);
                p.x+=s*(x-axis)*(.087f*cap-taper);
                p.z+=(z-depth)*(.036f*cap-.62f*taper);
                p.y+=.005f*band(1.437f,1.489f,1.518f)*glm::smoothstep(.144f,.195f,x);
            }
            return p;
        }
        const float thigh=band(.49f,.735f,.951f),calf=band(.175f,.354f,.51f);
        const float limb=(.245f*thighs+.12f*muscle+.08f*fat)*thigh+
                         (.238f*calves+.126f*muscle+.045f*fat)*calf;
        const float legCentre=suit?.145f:.10f+.035f*calf;
        float frame=shoulder*(.127f*shoulders+.055f*muscle+.04f*fat)+
                          rib*(.145f*chest+.065f*muscle+.065f*fat)+
                          waist*(.187f*fat-.033f*muscle)+pelvis*(.161f*hips+.068f*fat);
        float bulk=rib*(.11f*chest+.066f*muscle+.067f*fat)+
                         waist*(.207f*fat-.054f*muscle)+pelvis*(.089f*hips+.077f*fat);
        if(woman && !suit){
            // A single bind-space contour carries the base layer, belt,
            // projected seams and equipment anchors through the same curve.
            // Fade the waist shaping at the extremes of the fullness slider.
            const float taper=band(.937f,1.168f,1.362f)*(1.f-.55f*fat*fat);
            const float hip=band(.616f,.912f,1.06f);
            const float flank=band(1.167f,1.335f,1.503f);
            frame+=.044f*hip-.121f*taper-.043f*flank;
            bulk+=.027f*hip-.067f*taper-.019f*flank;
        }
        const float xGrowth=p.x*frame+s*limb*(x-legCentre)*glm::smoothstep(.016f,.081f,x);
        const float lobe=(x-.074f)/.098f;
        const float front=glm::smoothstep(.007f,.097f,z);
        const float contour=(suit?.023f:woman?.032f:.021f)*breast*band(1.229f,1.356f,1.50f)*
                            (.39f+.61f*glm::clamp(1.f-lobe*lobe,0.f,1.f));
        const float belly=band(.874f,1.084f,1.305f)*(1-glm::smoothstep(.062f,.188f,x));
        const float zGrowth=z*(bulk+limb)+front*(contour+.015f*fat*waist+.008f*muscle*thigh+
                            belly*abdomen*(abdomen>0?.047f:.019f))-
                            (1.f-front)*(.010f*muscle*calf+.009f*fat*pelvis);
        // Preserve rigid pack attachments, collar and ankle fit.
        // Fade the shoulder morph into the fixed neck circumference.
        const float collar=suit?0.f:glm::smoothstep(1.506f,1.546f,y)*(1.f-glm::smoothstep(.09f,.155f,x));
        const float f=glm::smoothstep(-.29f,-.166f,z)*(suit?.67f:1.f)*(1.f-collar);
        return p+V(xGrowth,0,zGrowth)*f;
    };
}

V FittedAnchor(V base,Style style,const Appearance::Look& look){
    return BodyShape(style,look,!look[Appearance::Mode])(base,false);
}

static void FitLayer(Mesh& mesh,Style style,const Appearance::Look& look,bool suit){
    if(style!=Style::Man && style!=Style::Woman)return;
    const bool standard=std::all_of(look.values.begin(),look.values.begin()+Appearance::Face,[](auto value){return value==50;});
    if(standard && suit)return;
    const bool fit=!standard || (!suit && style==Style::Woman);
    const auto shape=BodyShape(style,look,suit);
    for(auto& v:mesh.vertices){
        const auto j=int(v.joint);
        if(j==Head && !suit && look[Appearance::Mode]){
            v.position=CasualHeadPoint(v.position,&v.normal);
            if(Blink::IsLid(v.material)){
                const auto close=casualHeadScale*Blink::Offset(v.material);
                v.material=Blink::Encode(close.x,close.y);
            }
        }
        if(!fit || j==Head || j>=BootX || v.position.y<=.174f || v.position.y>=1.637f)continue;
        const bool arm=j>=ArmX && j<=ForearmNegX;
        const auto p=v.position;
        if(standard && (p.y<(arm?.946f:.616f) || p.y>1.523f))continue;
        const V q=shape(p,arm);
        // Inverse transpose of the local deformation, up to a scalar.
        // This also keeps the original hard seams in metal and woven trim.
        constexpr float h=.0005f;
        const auto dx=shape(p+h*X,arm)-q,dy=shape(p+h*Y,arm)-q,dz=shape(p+h*Z,arm)-q;
        const auto n=glm::cross(dy,dz)*v.normal.x+glm::cross(dz,dx)*v.normal.y+glm::cross(dx,dy)*v.normal.z;
        if(glm::dot(n,n)>1.e-19f)v.normal=glm::normalize(n);
        v.position=q;
    }
}

void FitBody(Mesh& mesh,Style style,const Appearance::Look& look){
    FitLayer(mesh,style,look,!look[Appearance::Mode]);
}

namespace {
constexpr int skinFinish=27,eyeFinish=28,clearVisor=29,faceSegments=144,farFaceSegments=20;
#include "CrewFaceDetail.inl"
#include "CrewSpecies.inl"

void CrewFace(Suit& g,bool woman,bool detail,bool helmet,const Appearance::Look& look,unsigned cut=0){
    const V skin=CrewSkin(woman,look);
    const V hair=HairTint(g.style,look);
    const float jawShape=look.Unit(Appearance::Face),noseShape=look.Unit(Appearance::NoseShape);
    const float cheekbones=look.Unit(Appearance::Cheekbones);
    const float projection=.0105f*look.Unit(Appearance::Jaw);
    const float bridgeHeight=look.Unit(Appearance::Bridge);
    const float eyeShape=look.Unit(Appearance::EyeShape);
    const float aperture=1.f+.215f*eyeShape;
    const float eyeLift=.0058f*look.Unit(Appearance::EyeHeight);
    const float browLift=eyeLift+.0052f*look.Unit(Appearance::Brows);
    const float noseLift=.0047f*look.Unit(Appearance::NoseHeight);
    const float lipLift=.0042f*look.Unit(Appearance::MouthHeight);
    const float lipShape=look.Unit(Appearance::MouthShape);
    const float lashLength=std::min(1.f,.01f*look[Appearance::Lashes]);
    // The civilian skull is wider. Keep the eyes at their authored width
    // and let the temples absorb most of the extra breadth.
    const float headFit=!helmet && look[Appearance::Mode]?casualHeadScale:1.f;
    const float pupilX=((woman?.0318f:.0324f)+.0038f*look.Unit(Appearance::EyeSpacing))/glm::mix(1.f,headFit,.65f);
    const float eyeY=1.744f+eyeLift;
    const float browMix=look[Appearance::HairColor]==10?.56f:look[Appearance::HairColor]?.86f:.36f;
    const V brow=glm::mix(hair,V(.024f,.011f,.009f),browMix);
    const V lash=glm::mix(brow,V(.005f,.003f,.007f),.88f);
    const V eyes[]={
        woman?V(.041f,.213f,.175f):V(.245f,.109f,.035f),
        {.108f,.035f,.015f},{.497f,.184f,.018f},{.222f,.189f,.054f},{.030f,.309f,.167f},
        {.102f,.362f,.554f},{.119f,.169f,.241f},{.262f,.137f,.389f}
    };
    struct Palette{V lips,shadow,blush;};
    const Palette palettes[]={
        {skin*(woman?V(.91f,.376f,.432f):V(.92f,.586f,.542f)),skin*V(.57f,.456f,.45f),skin*V(1.086f,.572f,.571f)},
        {{.585f,.074f,.105f},{.256f,.051f,.092f},{.744f,.137f,.146f}},
        {{.462f,.094f,.043f},{.341f,.122f,.032f},{.647f,.19f,.117f}},
        {{.395f,.014f,.032f},{.162f,.027f,.018f},{.576f,.074f,.115f}},
        {{.214f,.026f,.098f},{.076f,.019f,.095f},{.512f,.092f,.217f}},
        {{.029f,.014f,.018f},{.028f,.013f,.026f},{.677f,.136f,.124f}},
        {{.394f,.062f,.065f},{.012f,.137f,.131f},{.584f,.151f,.103f}}
    };
    static_assert(std::size(eyes)==Appearance::options[Appearance::EyeColor].Max()+1);
    static_assert(std::size(palettes)==Appearance::options[Appearance::Makeup].Max()+1);
    const auto species=look[Appearance::Species];
    const auto iris=look[Appearance::EyeColor]?eyes[std::min<size_t>(look[Appearance::EyeColor],std::size(eyes)-1)]:
        SpeciesIris(species,eyes[0]);
    const auto paint=palettes[std::min<size_t>(look[Appearance::Makeup],std::size(palettes)-1)];
    const bool makeup=look[Appearance::Makeup]!=0;
    // Padded communications cowl. Its rolled edge seats behind the jaw
    // and around the temples without crossing the forehead.
    if(helmet)g.oval({0,1.751f,-.024f},{.127f,.152f,woman?.083f:.096f},V(.021f,.029f,.042f),detail?20:8,detail?10:5,Fabric);
    if(!detail && helmet){
        g.oval({0,1.748f,.009f},{.078f+.005f*jawShape,.108f,.104f},skin,8,6,skinFinish);
        g.oval({0,1.813f,.012f},{.083f,.055f,.092f},hair,8,5,8);
        for(float s:{-1.f,1.f})g.oval({s*pupilX,eyeY,.103f},{.017f,.006f*aperture,.008f},lash,5,4,Matte);
        return;
    }
    // Height, half width, front depth, rear depth and nose projection. The
    // orbit, cheek and jaw are part of one continuous surface, so the seal
    // stays behind the face as the head turns independently from the body.
    struct Section{float y,x,z,rear,nose;};
    constexpr Section rows[]={
        {1.631f,.009f,.086f,.058f,0}, {1.633f,.021f,.096f,.038f,0},
        {1.637f,.033f,.102f,.012f,0}, {1.644f,.044f,.104f,-.012f,0},
        {1.652f,.052f,.104f,-.035f,0}, {1.660f,.058f,.102f,-.048f,0},
        {1.666f,.061f,.100f,-.056f,0}, {1.671f,.062f,.0996f,-.062f,0},
        {1.676f,.063f,.100f,-.066f,0}, {1.683f,.064f,.101f,-.071f,0},
        {1.689f,.065f,.102f,-.075f,0}, {1.695f,.066f,.102f,-.0785f,0},
        {1.701f,.067f,.1016f,-.081f,.001f}, {1.703f,.0676f,.1015f,-.082f,.003f},
        {1.705f,.068f,.1014f,-.083f,.007f}, {1.707f,.0685f,.1013f,-.0835f,.013f},
        {1.709f,.069f,.1011f,-.084f,.019f}, {1.712f,.070f,.101f,-.0845f,.024f},
        {1.715f,.071f,.1009f,-.085f,.025f}, {1.718f,.072f,.1007f,-.086f,.024f},
        {1.722f,.073f,.1004f,-.087f,.021f}, {1.727f,.074f,.1f,-.088f,.018f},
        {1.733f,.075f,.099f,-.089f,.015f}, {1.739f,.075f,.0985f,-.09f,.013f},
        {1.745f,.075f,.098f,-.091f,.011f}, {1.750f,.075f,.098f,-.092f,.009f},
        {1.755f,.075f,.099f,-.092f,.006f}, {1.760f,.076f,.101f,-.092f,.004f},
        {1.765f,.076f,.103f,-.092f,.002f}, {1.770f,.076f,.104f,-.092f,.001f},
        {1.777f,.076f,.104f,-.091f,0}, {1.79f,.075f,.101f,-.089f,0},
        {1.805f,.072f,.095f,-.087f,0}, {1.829f,.062f,.075f,-.077f,0},
        {1.845f,.045f,.054f,-.057f,0}, {1.856f,.014f,.023f,-.022f,0}};
    const float scale=woman?.95f:1.f;
    auto gauss=[](float a){return std::exp(-a*a);};
    auto height=[&](int i){
        const float y=rows[i].y;
        const float shift=glm::smoothstep(1.693f,1.706f,y)*(1.f-glm::smoothstep(1.718f,1.744f,y));
        return y+(woman?.007f:.002f)*(1.f-glm::smoothstep(1.631f,1.675f,y))+noseLift*shift;
    };
    auto width=[&](int i){
        const float jaw=1.f-glm::smoothstep(1.651f,woman?1.739f:1.725f,rows[i].y);
        return scale*rows[i].x*(1.f+(woman?-.128f:-.046f)*jaw+.134f*jawShape*jaw+
            .032f*jawShape*gauss((rows[i].y-1.704f)/.027f)+
            (woman?.031f:.039f)*gauss((rows[i].y-1.687f)/.019f)+
            (woman?.006f:.021f)*gauss((rows[i].y-1.722f)/.014f)-
            (woman?.005f:.013f)*gauss((rows[i].y-1.750f)/.012f)+
            (woman?0.f:.024f)*gauss((rows[i].y-1.763f)/.024f));
    };
    const float wingX=(woman?.0106f:.0133f)+noseShape*.0022f;
    const float mouthWidth=(woman?.0255f:.0286f)+.0035f*lipShape;
    const float mouthY=1.6836f+lipLift;
    const FaceDetail finish{look,skin,hair,eyeY,pupilX,browLift,noseLift,mouthY,mouthWidth,woman};
    // Lift the cheek with the mouth corner. Keep the expression subtle so
    // the face reads as resting, with a little natural asymmetry.
    const float smile=look[Appearance::Personality]==3?.0016f:look[Appearance::Personality]==4?-.0014f:0.f;
    auto lipLine=[&](float u){
        const float corner=(woman?.00325f:.0021f)+smile-.00104f*u;
        return mouthY+u*u*corner+.00057f*gauss((std::abs(u)-.34f)/.22f)-.00051f*gauss(u/.22f)
            -.00032f*gauss((std::abs(u)-.72f)/.12f);
    };
    auto cheekPlane=[&](float u,float d,float y){
        return glm::mix(d,std::sqrt(std::max(0.f,1-u*u*u*u)),.43f*gauss((y-1.735f)/.055f));
    };
    // Work in metres on one continuous surface. The soft tissue under
    // the eyes follows the cheekbones down to the corners of the mouth.
    auto profile=[&](int i,float x){
        const auto& p=rows[i];
        const float u=x/width(i),d=std::sqrt(std::max(0.f,1-u*u)),y=height(i);
        const float ax=std::abs(x);
        const float cheek=gauss((ax-(woman?.037f:.042f))/(woman?.031f:.026f))*
            gauss((y-1.718f-smile-.30f*(ax-.036f))/(woman?.024f:.018f));
        const float apple=gauss((ax-.027f)/.014f)*gauss((y-1.709f-smile-.38f*(ax-.027f))/.016f);
        const float orbit=gauss((ax-pupilX)/.023f)*gauss((y-eyeY)/.0145f);
        const float ridge=gauss((ax-.030f)/.027f)*gauss((y-1.762f-browLift-.12f*(ax-.026f))/.010f);
        const float tip=gauss((y-1.714f-noseLift)/.0075f);
        float bridge=gauss(x/((woman?.0097f:.0115f)+.0012f*noseShape+.0026f*tip))*
            p.nose*(woman?.707f:.838f)*(1.f+.156f*noseShape);
        // Raise the dorsum between the tip and brow. Scaling the existing
        // cross-section keeps both edges continuous at every nose width.
        if(bridgeHeight!=0){
            const float rise=glm::smoothstep(1.718f+noseLift,1.737f,y)*
                (1.f-glm::smoothstep(1.746f,1.767f,y));
            bridge*=1.f+.59f*bridgeHeight*rise;
        }
        const float wing=gauss((ax-wingX)/.0057f)*gauss((y-1.710f-noseLift)/.0067f);
        const float philtrum=gauss((ax-.0043f)/.0034f)*gauss((y-1.696f-.5f*(lipLift+noseLift))/.006f);
        const float muzzle=gauss(x/.022f)*gauss((y-mouthY-.003f)/.012f);
        const float chin=woman?-.0022f*gauss(x/.027f)*gauss((y-1.670f)/.009f)
                              :.0044f*gauss(x/.024f)*gauss((y-1.651f)/.011f)-
                               .0034f*gauss(x/.021f)*gauss((y-mouthY+.012f)/.006f);
        const float hollow=gauss((ax-.048f)/.016f)*gauss((y-1.688f)/.026f);
        const float fold=gauss((ax-wingX-.005f+.38f*(y-1.702f))/.005f)*gauss((y-1.697f)/.016f);
        const float roll=gauss((y-eyeY+.0078f-.12f*(ax-pupilX))/.0043f)*gauss((ax-pupilX)/.017f);
        const float dimple=gauss((ax-mouthWidth-.0008f)/.0048f)*gauss((y-lipLine(x/mouthWidth))/.004f);
        const float plane=cheekPlane(u,d,y);
        return (p.z+p.rear)*.5f+(p.z-p.rear)*.5f*plane+
            d*((woman?.0046f:.0068f)*cheek-.0041f*orbit+(woman?.0031f:.0054f)*ridge+
               bridge+.0076f*wing+.0011f*philtrum+(woman?.0041f:.0053f)*muzzle+
               (woman?.0026f:.0017f)*apple+chin-(woman?.0004f:.0027f)*hollow-
               (woman?.00065f:.00106f)*fold+.00145f*roll-.00152f*dimple);
    };
    // The jaw and throat share a continuous surface. From the
    // collar, the front turns back down under the chin while the sides
    // keep rising toward the ears. A horizontal slice cannot do both.
    struct NeckRing{float frontY,frontZ,sideY,sideX,sideZ,rearZ;};
    constexpr NeckRing neck[]={
        {1.550f,.067f,1.550f,.079f,-.011f,-.092f},
        {1.555f,.061f,1.555f,.068f,-.012f,-.087f},
        {1.561f,.055f,1.561f,.060f,-.012f,-.082f},
        {1.570f,.050f,1.570f,.054f,-.013f,-.077f},
        {1.579f,.046f,1.579f,.050f,-.014f,-.074f},
        {1.589f,.043f,1.589f,.047f,-.014f,-.071f},
        {1.601f,.041f,1.601f,.044f,-.014f,-.068f},
        {1.614f,.039f,1.614f,.0415f,-.013f,-.065f},
        {1.622f,.039f,1.622f,.0405f,-.012f,-.063f},
        {1.630f,.040f,1.632f,.040f,-.011f,-.061f},
        {1.639f,.044f,1.642f,.040f,-.008f,-.060f},
        {1.644f,.050f,1.649f,.041f,-.004f,-.060f},
        {1.645f,.058f,1.654f,.042f, .000f,-.060f},
        {1.644f,.067f,1.658f,.043f, .004f,-.061f},
        {1.642f,.078f,1.661f,.044f, .008f,-.062f},
        {1.643f,.086f,1.664f,.0455f,.011f,-.063f},
        {1.647f,.092f,1.667f,.047f, .013f,-.0635f},
        {1.653f,.095f,1.670f,.0485f,.015f,-.064f},
        {1.660f,.096f,1.672f,.0495f,.016f,-.0645f},
        {1.667f,.095f,1.674f,.0505f,.017f,-.065f}
    };
    // Sweep the jaw angle up toward the ear. Leave the mouth and the
    // eye patches on their original sampling plane.
    auto jawPoint=[&](V p){
        const float lift=glm::smoothstep(1.61f,1.655f,p.y)*(1.f-glm::smoothstep(1.674f,1.724f,p.y));
        p.y+=(woman?.009f:.010f)*lift*(1.f-glm::smoothstep(-.034f,.078f,p.z));
        // Taper the chin continuously across the floor of the jaw. A
        // broader jaw angle falls farther back toward the ear.
        const float chin=gauss((p.y-1.658f)/.032f)*glm::smoothstep(-.020f,.078f,p.z);
        if(woman){
            p.x*=1.f-.064f*chin-.025f*gauss((p.y-1.674f)/.032f);
            p.y+=chin*(.0021f+.0022f*glm::smoothstep(.01f,.04f,std::abs(p.x)));
            p.z+=.0017f*chin;
        }else{
            p.z-=.0018f*chin;
            p.x*=1.f+.027f*lift*glm::smoothstep(.032f,.058f,std::abs(p.x));
        }
        // Project the floor and front of the jaw together. The neck and
        // lips keep their attachment points as the chin moves in profile.
        if(projection!=0)
            p.z+=projection*glm::smoothstep(.019f,.083f,p.z)*glm::smoothstep(1.620f,1.644f,p.y)*
                (1.f-glm::smoothstep(1.653f,1.680f,p.y));
        // Sweep the cheek outward and forward, fading before the ear,
        // nose and lower lid. Detail patches sample the resulting loft.
        if(cheekbones!=0 && p.z>.011f){
            const float x=std::abs(p.x);
            const float y=p.y-.18f*(x-.042f);
            // Spread the lift into the lower cheek instead of carving a
            // ledge at the edge of the zygomatic arch.
            const float cheek=cheekbones*glm::smoothstep(.011f,.051f,p.z)*glm::smoothstep(.017f,.038f,x)*
                gauss((y-1.714f)/.024f)*(1.f-glm::smoothstep(1.721f,1.749f,y));
            p.x*=1.f+(woman?.045f:.078f)*cheek;
            p.z+=(woman?.0032f:.0056f)*cheek*gauss((x-.043f)/.026f);
        }
        return p;
    };
    constexpr int jawEnd=8; // rejoin the shared face below the lower lip
    constexpr int extra=int(std::size(neck))-jawEnd;
    constexpr int controls=int(std::size(rows))+extra;
    // At the 150 px full-body transition a face spans about 12 px. Keep
    // the same meridians on both sides of the collar, sampling the throat,
    // jaw, nose and brow landmarks directly without the smoothing rings.
    constexpr int distantRows[]={0,2,4,6,8,10,12,14,16,19,21,24,27,30,33,36,40,43,44,45,46,47};
    static_assert(distantRows[9]==std::size(neck)-1 && distantRows[std::size(distantRows)-1]==controls-1);
    const int neckRows=detail?2*int(std::size(neck))-1:10;
    const int faceRows=detail?2*controls-1:int(std::size(distantRows));
    const unsigned faceBegin=unsigned(g.mesh.vertices.size());
    const int columns=detail?faceSegments:farFaceSegments;
    const bool bare=!helmet && OpenCollar(look);
    auto azimuth=[](float a){return a+.56f*std::cos(a);};
    auto landmark=[&](int i,float a){
        a=azimuth(a);
        const float u=std::cos(a),z=std::sin(a);
        if(i<int(std::size(neck))){
            const auto& r=neck[i];
            const float front=std::max(z,0.f);
            const float y=glm::mix(r.sideY,r.frontY,front*front);
            const float band=gauss((std::abs(u)-.56f-6.9f*(y-1.596f))/.192f)*
                             gauss((y-1.597f)/.051f)*front;
            const float depth=z>0?cheekPlane(u,z,y)*(r.frontZ-r.sideZ):z*(r.sideZ-r.rearZ);
            const float shape=1.f+.118f*jawShape*glm::smoothstep(1.632f,1.671f,y);
            const float depthBlend=glm::smoothstep(1.644f,1.674f,y);
            const float throat=gauss(u/.26f)*gauss((y-1.600f)/.014f)*front;
            V p(shape*(r.sideX+.0031f*band+.001f*depthBlend)*u,y,
                r.sideZ+depth+.0038f*band+(woman?.0013f:.0035f)*throat-.002f*depthBlend*(1.f-front));
            if(!woman){
                // More pronounced masseter, broader chin and stronger
                // sternocleidomastoid cords under the male jaw.
                const float chin=front*front*gauss((y-1.651f)/.017f);
                p.x*=1.f+.16f*glm::smoothstep(1.548f,1.585f,y)+.022f*gauss((y-1.652f)/.013f);
                p.y-=.0034f*chin;
                const float lower=1.f-glm::smoothstep(1.636f,1.671f,y);
                p.z+=.0036f*chin+.005f*front+.002f*band-.005f*lower;
            }
            // Join the nape to the back of the yoke on the same slope,
            // especially on the slimmer torso where the neck overhung it.
            if(bare && i<4){
                const float rear=glm::smoothstep(0.f,1.f,-z);
                p.z+=rear*(woman?.0035f:.005f)*(1.f-glm::smoothstep(1.55f,1.57f,y));
            }
            // Permit the concealed portion to tuck into the coat.
            if(!bare && i<3)p*=V(.65f+.10f*i,1,.69f+.10f*i);
            return jawPoint(p);
        }
        i-=extra;
        const auto& p=rows[i];
        const float x=width(i)*u;
        return jawPoint({x,height(i),z>0?profile(i,x):(p.z+p.rear)*.5f+(p.z-p.rear)*.5f*z});
    };
    // The angle of the jaw and the cheek have different sampling rates.
    // Match both slopes under the ear so a turn never catches a bright
    // crease there. Leave the chin and mouth landmarks untouched.
    auto control=[&](int i,float a){
        const V p=landmark(i,a);
        constexpr int first=int(std::size(neck))-6,last=first+8;
        if(i<=first || i>=last)return p;
        const V v=landmark(first,a),w=landmark(last,a);
        const V from=v-landmark(first-1,a),to=landmark(last+1,a)-w;
        if(from.y<.0008f || to.y<.0008f || w.y<=v.y)return p;
        const float span=w.y-v.y,t=glm::clamp((p.y-v.y)/span,0.f,1.f);
        const V slope=from*((1-t)/from.y)-to*(t/to.y);
        const V arc=glm::mix(v,w,t*t*(3.f-2.f*t))+slope*(span*t*(1-t));
        const float weight=glm::smoothstep(.0008f,.0021f,from.y)*
            (1.f-glm::smoothstep(.008f,.056f,v.z));
        return glm::mix(p,arc,weight);
    };
    // Subdivide along each meridian with chord-weighted tangents. The
    // dense lip and jaw rings should not inherit the spacing of the cheeks.
    g.loft(faceRows,columns,skin,skinFinish,[&](int i,int,float a){
        if(!detail)return control(distantRows[i],a);
        const int k=i/2;
        const V p=control(k,a);
        if(!(i&1))return p;
        const V q=control(k+1,a),prev=control(std::max(k-1,0),a),next=control(std::min(k+2,controls-1),a);
        const float h=std::max(glm::length(q-p),1.e-6f);
        const V from=(q-prev)*(h/(h+glm::length(p-prev)));
        const V to=(next-p)*(h/(h+glm::length(next-q)));
        return .5f*(p+q)+.125f*(from-to);
    },!bare);
    // The looser cheek and the closely spaced chin rings meet at the
    // masseter. Fair the silhouette there in 3D before shading. Keep
    // the mouth, ear attachments and animated throat fixed.
    auto at=[&](int i,int j)->Vertex&{return g.mesh.vertices[faceBegin+i*columns+(j+columns)%columns];};
    constexpr int jawJoin=2*(int(std::size(neck))-1);
    for(int pass=0;detail && pass<6;++pass)for(int j=0;j<columns;++j){
        V prev=at(jawJoin-7,j).position;
        for(int i=jawJoin-6;i<jawJoin+7;++i){
            auto& pos=at(i,j).position;
            const V initial=pos;
            const float weight=glm::smoothstep(.01f,.034f,std::abs(pos.x))*
                (1.f-glm::smoothstep(2.f,7.f,std::abs(float(i-jawJoin))));
            pos+=weight*.29f*(prev+at(i+1,j).position-2.f*pos);
            prev=initial;
        }
    }
    for(int i=jawJoin-7;detail && i<=jawJoin+7;++i)for(int j=0;j<columns;++j){
        const V up=at(i+1,j).position-at(i-1,j).position;
        const V around=at(i,j+1).position-at(i,j-1).position;
        at(i,j).normal=glm::normalize(glm::cross(up,around));
    }
    // Diffuse the cheek normals over adjoining meridians, keeping the
    // bridge, nose and nostrils sharp. This softens bands at the jaw.
    for(int pass=0;detail && pass<3;++pass)for(int j=0;j<columns;++j){
        V previous=g.mesh.vertices[faceBegin+j].normal;
        for(int i=1;i+1<faceRows;++i){
            const auto index=faceBegin+i*columns+j;
            auto& v=g.mesh.vertices[index];
            const V n=v.normal;
            const float strength=std::max(glm::smoothstep(.014f,.03f,std::abs(v.position.x)),
                1.f-glm::smoothstep(1.646f,1.679f,v.position.y));
            v.normal=glm::normalize(n+.73f*strength*(previous+g.mesh.vertices[index+columns].normal));
            previous=n;
        }
    }
    for(size_t i=faceBegin;i<g.mesh.vertices.size();++i){
        auto& v=g.mesh.vertices[i];
        const auto& p=v.position;
        if(i<faceBegin+neckRows*columns){
            const float throat=1.f-glm::smoothstep(.042f,.084f,p.z);
            // Restrict the beard to the jaw and soften the throat shadow.
            const float blend=glm::smoothstep(1.597f,1.633f,p.y);
            const float shadow=blend*(.12f+.28f*gauss((p.y-1.647f)/.021f));
            v.color*=1.f-throat*shadow*(1.f-glm::smoothstep(1.648f,1.676f,p.y));
            if(p.y<1.635f)continue;
        }
        if(p.z<.04f)continue;
        float x=std::abs(p.x),y=p.y;
        // Round the shading across the sharply curving underside of the
        // tip, keeping two small occluded areas around the nostrils.
        const float ny=y-noseLift,dy=y-eyeY;
        const float tip=gauss(x/.016f)*gauss((ny-1.708f)/.0056f);
        v.normal=glm::normalize(v.normal+Z*(.64f*tip));
        const float nostril=gauss((x-.74f*wingX)/.0046f)*gauss((ny-1.706f-.28f*(x-.74f*wingX))/.0023f);
        const float orbit=gauss((x-pupilX)/.021f)*gauss((dy-.003f)/.012f);
        const float blush=gauss((x-.042f)/.020f)*gauss((y-1.720f)/.014f);
        const float underLip=gauss(x/.014f)*gauss((y-mouthY+.010f)/.004f);
        const float fold=gauss((x-wingX-.006f+.37f*(ny-1.704f))/.0038f)*gauss((ny-1.697f)/.012f);
        const float corner=gauss((x-mouthWidth)/.0038f)*gauss((y-lipLine(p.x/mouthWidth))/.0033f);
        const float temple=gauss((x-.060f)/.013f)*gauss((y-1.759f)/.033f);
        const float hollow=gauss((x-.053f)/.018f)*gauss((y-1.698f)/.023f);
        const float flank=gauss((x-.015f)/.006f)*gauss((ny-1.729f)/.019f);
        const float trough=gauss((x-pupilX+.004f)/.017f)*gauss((dy+.009f-.12f*(x-pupilX))/.0041f);
        const float bridge=gauss(x/.006f)*gauss((ny-1.723f)/.018f);
        const float cheeks=gauss((x-.038f)/.015f)*gauss((y-1.725f)/.007f);
        const float shadow=gauss((x-pupilX-.006f)/.018f)*gauss((dy-.006f)/.0089f);
        v.color=glm::mix(v.color,paint.blush,blush*(makeup?.44f:woman?.39f:.21f));
        v.color=glm::mix(v.color,paint.shadow,shadow*(makeup?.815f:.47f));
        v.color*=std::max(.025f,1.f-.64f*nostril-.39f*orbit-.285f*underLip-.10f*fold-.33f*corner-
                    .23f*temple-(woman?.048f:.107f)*hollow-.122f*flank-.22f*trough+.14f*bridge+(woman?.071f:.122f)*cheeks)*
                    (V(1)+tip*V(.114f,-.06f,-.057f));
        finish.Tone(v);
        // Sample each vertex independently to avoid interference stripes
        // between the grain and the meridians of the jaw.
        unsigned seed=unsigned(i-faceBegin)*747796405u+2891336453u;
        seed=((seed>>((seed>>28u)+4u))^seed)*277803737u;
        const float grain=float(seed>>8)*(2.f/16777216.f)-1.f;
        v.color*=1.f+.022f*grain;
        v.normal=glm::normalize(v.normal+.010f*grain*V(1,-.51f,.27f));
    }
    finish.Beard(g,faceBegin,faceRows,columns);
    if(helmet){
        g.cylinder({0,1.595f,0},{0,1.699f,0},.056f,seal,16,Fabric);
        g.oval({0,1.629f,.012f},{.083f,.031f,.061f},seal,18,9,Fabric);
    }
    // Feather the hairline into the skin across a few millimetres, keeping
    // the first ring just under the surface as the forehead curves away.
    const unsigned cap=unsigned(g.mesh.vertices.size());
    const int sections=detail?20:11,strands=columns;
    // Sample the actual head meridian. The fitted face interpolates
    // non-uniform rings, so a second linear scalp profile used to cut
    // through it at the temples and leave gaps at the forehead.
    auto scalp=[&](int j,float y){
        int lo=0,hi=faceRows-1;
        while(hi-lo>1){
            const int mid=(lo+hi)/2;
            if(at(mid,j).position.y<y)lo=mid;else hi=mid;
        }
        const auto& a=at(lo,j);
        const auto& b=at(hi,j);
        const float t=glm::clamp((y-a.position.y)/std::max(.00001f,b.position.y-a.position.y),0.f,1.f);
        return Vertex{glm::mix(a.position,b.position,t),glm::normalize(glm::mix(a.normal,b.normal,t)),
                      glm::mix(a.color,b.color,t),float(Head),skinFinish};
    };
    g.loft(sections,strands,hair,8,[&](int i,int j,float a){
        a=azimuth(a);
        const float x=std::cos(a),z=std::sin(a);
        const float line=CrewStyles::Hairline(woman,x,z);
        const float t=std::max(i-4,0)/float(sections-5);
        const float y=glm::mix(line+.0055f,1.856f,std::sin(t*1.57f))-.0021f*std::max(0,4-i);
        V p=scalp(j,y).position;
        const float volume=.5f+.5f*std::sin(22*a+5*t+1.2f*std::sin(9*a+t));
        const auto normal=glm::normalize(V(x,2.6f*t*t,z));
        const float thick=.0016f+.0028f*t+.001f*volume;
        // Lay down fine roots before raising the denser cap. Stagger their
        // emergence around the temple to avoid one continuous hard edge.
        const float fuzz=.00014f*std::sin(51*a)+.00010f*std::sin(37*a);
        const float root=i==0?-.0015f:i==1?.00029f+fuzz:i==2?.00053f+fuzz:i==3?.001f:thick;
        p+=normal*root;
        // Roll the ridge through a round apex so that the part never ends
        // in a flat nub when viewed from the front or above.
        const float close=glm::smoothstep(.4f,.91f,t);
        p.x*=1.f-.54f*glm::smoothstep(.7f,1.f,t);
        p.z*=1.f-.54f*glm::smoothstep(.7f,1.f,t);
        const float r2=p.x*p.x+.68f*p.z*p.z;
        p.y=glm::mix(p.y,1.866f-6.8f*r2,close);
        if(!helmet && Appearance::FullHat(look))p.y-=.009f*glm::smoothstep(1.79f,1.862f,p.y);
        if(!detail && !Appearance::FullHat(look)){
            // Preserve the volume of the cut once strand simulation stops.
            const float lift=cut==4?(woman?.027f:.018f)+.003f*std::sin(13.f*a):
                cut==6?.015f:cut==7 && !woman?.006f+.020f*(1.f-x*x):
                cut==8?.016f-.007f*x:cut==10?.014f+.004f*std::sin(7*a):
                woman?.008f:cut==2?.014f+.003f*std::sin(9*a):
                cut==3?.012f+.006f*z:cut==1?.010f+.005f*x:.006f;
            p+=normal*(lift*glm::smoothstep(.0f,.55f,t)+.0025f*glm::smoothstep(0.f,4.f,float(i)));
        }
        return p;
    },false);
    for(int i=0;i<sections;++i)for(int j=0;j<strands;++j){
        auto& v=g.mesh.vertices[cap+i*strands+j];
        // Only loose locks follow the shoulders. Keep the fitted scalp
        // rigid at the nape, including on the distant mesh.
        if(!helmet && woman && cut)v.material=8.25f;
        float a=azimuth(2*pi*j/strands),t=float(i)/(sections-1);
        float wave=22*a+5*t+1.2f*std::sin(9*a+t);
        const float density=.81f+.11f*std::sin(wave-12*t)+.08f*std::cos(2.2f*wave);
        const V dye=hair*HairPattern(look[Appearance::HairColor],v.position);
        v.color=dye*density;
        if(i<=5){
            const auto root=scalp(j,v.position.y);
            const float fade=glm::smoothstep(.022f,woman?.225f:.26f,t+.024f*std::sin(51*a));
            v.color=glm::mix(root.color,v.color,fade);
            v.normal=glm::normalize(glm::mix(root.normal,v.normal,fade));
        }
    }
    const float crownY=g.mesh.vertices[cap+(sections-1)*strands].position.y;
    const unsigned apex=g.vertex({0,crownY+.0003f,0},Y,hair,8);
    const unsigned rimStart=cap+(sections-1)*strands;
    for(int j=0;j<strands;++j)
        g.mesh.indices.insert(g.mesh.indices.end(),{apex,rimStart+(j+1)%strands,rimStart+j});
    // Sample the finished loft, including its skin tones, jaw shaping and
    // smoothed normals. Matching all three at the border avoids a cut-out
    // edge on makeup and the lower lids, even at extreme slider positions.
    struct Dermis {float y,z;V normal,tint;};
    auto surface=[&](float x,float y){
        auto blend=[](const Dermis& a,const Dermis& b,float t){
            return Dermis{glm::mix(a.y,b.y,t),glm::mix(a.z,b.z,t),
                          glm::mix(a.normal,b.normal,t),glm::mix(a.tint,b.tint,t)};
        };
        auto row=[&](int i){
            const auto* v=g.mesh.vertices.data()+faceBegin+i*columns;
            int l=0,r=columns/2;
            while(r-l>1){
                const int mid=(l+r)/2;
                if(v[mid].position.x>x)l=mid;else r=mid;
            }
            const V a=v[l].position,b=v[r].position;
            const float t=glm::clamp((a.x-x)/(a.x-b.x),0.f,1.f);
            return blend({a.y,a.z,v[l].normal,v[l].color},{b.y,b.z,v[r].normal,v[r].color},t);
        };
        int l=detail?2*(int(std::size(neck))-5):8,r=faceRows-1;
        while(r-l>1){
            const int mid=(l+r)/2;
            if(row(mid).y<y)l=mid;else r=mid;
        }
        const auto a=row(l),b=row(r);
        auto p=blend(a,b,glm::clamp((y-a.y)/std::max(.00001f,b.y-a.y),0.f,1.f));
        p.normal=glm::normalize(p.normal);
        return p;
    };
    auto patch=[&](int nx,int ny,auto sample){
        for(int i=0;i<nx;++i)for(int j=0;j<ny;++j){
            const unsigned d=sample(2.f*i/(nx-1)-1.f,float(j)/(ny-1));
            if(i && j)g.mesh.indices.insert(g.mesh.indices.end(),{d-ny-1,d-1,d,d-ny-1,d,d-ny});
        }
    };
    finish.Marks(g,surface,patch);
    finish.Moustache(g,surface,patch,lipLine);
    // Each lip has a separate roll, meeting at a shaded line between
    // the corners. A subtle dip breaks up the bow of the upper lip.
    patch(detail?59:7,detail?23:5,[&](float u,float t){
        const float x=mouthWidth*u,v=2.f*t-1.f;
        const float bow=gauss((std::abs(u)-.24f)/.182f)*(woman?1.055f:.77f);
        const float edge=std::pow(1.002f-u*u,.78f);
        const float seam=lipLine(u);
        const float fullness=(woman?1.18f:1.075f)+.235f*lipShape;
        const float y=seam+v*edge*fullness*(v>0?.0063f+.002f*bow:.0086f+.0016f*gauss((std::abs(u)-.32f)/.31f));
        const auto p=surface(x,y);
        const float roll=std::sin(std::abs(v)*pi);
        const float z=.00015f+edge*fullness*(.00165f*(1-v*v)+(v>0?.00187f:.00272f)*roll);
        const float crease=gauss(v/(.085f+.12f*u*u));
        const float gloss=gauss((v+.485f+.025f*std::sin(27.f*u))/.116f)*gauss((u+.11f)/.35f);
        const float grain=.038f*std::sin(66.f*u+2.f*v+std::sin(29.f*u));
        V color=paint.lips*(v>0?.70f:1.03f)*(1.f+.095f*roll+grain*edge)*(1.f-.39f*u*u);
        if(!makeup)color*=woman?V(1.04f,.77f,.98f):V(.93f,.88f,.93f);
        color+=V(1.f,.8f,.76f)*gloss*(1.f+6.f*grain)*(makeup?.15f:woman?.097f:.041f);
        const float blend=glm::smoothstep(makeup?.74f:.50f,1.f,std::max(std::abs(v),std::abs(u)));
        color=glm::mix(color,p.tint,blend);
        color*=1.f-.86f*crease*(1.f-glm::smoothstep(.88f,1.f,std::abs(u)));
        const float slope=std::cos(pi*std::abs(v))*(v>0?-.59f:.5f)+.32f*v;
        const V n=glm::normalize(p.normal+(Y*slope*edge+.16f*u*X)*(1-blend));
        return g.vertex({x,y,p.z+z},n,color,skinFinish);
    });
    if(species!=Appearance::Human)
        SpeciesDetails(g,look,helmet,scale,mouthWidth,eyeY,surface,lipLine);
    for(float s:{-1.f,1.f}){
        // A light, irregular dusting across the cheekbones. Sample the
        // individual surface colour so pigment follows every complexion.
        unsigned state=unsigned(look[Appearance::Face])*23u+(s<0?319u:547u);
        auto sample01=[&](){
            state=state*1664525u+1013904223u;
            return float(state>>8)*(1.f/16777216.f);
        };
        for(int i=0;detail && look[Appearance::Blemishes]==1 && i<49;++i){
            const float x=s*(.016f+.034f*sample01());
            const float y=1.713f+.16f*(std::abs(x)-.017f)+.012f*(sample01()+sample01()-1.f);
            const float r=.00041f+.00081f*sample01();
            const float amount=(makeup?.36f:.52f)*(.37f+.63f*sample01());
            if(y>eyeY-.013f || std::abs(x)<wingX+.006f)continue;
            const auto p=surface(x,y);
            const V point(x,y,p.z+.00017f);
            const unsigned centre=g.vertex(point,p.normal,p.tint*(V(1)-amount*V(.74f,1.f,1.07f)),skinFinish);
            const V tangent=glm::normalize(glm::cross(Y,p.normal)),bitangent=glm::cross(p.normal,tangent);
            for(unsigned j=0;j<6;++j){
                const float a=j*(pi/3.f);
                g.vertex(point+r*(std::cos(a)*tangent+.84f*std::sin(a)*bitangent),p.normal,p.tint,skinFinish);
                g.mesh.indices.insert(g.mesh.indices.end(),{centre,centre+1+j,centre+1+(j+1)%6});
            }
        }
        // Feather each nostril into the underside of the alar cartilage.
        if(detail)patch(21,11,[&](float u,float t){
            const float x=s*wingX*.752f+.00375f*u;
            const float y=1.7069f+noseLift+.00099f*u*s+.00178f*(2.f*t-1.f)+.00054f*(1-u*u);
            const auto p=surface(x,y);
            const float d=u*u+(2*t-1)*(2*t-1);
            const float border=glm::smoothstep(.025f,1.f,d);
            const V color=glm::mix(skin*V(.135f,.082f,.104f),p.tint,border);
            return g.vertex({x,y,p.z+.00018f},p.normal,color,skinFinish);
        });
        const float center=s*pupilX,halfWidth=(woman?.0174f:.0168f)/headFit;
        // An off-centre peak to the upper lid and a flatter lower arc
        // reveal part of the iris. Both lids meet the same corneal edge.
        auto eye=[&](float u,float t,int lid){
            const float x=center+halfWidth*u,out=u*s;
            // Flatten the canthus angle as the opening rounds. Use the
            // same arcs for the cornea, both animated rims and lash roots.
            const float span=std::pow(1.001f-u*u,(woman?.81f:.87f)-.13f*eyeShape);
            const float tilt=(woman?.00233f:.00152f)*(1.f-.65f*eyeShape);
            const float line=eyeY+out*tilt+.00027f*s;
            const float upper=span*(woman?.00675f:.00457f)*(1.f-.174f*out+.028f*out*out+.029f*s)*aperture;
            const float lower=span*(woman?.00592f:.00411f)*(1.f+.248f*out-.023f*s)*aperture;
            const float edge=lid<0?0.f:lid>0?1.f:t;
            const float distance=lid<0?1-t:lid>0?t:0.f;
            const float y=line+glm::mix(-lower,upper,edge)+
                          lid*distance*(.0013f+span*(lid>0?.0066f:.0050f));
            const auto p=surface(x,y);
            const float dx=(x-center)*headFit+.00119f*s,dy=y-eyeY+.00004f-.00027f*s;
            const float h=.00025f+.00215f*span;
            if(!lid){
                // Angle-dependent fibres in a dark limbal ring. A broad
                // upper-lid shadow leaves the lower iris in transmitted light.
                const float radius=woman?.00813f:.00673f;
                const float r=std::hypot(dx,dy)/radius;
                const float a=std::atan2(dy,dx);
                const float fibres=.16f*std::sin(19*a+5*r)+.12f*std::cos(31*a-6*r)+.15f*std::sin(9*a+13*r);
                V color=iris*(.98f-141.f*dy+fibres)+V(.097f,.061f,.009f)*gauss((r-.55f)/.10f);
                const V ink(.003f,.003f,.007f);
                const bool slit=species==Appearance::Succubus || species==Appearance::Merfolk;
                const float pupil=slit?std::hypot(dx*2.24f,dy*.69f)/radius:r;
                const float crescent=gauss((r-.65f)/.19f)*glm::smoothstep(-.001f,.004f,-dy);
                color+=(iris*.67f+V(.07f,.042f,.013f))*crescent;
                color=glm::mix(ink,color,glm::smoothstep(.445f,.535f,pupil)*(1-glm::smoothstep(.79f,.99f,r)));
                const V sclera=glm::mix(V(.131f,.067f,.068f),V(.68f,.643f,.61f),span);
                color=glm::mix(color,sclera,glm::smoothstep(.936f,1.076f,r));
                const float duct=1.f-glm::smoothstep(-.87f,-.67f,out+.075f*t);
                color=glm::mix(color,skin*V(.92f,.38f,.44f),duct);
                color*=.98f-.75f*glm::smoothstep(.45f,.98f,t)-.31f*gauss(t/.146f);
                color+=V(.142f,.076f,.055f)*gauss((t-.10f)/.061f)*gauss((out+.71f)/.12f);
                color+=V(.014f,.023f,.030f)*gauss((dy-.002f)/.0028f)*gauss(r);
                color+=V(1.33f,1.38f,1.49f)*gauss((dx+.0025f)/.00125f)*gauss((dy-.00205f)/.00117f);
                color+=V(.57f,.50f,.38f)*gauss((dx-.0034f)/.00072f)*gauss((dy+.0028f)/.00068f);
                const V cornea=glm::normalize(V(dx/.015f,dy/.015f,1.f));
                const float bulge=.00124f*span*4*t*(1-t);
                return g.vertex({x,y,p.z+h+bulge},cornea,color,eyeFinish);
            }
            const float fold=gauss((distance-.61f-.076f*out)/.128f);
            const float rim=gauss((distance-.21f)/.24f)*glm::smoothstep(0.f,.13f,distance);
            const float z=glm::mix(h,.00015f,distance)+span*(rim*.00072f-fold*.00016f);
            V color=glm::mix(p.tint,skin,.54f)*(.83f+.16f*distance);
            if(lid>0){
                color=glm::mix(color,paint.shadow,(makeup?.97f:.49f)*(.85f+.15f*out));
                color*=(1.f-.59f*fold*span+.25f*rim);
                const float liner=(woman?.32f:.115f)+.11f*lashLength+(makeup?.16f:0.f);
                const float lashes=1.f-glm::smoothstep(.06f,std::max(.08f,liner+.14f*out),distance);
                color=glm::mix(color,lash,lashes*glm::smoothstep(-1.f,-.45f,out));
            }else{
                color=glm::mix(color,paint.shadow,(makeup?.55f:.21f)*(.67f+.329f*out));
                color*=1.f-.48f*gauss(distance/.10f)+.13f*rim-.11f*fold;
                color=glm::mix(color,skin*V(1.f,.61f,.58f),.67f*gauss(distance/.16f));
                color+=V(.125f,.086f,.071f)*span*gauss((distance-.12f)/.069f)*gauss((out+.13f)/.62f);
            }
            const float weight=(1.f-glm::smoothstep(.55f,1.f,distance))*glm::smoothstep(.0f,.34f,span);
            const V n=glm::normalize(p.normal+float(lid)*Y*span*(.29f*rim-.13f*fold-.22f*gauss(distance/.112f)));
            // At full closure the upper lid covers most of the cornea,
            // overlapping the lower rim just enough to seal the tear line.
            // The fold stretches over the globe while the brow stays put.
            const float gap=upper+lower;
            const float dyClose=((lid>0?.177f:.20f)-edge)*gap*(1.f-distance);
            const float across=glm::clamp((y+dyClose-line+lower)/gap,0.f,1.f);
            const float bulge=span*.00124f*4.f*across*(1.f-across);
            const float closedZ=surface(x,y+dyClose).z+z+bulge+
                span*(lid>0?.00205f:.00112f)*glm::smoothstep(0.f,.3f,1.f-distance);
            const auto index=g.vertex({x,y,p.z+z},n,glm::mix(p.tint,color,weight),skinFinish);
            g.mesh.vertices[index].material=Blink::Encode(dyClose,closedZ-p.z-z);
            return index;
        };
        const int eyeSamples=detail?65:7,lidRows=detail?15:3;
        patch(eyeSamples,detail?27:3,[&](float u,float t){return eye(u,t,0);});
        const auto lowerStart=g.mesh.vertices.size();
        for(int lid:{-1,1})patch(eyeSamples,lidRows,[&](float u,float t){return eye(u,t,lid);});
        // Root each tapered fibre directly in a sampled rim. Lash tips bend
        // outward first and upward at the end, longest at the outer canthus.
        if(detail)for(int lid:{-1,1}){
            const bool top=lid>0;
            const int count=top?56:20;
            for(int i=0;i<count && lashLength>.005f;++i){
                const float t=float(i)/count;
                const float variation=.61f*std::sin(i*4.29f+s)+.39f*std::cos(i*.96f);
                const int column=5+int((eyeSamples-10)*t);
                const auto rootIndex=lowerStart+(s>0?column:eyeSamples-1-column)*lidRows+
                                     (top?eyeSamples*lidRows:lidRows-1);
                const V root=g.mesh.vertices[rootIndex].position;
                const auto close=Blink::Offset(g.mesh.vertices[rootIndex].material);
                // Small fans of fibres form a pointed sweep near each temple.
                const float flick=top && woman?glm::smoothstep(.54f,.93f,t):0.f;
                const float length=(woman?.0102f:.0048f)*(top?1.f:.34f)*lashLength*
                    (1.f+flick*(.10f+.15f*std::cos(i*1.26f)))*
                    (.29f+.78f*t+.126f*variation+.19f*std::sin(t*2.57f));
                const float thick=(top?(woman?.00058f:.00026f):.000124f)*(.54f+lashLength);
                patch(2,5,[&](float u,float v){
                    const float fan=(t-.30f)*1.27f+.147f*variation+.21f*flick;
                    const V p=root+V(s*length*fan*v+u*thick*(1.f-.94f*v),
                        lid*length*(.38f+.45f*v-.32f*t)*v,length*(1.36f-.72f*v)*v);
                    const auto index=g.vertex(p,glm::normalize(V(u*.35f,-lid*.65f,1)),lash,skinFinish);
                    g.mesh.vertices[index].material=Blink::Encode(close.x-(top?.74f:0.f)*length*v,close.y);
                    return index;
                });
            }
        }
        // Follow the brow ridge. The inner ends are full and feathered,
        // thinning to fine tails as the bone turns around the temple.
        patch(detail?105:7,detail?13:3,[&](float u,float v){
            const float t=(1+s*u)*.5f;
            const float x=(.0104f+t*.0475f+(pupilX-.0315f)*.64f)*s*scale;
            const float raised=std::sin(pi*t)*(.29f+1.23f*t);
            const float w=(woman?.00507f:.00483f)*(.76f+.33f*raised-.73f*t*t)*(.5f+.5f*glm::smoothstep(0.f,.15f,t));
            const float y=1.7551f+browLift+(woman?.0034f:-.0007f)+(woman?.0071f:.0038f)*raised+
                          (woman?.0028f:.0045f)*t-.0012f*s*raised+(2*v-1)*w;
            const auto p=surface(x,y);
            const float taper=glm::smoothstep(0.f,.18f,t)*(1.f-glm::smoothstep(.85f,1.f,t));
            const float strand=215*t-(3+23*t)*v+1.29f*std::cos(61*t)+.68f*s;
            const float fibre=.98f+.24f*std::sin(strand)+.185f*std::sin(177*t-(4+12*t)*v+.8f*s);
            const float edge=std::min(v,1-v)+.045f*std::sin(strand)*taper;
            const float density=taper*glm::smoothstep(.014f,.31f,edge)*(.902f+.092f*std::sin(strand+.9f))*
                finish.BrowDensity(x,y);
            const V color=glm::mix(p.tint,brow*fibre,density);
            return g.vertex({x,y,p.z+.00014f+.00061f*density},p.normal,color,skinFinish);
        });
        if(helmet){
            g.oval({s*.112f,1.734f,.012f},{.029f,.078f,.067f},graphite,10,6,Matte);
            g.oval({s*.095f,1.734f,.031f},{.017f,.067f,.053f},seal,10,6,Fabric);
            continue;
        }
        if(look[Appearance::Accessory]==4)continue;
        if(SweptEar(species)){
            // azimuth(a) reaches the temple about .49 rad behind each
            // lateral axis. Fit the root against the active LOD's loft.
            const int back=int(.078f*columns+.5f);
            const int meridian=s>0?columns-back:columns/2+back;
            Auricle(g,species,s,scale,skin,detail,[&](float y){return scalp(meridian,y);});
            continue;
        }
        // Turn the outer ear rim inward to form the helix, a secondary
        // ridge and the recessed bowl, all in one connected surface.
        if(!detail){
            g.oval({s*scale*.074f,1.727f,.004f},{.009f,.028f*scale,.016f},skin,6,5,skinFinish);
            continue;
        }
        const auto earStart=g.mesh.vertices.size();
        constexpr int earSides=48;
        constexpr float radius[]={.75f,.94f,1.f,.975f,.905f,.827f,.76f,.69f,.61f,.52f,.43f,.34f,.26f,.18f,.10f,.035f};
        constexpr float relief[]={-.014f,-.005f,.001f,.005f,.0075f,.0073f,.0047f,.0032f,
            .0038f,.0056f,.0051f,.0032f,.0022f,.0019f,.0018f,.0018f};
        g.loft(int(std::size(radius)),earSides,skin,skinFinish,[&](int k,int,float a){
            // The bowl sits forward of the helix. Pull the helix into the
            // head by the tragus, round it at the lobe and fork the inner
            // ridge as it sweeps up. Keep the floor outside the temple.
            const float r=radius[k],up=r*std::sin(a)-.119f*(1.f-r);
            const float forward=r*std::cos(a)*s+.136f*(1.f-r);
            const float lobe=1.f-glm::smoothstep(-.82f,-.41f,up);
            const float z=.004f+.0155f*forward*(1.f+.18f*up)-.005f*up-.002f*lobe;
            const float tragus=gauss((forward-.54f)/.195f)*gauss((up+.17f)/.225f);
            const float fork=gauss((forward-.17f)/.16f)*gauss((up-.45f)/.25f);
            const float rim=glm::mix(relief[k],.004f,lobe*glm::smoothstep(2.f,4.f,float(k)));
            const float sweep=(.0042f*up-.0045f*forward)*glm::smoothstep(.27f,.91f,r);
            const float side=.0761f+rim+sweep+.00315f*tragus-.0019f*fork;
            return V(s*scale*side,1.727f+.0286f*scale*up,z);
        });
        for(auto k=earStart;k<g.mesh.vertices.size();++k){
            auto& v=g.mesh.vertices[k];
            const float row=float((k-earStart)/earSides);
            const float depth=glm::smoothstep(9.f,14.f,row)+.42f*gauss((row-7.f)/1.25f);
            v.color*=glm::mix(V(1.f,.88f,.82f),V(.39f,.20f,.14f),depth);
        }
    }
}

// The shell starts at the perimeter of the window and ends at the rear
// pole. A matching removable lens spans the opening. No opaque sphere or
// painted substitute for the crew member sits directly behind the glass.
void CrewHelmet(Suit& g,bool woman,bool detail,bool lens,const Appearance::Look& look){
    const V center(0,1.755f,0),radii(.176f,.181f,.183f);
    const int sides=detail?40:12;
    auto section=[&](float a,float t,float lift){
        const float x=std::cos(a),y=std::sin(a);
        const float edge=.76f+.248f*x*x+.285f*x*x*y*y;
        const float angle=t<0?edge*(1+t):glm::mix(edge,pi,t);
        const V n(std::sin(angle)*x,std::sin(angle)*y,std::cos(angle));
        V p=center+(radii+lift)*n;
        // Turn the inner padding down beneath the chin. The shell and
        // the removable visor still meet on the original rim.
        if(woman && lift<0)p.y+=.58f*lift*glm::smoothstep(.28f,.98f,-y);
        return p;
    };
    if(lens){
        const int n=detail?6:2;
        g.loft(n,sides,{.24f,.151f,.058f},clearVisor,[&](int i,int,float a){
            return section(a,(i+1.f)/n-1,.003f);
        },false);
        auto pole=g.vertex(center+Z*(radii.z+.003f),Z,{.24f,.151f,.058f},clearVisor);
        for(int j=0;j<sides;++j)g.mesh.indices.insert(g.mesh.indices.end(),{pole,unsigned(j),unsigned((j+1)%sides)});
        for(auto& v:g.mesh.vertices)v.normal=glm::normalize((v.position-center)/(radii*radii));
        return;
    }
    const int n=detail?9:4;
    g.loft(n,sides,white,Metal,[&](int i,int,float a){return section(a,float(i)/n,0);},false);
    auto pole=g.vertex(center-Z*radii.z,-Z,white,Metal);
    const unsigned last=(n-1)*sides;
    for(int j=0;j<sides;++j)g.mesh.indices.insert(g.mesh.indices.end(),{pole,last+(j+1)%sides,last+j});
    for(auto& v:g.mesh.vertices)v.normal=glm::normalize((v.position-center)/(radii*radii));
    g.loft(3,sides,seal,Matte,[&](int i,int,float a){
        return section(a,i==2?.052f:0.f,i==0?-.022f:i==1?.008f:0.f);
    },false);
    if(detail){
        g.loft(2,sides,gold,Metal,[&](int i,int,float a){return section(a,.009f*i,.009f-.001f*i);},false);
        g.loft(2,sides,graphite,Fabric,[&](int i,int,float a){
            // Keep the lower liner outside the cheek contour.
            float depth=.048f-(woman?.016f:0.f)*glm::smoothstep(.25f,.74f,-std::sin(a));
            return section(a,0,-.022f-depth*i);
        },false);
        g.box({0,1.719f,-.181f},{.083f,.033f,.019f},.008f,graphite);
        g.box({0,1.719f,-.193f},{.066f,.008f,.005f},.002f,cyan,Lamp);
    }
    for(float s:{-1.f,1.f}){
        V pivot(s*.159f,1.74f,.012f);
        if(detail){
            g.cylinder(pivot,pivot+X*(.026f*s),.056f,graphite,12);
            g.cylinder(pivot+X*(.025f*s),pivot+X*(.033f*s),.041f,ivory,12);
        }
        g.box({s*.15f,1.831f,.047f},{.052f,.054f,.118f},.012f,grey,Metal);
        V lamp(s*.15f,1.831f,.106f);
        if(detail)g.cylinder(lamp,lamp+Z*.017f,.019f,graphite,14);
        else lamp.z-=.017f;
        g.cylinder(lamp+.016f*Z,lamp+.021f*Z,.014f,white,12,Headlamp);
        if(detail)g.cylinder(pivot+X*(.032f*s),pivot+X*(.038f*s),.023f,woman?blue:red,12);
    }
    CrewFace(g,woman,detail,true,look);
}
}

Mesh Wearable(bool detailed,Style style,Part part,const Appearance::Look& look){
    Suit g(style);
    if(style!=Style::Man && style!=Style::Woman)return {};
    const bool woman=style==Style::Woman;
    g.distantLOD=!detailed;
    g.joint=Head;
    if(part==Part::UnderHelmet || part==Part::Glazing){
        CrewHelmet(g,woman,detailed,part==Part::Glazing,look);
    }else if(part==Part::RaisedVisor){
        // Park the laminate above the crown, clear of the two headlamps
        // and the optional rangefinders. Its backing is now opaque.
        CrewHelmet(g,woman,detailed,true,look);
        const V centre(0,1.755f,0);
        const float angle=-121.f*pi/180.f;
        const glm::mat3 turn(X,V(0,std::cos(angle),std::sin(angle)),V(0,-std::sin(angle),std::cos(angle)));
        for(auto& v:g.mesh.vertices){
            v.position=centre+turn*(v.position-centre)*1.058f;
            v.normal=turn*v.normal;
            v.material=Metal;
        }
        const int sides=detailed?40:12;
        const unsigned first=unsigned(g.mesh.vertices.size())-1-sides;
        g.loft(3,sides,graphite,Metal,[&](int row,int j,float){
            const auto edge=g.mesh.vertices[first+j].position-centre;
            return centre+edge*(row==0?1.008f:row==1?.975f:.877f);
        },false);
        if(detailed)for(float s:{-1.f,1.f}){
            const V pivot(s*.183f,1.74f,.012f);
            const auto edge=g.mesh.vertices[first+(s>0?0:sides/2)].position;
            g.cylinder(pivot,edge,.012f,graphite,10,Metal);
            g.cylinder(edge-X*(.005f*s),edge+X*(.013f*s),.014f,gold,10,Metal);
        }
    }else if(part==Part::Survey){
        // Twin rangefinders on a rubberised instrument bridge.
        g.box({0,1.899f,.1f},{.139f,.054f,.079f},.012f,ivory);
        for(float s:{-1.f,1.f}){
            V p(.036f*s,1.899f,.135f);
            g.cylinder(p,p+.022f*Z,.024f,graphite,16);
            g.cylinder(p+.021f*Z,p+.024f*Z,.016f,blue,14);
            g.cylinder(p+.024f*Z,p+.025f*Z,.006f,cyan,10,Lamp);
        }
    }else if(part==Part::Elite){
        g.box({0,1.894f,.109f},{.189f,.046f,.094f},.015f,graphite,Metal);
        g.box({0,1.895f,.156f},{.159f,.009f,.009f},.002f,gold,Metal);
        for(float s:{-1.f,1.f}){
            g.box({s*.187f,1.74f,.005f},{.029f,.125f,.085f},.012f,graphite,Metal);
            for(int i=-1;i<=1;++i)g.box({s*.202f,1.74f+i*.022f,.005f},{.006f,.009f,.057f},0,i?gold:cyan,i?Metal:Lamp);
        }
    }else if(part==Part::Insignia){
        g.joint=Body;
        V p(-.173f,1.448f,.188f);
        g.cylinder(p-.01f*Z,p+.006f*Z,.026f,gold,16);
        g.cylinder(p+.005f*Z,p+.009f*Z,.021f,blue,16);
        g.cylinder(p+.008f*Z,p+.011f*Z,.011f,gold,6);
    }else{
        const bool heavy=part==Part::HeavyX || part==Part::HeavyNegX;
        const float s=part==Part::ScoutX || part==Part::HeavyX?1.f:-1.f;
        g.joint=s>0?ArmX:ArmNegX;
        // The armour follows the shoulder, clear of the wrist and chest
        // sockets. Taper the outer edge of the heavy plate over the deltoid.
        const float fit=woman?.91f:1.f;
        const V mount(.29f*s,1.48f,0);
        const V panel=mount+V(.132f*s*fit,0,0);
        g.box(panel,{.04f,heavy?.195f:.114f,heavy?.178f:.118f},.016f,heavy?graphite:grey,Metal);
        g.box(panel+V(.022f*s,0,0),{.014f,.083f,.083f},.007f,ivory);
        g.box(panel+V(.03f*s,0,0),{.006f,.012f,.059f},0,cyan,Lamp);
        if(heavy){
            g.box(mount+V(.066f*s,.089f,0),{.144f*fit,.056f,.183f},.018f,grey,Metal);
            for(float y:{-.062f,-.079f})
                g.box(panel+V(.02f*s,y,0),{.009f,.009f,.118f},0,red,Metal);
        }
    }
    FitLayer(g.mesh,style,look,true);
    return std::move(g.mesh);
}

Mesh BuildCrew(bool detailed,Style style,const Appearance::Look& look){
    auto mesh=Build(detailed,style);
    if(style!=Style::Man && style!=Style::Woman)return mesh;
    // The legacy bake has a closed shell behind its lens. Replace that
    // joint alone, retaining the authored sleeve split and index order.
    std::erase_if(mesh.indices,[&](unsigned i){return mesh.vertices[i].joint==float(Head);});
    // The baked shell decimates each band independently. Match the cloth
    // underlay to the sleeve, and bridge the collar with a continuous seal.
    for(auto& v:mesh.vertices){
        const int joint=int(v.joint);
        bool collar=joint==Body && v.position.y>1.55f && std::hypot(v.position.x,v.position.z)<.17f;
        bool sleeve=(joint==ArmX || joint==ArmNegX) && v.position.y<1.423f && v.position.y>1.26f;
        if(!collar && !sleeve)continue;
        if((v.color.x>.56f && v.color.y<.14f) || (v.color.x<.06f && v.color.y>.24f && v.color.z>.28f))
            v.color=collar?graphite:white;
    }
    if(detailed){
        Suit c(style);
        // Roll the upper seal inward until it seats behind the helmet.
        // Cover the old faceted socket without a flat cap across the neck.
        c.loft(9,44,graphite,Matte,[](int i,int,float angle){
            constexpr float r[]={.147f,.166f,.169f,.173f,.174f,.170f,.149f,.123f,.102f};
            constexpr float y[]={1.536f,1.55f,1.572f,1.582f,1.598f,1.604f,1.612f,1.628f,1.65f};
            return V(r[i]*std::cos(angle),y[i],r[i]*std::sin(angle));
        },false);
        c.cylinder({0,1.565f,0},{0,1.58f,0},.175f,rim,44,Metal);
        c.cylinder({0,1.59f,0},{0,1.596f,0},.175f,grey,44,Metal);
        for(float s:{-1.f,1.f}){
            c.joint=s>0?ArmX:ArmNegX;
            const V shoulder(.29f*s,1.48f,0),elbow(.34f*s,1.16f,0);
            const auto axis=glm::normalize(shoulder-elbow);
            const auto across=glm::cross(axis,Z);
            const float size=style==Style::Woman?.855f:1.f;
            // A continuous woven cuff covers the old decimated stripes.
            c.loft(5,20,ivory,Fabric,[&](int i,int,float a){
                const float height[]={-.215f,-.211f,-.165f,-.092f,-.088f};
                const float radius[]={.078f,.100f,.103f,.107f,.087f};
                return shoulder+axis*height[i]+size*radius[i]*(across*std::cos(a)+1.08f*Z*std::sin(a));
            },false);
            c.cylinder(shoulder-.154f*axis,shoulder-.13f*axis,.115f*size,graphite,20,Matte);
        }
        for(unsigned i:c.mesh.indices)mesh.indices.push_back(unsigned(mesh.vertices.size())+i);
        mesh.vertices.insert(mesh.vertices.end(),c.mesh.vertices.begin(),c.mesh.vertices.end());
    }
    TailorSuit(mesh,style,look);
    FitLayer(mesh,style,look,true);
    auto head=Wearable(detailed,style,Part::UnderHelmet,look);
    for(unsigned i:head.indices)mesh.indices.push_back(unsigned(mesh.vertices.size())+i);
    mesh.vertices.insert(mesh.vertices.end(),head.vertices.begin(),head.vertices.end());
    return mesh;
}

namespace {
// Reuse the same rest guides as the simulated groom. A joined hem substitutes
// for the bob layers. A single swept tube replaces each plait or ponytail.
void DistantLocks(Suit& g,unsigned cut,const Appearance::Look& look){
    using namespace CrewGroom;
    const V hair=HairTint(g.style,look);
    const auto first=g.mesh.vertices.size();
    if(cut==4 || cut==5 || cut==10)return; // Short styles follow the fitted scalp.
    if(cut==7){
        if(!Appearance::FullHat(look))for(float side:{-1.f,1.f})
            g.oval(PuffCenter(side),PuffRadius,hair,9,6,8);
    }
    const auto guides=CrewGroom::Build(g.style==Style::Woman,false,cut);
    std::vector<const Guide*> hem;
    for(const auto& guide:guides){
        const auto& path=guide.rest;
        if(guide.bundle==Bundle::Hem || guide.bundle==Bundle::Lining){
            hem.push_back(&guide);
        }else if(guide.bundle==Bundle::Pony || guide.bundle==Bundle::Braid){
            const bool pony=guide.bundle==Bundle::Pony;
            g.loft(Nodes,6,hair,8,[&](int i,int,float a){
                const float t=float(i)/(Nodes-1);
                const auto tangent=glm::normalize(path[std::min(i+1,Nodes-1)]-path[std::max(0,i-1)]);
                const auto up=glm::normalize(glm::cross(tangent,X));
                const auto right=glm::cross(up,tangent);
                const float taper=1.f-.65f*glm::smoothstep(.63f,1.f,t);
                const float r=guide.width*taper*(pony?.5f:.46f-.12f*t);
                return path[i]+r*(std::cos(a)*right-std::sin(a)*up);
            });
        }
    }
    // Each side of the bob is ordered from temple to nape. Reverse the
    // second set to stitch the back, leaving both temples free.
    std::reverse(hem.begin()+hem.size()/2,hem.end());
    for(size_t j=0;j<hem.size();j+=2)for(int k=0;k<Nodes;++k){
        const auto p=hem[j]->rest[k];
        const V n=glm::normalize(V(p.x,p.y-1.756f,p.z));
        const auto d=g.vertex(p+.005f*n,n,hair,8);
        if(k && j)g.mesh.indices.insert(g.mesh.indices.end(),{d-Nodes-1,d-1,d,d-Nodes-1,d,d-Nodes});
    }
    for(size_t i=first;i<g.mesh.vertices.size();++i){
        auto& v=g.mesh.vertices[i];
        auto& p=v.position;
        v.color*=HairPattern(look[Appearance::HairColor],p);
        if(!Appearance::FullHat(look))continue;
        if(cut==2 || (cut==9 && g.style==Style::Woman))
            p.y-=.064f*glm::smoothstep(.082f,.126f,-p.z)*glm::smoothstep(1.61f,1.79f,p.y);
        const float under=glm::smoothstep(1.764f,1.80f,p.y);
        p.x*=1.f-.30f*under;
        p.z*=1.f-.22f*under;
        p.y-=.41f*under*(p.y-1.77f);
    }
}
}

namespace {
// Tint in bind space so the same patch follows the wearer's proportions
// and bends with the skin, even when the outfit changes.
void BodyBruises(Mesh& mesh,const Appearance::Look& look,bool woman,V skin){
    const unsigned torso=look[Appearance::TorsoBruises],arms=look[Appearance::ArmBruises],
                   legs=look[Appearance::LegBruises];
    if(!look[Appearance::Mode] || !(torso || arms || legs))return;
    const auto patch=[](V& color,V p,V center,V radii,unsigned level){
        const float strength=float(level&7)/7.f;
        if(strength==0)return;
        V d=(p-center)/(radii*(.74f+.26f*strength));
        d.y+=.23f*d.x;
        const float r2=glm::dot(d,d);
        if(r2>1.32f)return;
        const float variation=std::sin(4.1f*d.x+3.6f*d.z)*std::cos(4.6f*d.y-1.7f*d.x);
        const float depth=1.f-glm::smoothstep(.025f,1.f,r2*(1.f+.22f*variation));
        // A warm, diffuse rim around a cooler centre. Modulate the wearer's
        // own complexion so faded marks retain the underlying skin tone.
        const V brown(.81f,.61f,.42f),indigo(.22f,.32f,.68f),purple(.47f,.17f,.55f);
        const V core=glm::mix(indigo,purple,.54f+.34f*variation);
        const V tint=glm::mix(brown,core,depth*glm::smoothstep(.06f,.81f,strength));
        color=glm::mix(color,color*tint,.84f*strength*depth);
    };
    for(auto& v:mesh.vertices){
        const int joint=int(v.joint);
        if(joint==Head)continue;
        // Bare knees and thighs retain their fractional bend tags. The
        // legwear cut gives only exposed vertices the exact skin albedo.
        const bool leg=joint>=ThighX && joint<=ShinNegX;
        if(v.material!=skinFinish && !(leg && v.color==skin &&
            (v.material==TrouserKnee || v.material==float(Fabric)+.125f)))continue;
        auto p=v.position;
        if(joint==Body){
            patch(v.color,p,{.026f,1.499f,.081f},{.057f,.036f,.035f},torso);
            patch(v.color,p,{-.085f,1.408f,-.12f},{.059f,.054f,.033f},torso);
            patch(v.color,p,{-.064f,1.162f,.104f},{.061f,.063f,.041f},torso>>3);
            patch(v.color,p,{.131f,1.10f,-.043f},{.044f,.052f,.046f},torso>>3);
        }else if(joint>=ArmX && joint<=ForearmNegX){
            const bool right=joint>=ArmNegX;
            const unsigned level=right?arms>>3:arms;
            p.x=std::abs(p.x);
            patch(v.color,p,{woman?.249f:.266f,right?1.098f:1.041f,right?.023f:.045f},
                  {.038f,.074f,.036f},level);
            patch(v.color,p,{woman?.238f:.259f,1.314f,-.012f},{.039f,.064f,.045f},level);
        }else if(leg){
            const bool right=joint>=ThighNegX;
            const unsigned level=right?legs>>3:legs;
            p.x=std::abs(p.x);
            patch(v.color,p,{.115f,right?.465f:.504f,.076f},{.049f,.068f,.035f},level);
            patch(v.color,p,{.17f,.665f,.037f},{.044f,.066f,.055f},level);
        }
    }
}
}

// The pod shows the fitted thermal layer on its own. Use the pressure
// suit's joint order and vertical landmarks, but bring the limbs in to
// their natural resting width without the rigid arm and hip bearings.
Mesh BuildUnderlayer(Style style,int* baseIndexCount,const Appearance::Look& look,bool detailed,unsigned cut){
    if(style!=Style::Man && style!=Style::Woman)return {};
    Suit g(style);
    g.distantLOD=!detailed;
    if(!detailed){
        g.mesh.vertices.reserve(4600);
        g.mesh.indices.reserve(24000);
    }
    const bool woman=style==Style::Woman;
    const V knit(.088f,.153f,.212f),stretch(.025f,.043f,.073f),storm(.048f,.081f,.122f);
    const V trim=woman?V(.046f,.664f,.673f):V(.99f,.341f,.061f);
    const V yoke(.55f,.61f,.64f);
    struct Ring{float y,x,rx,rz,z=0;};
    // A narrow contrast tape follows the edge of the yoke. Its contour,
    // including the centre dip, is sewn into the same surface as the knit.
    constexpr Ring torso[]={
        {1.034f,0,.157f,.107f},{1.041f,0,.171f,.117f},{1.045f,0,.171f,.117f},
        {1.087f,0,.166f,.114f},{1.092f,0,.166f,.114f},{1.096f,0,.158f,.109f},
        {1.108f,0,.16f,.111f,.003f},{1.13f,0,.157f,.111f,.007f},
        {1.174f,0,.155f,.109f,.01f},{1.223f,0,.16f,.111f,.006f},
        {1.276f,0,.172f,.117f,-.001f},{1.321f,0,.181f,.122f,-.008f},
        {1.36f,0,.186f,.126f,-.012f},{1.395f,0,.188f,.126f,-.014f},
        {1.415f,0,.188f,.124f,-.015f},{1.42f,0,.188f,.123f,-.015f},
        {1.437f,0,.187f,.12f,-.016f},{1.441f,0,.187f,.119f,-.016f},
        {1.476f,0,.186f,.109f,-.015f},{1.506f,0,.181f,.095f,-.014f},
        {1.531f,0,.132f,.085f,-.012f},{1.546f,0,.09f,.084f,-.01f},
        {1.552f,0,.085f,.083f,-.011f},{1.557f,0,.082f,.082f,-.012f},
        {1.579f,0,.076f,.075f,-.012f},{1.584f,0,.075f,.074f,-.011f},
        {1.594f,0,.074f,.072f,-.01f},{1.597f,0,.07f,.07f,-.01f}};
    const bool bare=OpenCollar(look);
    const int width=bare?(detailed?faceSegments:farFaceSegments):(detailed?80:16);
    const int bodice=Bodice(look);
    const bool sleeveless=bodice>=Appearance::Brassiere;
    const FittedBodice fitted{woman,bodice};
    const int span=sleeveless?FittedBodice::rows:bare?37:int(std::size(torso));
    std::array<float,faceSegments> neckline{};
    // Cut the shirt, seam, clavicles and lower neck from one continuous
    // surface. Its last ring shares the head's angular parameterization.
    g.loft(span,width,knit,Fabric,[&](int i,int j,float a){
        a+=.56f*std::cos(a);
        float x=std::cos(a),z=std::sin(a);
        if(sleeveless)return fitted.Point(i,x,z);
        Ring p=torso[std::min(i,int(std::size(torso))-1)];
        const bool upper=bare && i>=15;
        if(upper){
            // Measure the opening across the actual chest, which narrows
            // rapidly over the shoulders. A fixed angular cut squares off
            // the seam when the fabric turns up towards the throat.
            const bool round=bodice==1;
            const float low=look[Appearance::Bottom]==flaredDress?1.479f:round?1.501f:1.429f;
            const float high=1.542f-.005f*std::max(0.f,z);
            // Solve once per meridian, reusing the seam along its rows.
            if(i==15 && z>0){
                float l=low,h=high;
                for(int step=0;step<10;++step){
                    const float mid=(l+h)*.5f;
                    const float radius=.187f-.006f*glm::smoothstep(1.439f,1.506f,mid)
                        -.091f*glm::clamp((mid-1.506f)/.040f,0.f,1.f);
                    const float u=std::min(1.f,std::abs(x)*radius/.095f);
                    if(mid<glm::mix(low,high,round?u*u:u))l=mid;else h=mid;
                }
                neckline[j]=(l+h)*.5f;
            }
            const float line=z>0?neckline[j]:high;
            const float begin=1.415f-.028f*z*z;
            const float y=i<=20?glm::mix(begin,line-.009f,(i-14)/6.f):
                i==21?line-.0075f:i==22?line-.0015f:i==23?line:glm::mix(line,1.546f,float(i-23)/(span-24));
            int k=14;
            auto height=[&](int j){
                return torso[j].y-.028f*(1.f-glm::smoothstep(1.44f,1.53f,torso[j].y))*z*z;
            };
            while(k<20 && height(k+1)<y)++k;
            const auto& a0=torso[k];const auto& a1=torso[k+1];
            const float t=glm::clamp((y-height(k))/(height(k+1)-height(k)),0.f,1.f);
            p={y,0,glm::mix(a0.rx,a1.rx,t),glm::mix(a0.rz,a1.rz,t),glm::mix(a0.z,a1.z,t)};
        }
        const float fit=woman?.871f+.024f*glm::smoothstep(1.21f,1.36f,p.y)
                       +.072f*glm::smoothstep(1.51f,1.55f,p.y)
                       +.098f*(1.f-glm::smoothstep(1.035f,1.17f,p.y)):1.f;
        // Keep the back and abdomen on separate curves. Shape the chest
        // around the actual seam height so the zip runs over a smooth arc.
        const float dip=glm::smoothstep(1.23f,1.415f,p.y)*(1.f-glm::smoothstep(1.44f,1.53f,p.y));
        const float y=p.y-(upper?0.f:.028f*dip*z*z);
        const float chest=glm::smoothstep(1.23f,1.353f,y)*(1.f-glm::smoothstep(1.353f,1.49f,y));
        const float rise=chest*std::max(0.f,z)*(woman?.034f:.015f)*(1.f-.17f*std::cos(6*x));
        const float depth=woman?.935f+.065f*(1.f-glm::smoothstep(1.087f,1.16f,p.y)):1.f;
        const float fold=i==6?.0035f*std::cos(5*a):upper && (i==21 || i==22)?.0029f:0.f;
        V point((p.rx*fit+fold)*x,y,p.z+(p.rz+fold)*z*depth+rise);
        if(!bare && i>21)
            point.y-=(bodice>=4?.031f:.023f)*glm::smoothstep(1.546f,1.597f,y)
                     *(.35f+.65f*std::max(z,0.f));
        // Round the deltoid into the slope of the shoulder instead of
        // leaving a ledge where the arm turns beneath the shirt.
        point.y-=.012f*glm::smoothstep(.113f,.18f,std::abs(point.x))*glm::smoothstep(1.434f,1.515f,y);
        if(upper && i>=23){
            const float u=std::abs(point.x);
            const float ridge=(y-1.520f-.13f*u)/.010f;
            const float hollow=(y-1.533f)/.013f;
            point.z+=std::max(0.f,z)*(.0032f*std::exp(-ridge*ridge)*glm::smoothstep(.009f,.038f,u)-
                .0039f*std::exp(-hollow*hollow-2100*u*u));
        }
        return point;
    },!bare);
    const auto dye=Uniform(look,false);
    const auto skin=CrewSkin(woman,look);
    for(int i=0;i<span;++i)for(int j=0;j<width;++j){
        auto& v=g.mesh.vertices[i*width+j];
        if(sleeveless){fitted.Finish(v,i,skin,dye);continue;}
        if(bare && i>=21){
            v.material=i>=23?float(skinFinish):float(Matte);
            // A turned knit binding has a brighter rolled edge, followed
            // by a short contact shadow where the fabric meets the skin.
            if(i>=23)v.color=skin*(i==23?.79f:i==24?.956f:1.f);
            else v.color=glm::mix(dye.shade,dye.cloth,i==21?.13f:.46f);
            continue;
        }
        const float y=torso[i].y,x=std::abs(v.position.x);
        if(x>torso[i].rx*(woman?.587f:.695f))v.color=storm;
        if(i<=4)v.color=i==2 || i==3?graphite:seal;
        if(i==6)v.color*=.78f;
        if(i==15 || i==16 || i==25 || i==26)v.color=trim;
        else if(i>=17)v.color=i<=21?yoke:stretch;
        if(v.position.z>0 && x<.005f && y>=1.1f)v.color=seal;
    }
    // Closure and rubberised waist tab.
    if(!bare && !bodice){
        const auto collar=glm::normalize(V(0,1,-.31f));
        g.box({0,1.559f,woman?.064f:.068f},{.014f,.024f,.008f},.003f,rim,Metal,
              glm::mat3(X,collar,glm::cross(X,collar)));
    }
    if(!sleeveless && look[Appearance::Bottom]<Appearance::Briefs){
        g.box({0,1.066f,.115f},{.081f,.032f,.01f},.004f,storm,Matte);
        g.box({0,1.066f,.12f},{.035f,.009f,.002f},0,rim,Metal);
    }
    g.joint=Head;
    const unsigned faceStart=unsigned(g.mesh.vertices.size());
    CrewFace(g,woman,detailed,false,look,cut);
    if(!detailed && ((woman && cut) || cut==9))DistantLocks(g,cut,look);
    if(bare){
        const unsigned collarStart=(span-1)*width;
        for(unsigned i=0;i<unsigned(width);++i){
            const unsigned next=(i+1)%width;
            const unsigned a=collarStart+i,b=faceStart+i;
            const unsigned c=collarStart+next,d=faceStart+next;
            g.mesh.indices.insert(g.mesh.indices.end(),{a,b,c,c,b,d});
            auto& lower=g.mesh.vertices[a];auto& upper=g.mesh.vertices[b];
            const V across=g.mesh.vertices[c].position-lower.position;
            const auto normal=glm::normalize(glm::cross(upper.position-lower.position,across));
            lower.normal=glm::normalize(lower.normal+normal);
            upper.normal=glm::normalize(upper.normal+normal);
        }
    }

    // Preserve the original joint and garment rings while interpolating the
    // long spans between them. Use tangents in metres for uneven spacing.
    const auto refine=[](const auto& rings,float low,float high){
        std::vector<Ring> rows;
        rows.reserve(64);
        for(size_t k=0;k<std::size(rings);++k){
            const auto& a=rings[k];
            rows.push_back(a);
            if(a.y<low || a.y>=high || !k || k+2>=std::size(rings))continue;
            if(a.y==1.17f)continue; // Preserve the strip spanning the elbow joint.
            const auto& b=rings[k+1];
            const auto& prev=rings[k-1];
            const auto& next=rings[k+2];
            const float dy=b.y-a.y;
            const int count=int(std::ceil(dy/(a.y>=.379f && a.y<.584f?.012f:.021f)));
            for(int j=1;j<count;++j){
                const float t=float(j)/count,s=1.f-t;
                auto curve=[&](float Ring::*field){
                    const float m0=(b.*field-prev.*field)/(b.y-prev.y);
                    const float m1=(next.*field-a.*field)/(next.y-a.y);
                    return glm::mix(a.*field,b.*field,t*t*(3.f-2.f*t))+dy*t*s*(s*m0-t*m1);
                };
                rows.push_back({a.y+dy*t,curve(&Ring::x),curve(&Ring::rx),curve(&Ring::rz),curve(&Ring::z)});
            }
        }
        return rows;
    };
    CivilianLegwear legs(g,look);
    for(int i=0;i<2;++i){
        const float s=i?-1.f:1.f,arm=woman?.89f:1.f,leg=woman?.94f:1.f;
        const float shoulder=woman?.157f:.176f;
        const float elbow=woman?.209f:.222f;
        const float wrist=woman?.245f:.249f;
        // One uninterrupted sleeve covers both joints. Bend the elbows
        // slightly and let the hands rest just ahead of the thighs.
        const Ring sleeve[]={
            {.913f,wrist,.033f,.037f,.053f},{.917f,wrist,.034f,.038f,.052f},
            {.941f,wrist-.002f,.035f,.039f,.046f},{.945f,wrist-.002f,.035f,.039f,.045f},
            {.958f,wrist-.003f,.035f,.039f,.042f},{.962f,wrist-.003f,.034f,.038f,.04f},
            {.977f,wrist-.005f,.035f,.04f,.034f},{1.041f,elbow+.017f,.043f,.047f,.01f},
            {1.098f,elbow+.007f,.048f,.051f,-.01f},{1.139f,elbow+.002f,.045f,.048f,-.024f},
            {1.156f,elbow,.042f,.047f,-.032f},{1.17f,elbow,.042f,.048f,-.034f},
            {1.2f,elbow-.001f,.043f,.051f,-.027f},{1.266f,elbow-.009f,.052f,.063f,-.017f},
            {1.319f,elbow-.016f,.054f,.067f,-.015f},{1.355f,shoulder+.025f,.053f,.065f,-.018f},
            {1.36f,shoulder+.025f,.054f,.065f,-.018f},{1.38f,shoulder+.02f,.056f,.07f,-.018f},
            {1.385f,shoulder+.019f,.057f,.071f,-.018f},{1.427f,shoulder+.009f,.065f,.078f,-.019f},
            {1.454f,shoulder,.068f,.081f,-.019f},{1.470f,shoulder-.003f,.067f,.079f,-.019f},
            {1.483f,shoulder-.007f,.064f,.074f,-.018f},{1.496f,shoulder-.012f,.058f,.066f,-.017f},
            {1.507f,shoulder-.021f,.050f,.055f,-.016f},{1.516f,shoulder-.032f,.041f,.044f,-.015f},
            {1.522f,shoulder-.042f,.031f,.034f,-.014f},{1.526f,shoulder-.059f,.013f,.018f,-.013f}};
        auto first=g.mesh.vertices.size();
        g.joint=ArmX+2*i;
        // A bare wrist and the palm share one surface. The cuff still
        // overlaps a separate hand on jackets and long-sleeved shirts.
        const bool bareWrist=ShortSleeves(look);
        const Ring palm[]={{.804f,0,.013f,.028f,.019f},{.828f,.003f,.019f,.043f,.018f},
            {.851f,.005f,woman?.0215f:.0185f,.046f,.014f},{.882f,.002f,.024f,.042f,.004f},
            {.904f,0,.023f,.032f,-.012f},bareWrist?Ring{.934f,-.004f,.026f,.031f,-.029f}
                                                 :Ring{.922f,0,.023f,.028f,-.022f}};
        const auto handPoint=[&](const Ring& p,float a){
            const float x=s*p.x+p.rx*std::cos(a),z=p.z+p.rz*std::sin(a);
            return V(s*wrist+arm*(.924f*x-.383f*s*z),p.y,.075f+arm*(.383f*s*x+.924f*z));
        };
        const Ring* armRows=sleeve;
        int armCount=int(std::size(sleeve));
        if(woman && detailed){
            static const auto closeSleeve=refine(sleeve,.977f,1.454f);
            armRows=closeSleeve.data();
            armCount=int(closeSleeve.size());
        }
        const int armSides=detailed?40:8;
        g.loft(armCount,armSides,knit,Fabric,[&](int k,int,float a){
            // Undo the palm's 22.5 degree phase shift at the seam.
            if(bareWrist && k<int(std::size(palm)))return handPoint(palm[k],a-s*.39269908f);
            const auto& r=armRows[k];
            const float outer=s*std::cos(a);
            const float slope=glm::smoothstep(1.438f,1.53f,r.y);
            const float bend=.006f*std::max(0.f,outer)*std::sin(2*a+s)*glm::smoothstep(1.385f,1.45f,r.y);
            return V(s*r.x+arm*r.rx*std::cos(a),r.y-.013f*slope,
                     r.z+arm*r.rz*std::sin(a)+bend);
        },false);
        for(int k=0;k<armCount;++k)for(int j=0;j<armSides;++j){
            auto& v=g.mesh.vertices[first+k*armSides+j];
            const auto& r=armRows[k];
            if(r.y<=1.17f)v.joint=float(ForearmX+2*i);
            if(k<6)v.color=k==3 || k==4?trim:seal;
            else if(r.y>=1.36f && r.y<=1.38f)v.color=i==0?trim:stretch;
            else if(r.y>=1.470f)v.color=yoke;
            else if(r.y>=1.385f)v.color=grey;
            else if(v.position.x*s<r.x)v.color=stretch;
            else if(r.y<1.266f)v.color=storm;
        }
        // Share both end rings with the sleeve. Separate flat caps would
        // keep the upper arm's transform at the wrist and split apart
        // when the jacket's thickness offsets vertices along their normals.
        for(int k:{0,armCount-1}){
            const unsigned edge=unsigned(first)+k*armSides;
            const auto& rimVertex=g.mesh.vertices[edge];
            g.joint=int(rimVertex.joint);
            V centre(0);
            for(int j=0;j<armSides;++j)centre+=g.mesh.vertices[edge+j].position;
            const unsigned cap=g.vertex(centre/float(armSides),k?Y:-Y,rimVertex.color,Fabric);
            for(int j=0;j<armSides;++j){
                unsigned a=edge+j,b=edge+(j+1)%armSides;
                if(k)std::swap(a,b);
                g.mesh.indices.insert(g.mesh.indices.end(),{cap,a,b});
            }
        }
        // Soft gloves. Rotate the palm so the separate fingers and bent
        // thumb read in silhouette, with the little finger nearest the hip.
        auto glove=[&](std::initializer_list<Ring> rings,V color){
            g.joint=ForearmX+2*i;
            g.loft(int(rings.size()),detailed?12:6,color,Fabric,[&](int k,int,float a){
                return handPoint(rings.begin()[k],a);
            });
        };
        if(!bareWrist){
            g.joint=ForearmX+2*i;
            g.loft(int(std::size(palm)),detailed?12:6,graphite,Fabric,[&](int k,int,float a){
                return handPoint(palm[k],a);
            });
        }
        auto& digits=g.mesh.digits[i];
        digits.first=unsigned(g.mesh.vertices.size());
        if(!detailed){
            // One tapered volume follows the knuckle curl. The thumb
            // stays separate to preserve the silhouette of the hand.
            const float tip=woman?.732f:.725f;
            glove({{tip,-.027f,.005f,.012f,.024f},{tip+.016f,-.019f,.009f,.034f,.020f},
                   {.777f,-.009f,.010f,.040f,.016f},{.811f,0,.012f,.042f,.016f},
                   {.831f,.004f,.012f,.042f,.016f}},storm);
        }else for(int finger=0;finger<4;++finger){
            constexpr float ends[]={.754f,.734f,.725f,.735f};
            const float z=-.015f+.021f*finger,t=ends[finger]+(woman?.007f:0.f);
            const float curl=.037f-.005f*finger;
            glove({{t,-curl,.003f,.0035f,z*1.09f},{t+.003f,-curl+.001f,.006f,.006f,z*1.09f},
                   {t+.008f,-curl+.004f,.0078f,.008f,z*1.09f},
                   {t+.022f,-curl*.56f,.0085f,.009f,z*1.08f},
                   {std::min(t+.035f,.790f),-curl*.37f,.009f,.0094f,z*1.055f},
                   {finger==0?.799f:.795f,-.005f,.009f,.009f,z*1.04f},
                   {.811f,0,.01f,.01f,z},{.831f,.004f,.011f,.011f,z}},storm);
        }
        digits.thumb=unsigned(g.mesh.vertices.size());
        // The fleshy base of the thumb sweeps back into the wrist. Bury
        // the end cap within the palm even when the thumb is opposed.
        glove({{.799f,-.027f,.003f,.0035f,.069f},{.803f,-.027f,.008f,.0085f,.07f},
               {.811f,-.026f,.011f,.012f,.071f},{.821f,-.025f,.0105f,.0115f,.07f},
               {.83f,-.024f,.012f,.0135f,.068f},{.841f,-.023f,.012f,.013f,.063f},
               {.853f,-.019f,.0145f,.015f,.053f},{.866f,-.013f,.019f,.019f,.042f},
               {.878f,-.007f,.021f,.02f,.028f},{.888f,-.003f,.018f,.017f,.016f},
               {.898f,0,.009f,.008f,.006f}},graphite);
        digits.end=unsigned(g.mesh.vertices.size());

        // Form the seat and trouser legs from one cut. The inside seam
        // opens at the saddle, then each leg describes half of the pelvis.
        // No spherical joint or extra cap is exposed at the hip or knee.
        static constexpr Ring cutRows[]={
            {.115f,.145f,.038f,.049f},{.17f,.144f,.04f,.049f},
            {.184f,.144f,.042f,.053f},{.196f,.144f,.041f,.05f},
            {.209f,.143f,.042f,.053f},{.257f,.139f,.046f,.056f,-.006f},
            {.331f,.13f,.056f,.069f,-.014f},{.379f,.124f,.059f,.071f,-.012f},
            {.426f,.119f,.056f,.064f,0},{.458f,.116f,.053f,.061f,.009f},
            {.489f,.113f,.053f,.061f,.0145f},{.511f,.112f,.055f,.063f,.0175f},
            {.532f,.111f,.056f,.064f,.0175f},{.548f,.11f,.057f,.0655f,.016f},
            {.566f,.109f,.06f,.068f,.015f},{.584f,.108f,.063f,.071f,.014f},
            {.644f,.104f,.071f,.084f,.01f},{.704f,.101f,.078f,.093f,.007f},
            {.765f,.097f,.084f,.1f,.002f},{.793f,.095f,.086f,.103f,-.001f},
            {.821f,.093f,.088f,.106f,-.005f},{.845f,.092f,.09f,.109f,-.009f},
            {.866f,.091f,.091f,.111f,-.012f},
            {.878f,0,.183f,.115f,-.014f},{.895f,0,.183f,.121f,-.016f},
            {.917f,0,.183f,.127f,-.016f},{.945f,0,.181f,.129f,-.013f},
            {.978f,0,.177f,.125f,-.006f},{1.017f,0,.169f,.116f,-.001f},
            {1.041f,0,.162f,.111f},{1.06f,0,.151f,.105f}};
        static const auto closeRows=refine(cutRows,.257f,.845f);
        const Ring* trouser=detailed?closeRows.data():cutRows;
        const int rows=int(detailed?closeRows.size():std::size(cutRows));
        constexpr float saddle=.866f;
        const int n=detailed?32:10;
        auto pantPoint=[&](int row,int j){
            const Ring& r=trouser[row];
            const float a=pi*(2.f*j/n-1.f);
            const float spread=woman?1.f+.046f*glm::smoothstep(.52f,.867f,r.y)
                                      *(1.f-glm::smoothstep(.93f,1.045f,r.y)):1.f;
            if(r.y>saddle){
                // Open the two inner seams gradually into a single hip
                // ellipse. Both sides meet along the same front/back arc.
                const float join=glm::smoothstep(.866f,.94f,r.y);
                const float side=std::cos(.5f*a);
                const float x=(j==0 || j==n)?0.f:r.rx*spread*glm::mix(side*side,side,join);
                const float depth=std::sin(a*glm::mix(1.f,.5f,std::sqrt(join)));
                return V(s*x,r.y,r.z+s*r.rz*depth);
            }
            const float flex=glm::smoothstep(.19f,.49f,r.y)*(1.f-glm::smoothstep(.52f,.86f,r.y));
            const float fit=glm::mix(leg,1.f,glm::smoothstep(.49f,.82f,r.y));
            const float knee=flex*glm::smoothstep(.421f,.50f,r.y)*(1.f-glm::smoothstep(.50f,.59f,r.y));
            const float depth=s*std::sin(a);
            const float front=std::max(0.f,depth),back=std::max(0.f,-depth);
            // Both knees share the same fore-aft pivot. Leave room for the
            // tendons behind it and keep the kneecap on the front only.
            const float hollow=glm::smoothstep(.38f,.49f,r.y)*(1.f-glm::smoothstep(.51f,.635f,r.y));
            return V(s*spread*(r.x+r.rx*fit*std::cos(a)),r.y,
                     r.z+r.rz*fit*depth-.013f*hollow*back*back+.008f*knee*front*front*front);
        };
        for(int k=0;k<rows;++k){
            // Both inseams must meet on the same rigid pelvic transform.
            // Blend the last few thigh rings into it in the civilian rig.
            const float height=trouser[k].y;
            g.joint=height<saddle?(height<.49f?ShinX:ThighX)+2*i:Body;
            for(int j=0;j<=n;++j){
                const auto p=pantPoint(k,j);
                V along=pantPoint(std::min(k+1,rows-1),j)-pantPoint(std::max(k-1,0),j);
                V across=pantPoint(k,j+1)-pantPoint(k,j-1);
                if(height==saddle && (j==0 || j==n))along=Y;
                if(height>saddle && (j==0 || j==n))across=s*(j==0?X:-X);
                const float outward=s*p.x/(trouser[k].x+trouser[k].rx);
                V color=stretch;
                if(height>=.458f && height<=.532f && p.z>.02f)color=storm;
                const V panel=height<.458f || (height>=.584f && height<=.704f)?knit:storm;
                color=glm::mix(color,panel,glm::smoothstep(.68f,.8f,outward));
                if(height>=.584f && height<=saddle && j==n/2)color=trim;
                if(height==.196f || height==.548f)color*=.65f;
                const bool crotch=height==saddle && (j==0 || j==n);
                const unsigned d=g.vertex(p,crotch?-Y:glm::normalize(glm::cross(along,across)),color,Fabric);
                // Tag the fitted cloth only. Cargo pockets stay rigid even
                // where they overlap the lower edge of the transition.
                if(height>.257f && height<=.68f)
                    g.mesh.vertices[d].material=TrouserKnee;
                else if(height>.68f && height<.97f)g.mesh.vertices[d].material=float(Fabric)+.125f;
                if(k && j)g.mesh.indices.insert(g.mesh.indices.end(),{d-n-2,d-1,d-n-1,d-n-1,d-1,d});
            }
        }

        legs.Record(i,rows,n);
        if(legs.CustomFeet())continue;
        // A gently splayed toe box with layers of rubber, contrasting
        // midsole, knitted vamp and three instep straps in the shoe surface.
        constexpr Ring shoe[]={
            {0,0,.054f,.137f,.055f},{.008f,0,.059f,.145f,.055f},
            {.019f,0,.059f,.145f,.055f},{.022f,0,.059f,.145f,.055f},
            {.031f,0,.058f,.144f,.055f},{.034f,0,.056f,.142f,.054f},
            {.05f,0,.055f,.139f,.053f},{.064f,0,.053f,.129f,.048f},
            {.072f,0,.052f,.111f,.037f},{.079f,0,.051f,.106f,.032f},
            {.086f,0,.05f,.093f,.024f},{.093f,0,.049f,.088f,.021f},
            {.101f,0,.048f,.077f,.012f},{.108f,0,.047f,.072f,.01f},
            {.12f,0,.046f,.062f},{.15f,0,.045f,.057f},
            {.154f,0,.045f,.057f},{.164f,0,.046f,.058f},{.167f,0,.043f,.054f}};
        g.joint=BootX+i;
        first=g.mesh.vertices.size();
        const int shoeSides=detailed?24:10;
        g.loft(int(std::size(shoe)),shoeSides,seal,Fabric,[&](int k,int,float a){
            const auto& r=shoe[k];
            const float front=std::sin(a);
            const float z=leg*(r.z+r.rz*front);
            const float instep=1.f-glm::smoothstep(.076f,.138f,r.y);
            const float arch=glm::smoothstep(.015f,.055f,z)*(1.f-glm::smoothstep(.055f,.102f,z));
            const float rocker=.012f*glm::smoothstep(.121f,.201f,z)+.004f*glm::smoothstep(.052f,.090f,-z);
            const float x=leg*r.rx*std::cos(a)*(1.f+.26f*front*front+
                instep*(.085f*front-.12f*arch*std::max(0.f,-s*std::cos(a))));
            const float strap=(k==8 || k==10 || k==12)?.0032f*glm::smoothstep(.45f,.89f,front):0.f;
            return V(s*.145f+x+s*.138f*z,r.y+instep*(rocker+.004f*arch)+strap,z-.138f*s*x+strap);
        });
        for(int k=0;k<int(std::size(shoe));++k)for(int j=0;j<shoeSides;++j){
            auto& v=g.mesh.vertices[first+k*shoeSides+j];
            if(k<3)v.material=Matte;
            else if(k<=4)v.color=yoke;
            else if(k>=16)v.color=trim;
            else if(k>=7)v.color=knit;
            if(k>=8 && k<=13 && j*6>=shoeSides && j*3<=shoeSides)v.color=(k&1)?grey:seal;
        }
    }
    // The bun is the last index range. All other cuts share the same
    // head and clothing without drawing the bun under the new strands.
    TailorUnderlayer(g.mesh,style,look);
    legs.Finish();
    BodyBruises(g.mesh,look,woman,skin);
    if(baseIndexCount)*baseIndexCount=int(g.mesh.indices.size());
    if(woman && !Appearance::FullHat(look) && (detailed || !cut)){
        g.joint=Head;
        const V hair=HairTint(style,look);
        g.oval({0,1.772f,-.107f},{.055f,.053f,.048f},hair,24,14,8);
        g.oval({0,1.772f,-.105f},{.056f,.009f,.047f},hair*.53f,24,8,8);
    }
    FitLayer(g.mesh,style,look,false);
    return std::move(g.mesh);
}
