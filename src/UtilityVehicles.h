#pragma once
#include "VehicleBuilder.h"
#include "VehicleCockpit.h"

namespace Fleet {

// Each crawler has a continuous carcass. The cleats disappear at distance
// but the track outline and all four road wheels remain.
inline void AtlasCrawler(Builder& b, float side, float z, V amber, V steel, V dark)
{
    const V rubber(.029f,.035f,.042f);
    const V base(side * 1.255f, 0, z);
    // Two suspension contacts support one rigid belt assembly.
    const int slot=b.nextWheel;
    b.nextWheel+=2;
    b.section(slot,Motion::Track);
    const V half(.317f,0,0);
    const float bottom = b.detail ? .045f : 0;
    const V path[] = {
        {0,bottom,-.91f}, {0,bottom,.91f}, {0,.127f,1.156f},
        {0,.366f,1.355f}, {0,.56f,1.396f}, {0,.76f,1.325f},
        {0,.925f,1.14f}, {0,.977f,.92f}, {0,.977f,-.92f},
        {0,.925f,-1.14f}, {0,.76f,-1.325f}, {0,.56f,-1.396f},
        {0,.366f,-1.355f}, {0,.127f,-1.156f}
    };
    const int edgeCount = int(sizeof(path) / sizeof(path[0]));
    for (int i = 0; i < edgeCount; ++i) {
        V a = base + path[i], c = base + path[(i + 1) % edgeCount];
        b.quad(a-half, a+half, c+half, c-half, rubber, Rubber);
        const V pivot = base + V(0,.48f,0);
        b.tri(pivot-half, a-half, c-half, rubber, Rubber);
        b.tri(pivot+half, c+half, a+half, rubber, Rubber);
        if (!b.detail) continue;
        V along = glm::normalize(c-a), outward = glm::cross(V(1,0,0),along);
        glm::mat3 frame(V(1,0,0), -outward, along);
        const int teeth = int(glm::length(c-a) / .169f + .5f);
        const float pitch = glm::length(c-a) / float(teeth);
        for (int j = 0; j < teeth; ++j) {
            V link = a + along * ((j + .5f) * pitch);
            b.box(link + .012f*outward, {.329f,.019f,pitch*.44f}, dark, Metal, 0, frame);
            b.box(link + .035f*outward, {.294f,.010f,.025f}, steel, Metal, 0, frame);
            V pin = link + side * V(.332f,0,0);
            b.box(pin, {.012f,.023f,.033f}, steel, Metal, 0, frame);
        }
    }
    const V axle(side,0,0);
    b.box(base + V(-side*.365f,.67f,0), {.205f,.165f,.98f}, dark, Metal, .04f);
    for (int i = 0; i < 4; ++i) {
        const bool drive = i == 0 || i == 3;
        V hub = base + V(.311f*side,drive ? .499f : .405f,(i-1.5f)*.618f);
        b.section(slot,Motion::Roller,hub);
        b.tube(hub,hub + .034f*axle,.302f,dark,Metal,b.detail ? 20 : 10);
        b.tube(hub + .033f*axle,hub + .055f*axle,.243f,drive ? amber : steel,Paint,b.detail ? 20 : 8);
        b.tube(hub + .054f*axle,hub + .084f*axle,.112f,dark,Metal,10);
        if (!b.detail) continue;
        b.tube(hub + .083f*axle,hub + .099f*axle,.064f,steel,Metal,10);
        for (int h=0; h<8; ++h) {
            float t = h*.78539816f;
            V hole = hub + .055f*axle + V(0,.186f*glm::cos(t),.186f*glm::sin(t));
            b.tube(hole,hole+.005f*axle,.032f,dark,Matte,6);
        }
        V joint = base + V(side*.381f,.803f,(i-1.5f)*.463f);
        b.section(slot,Motion::Track);
        b.beam(hub + .068f*axle,joint,.027f,.048f,dark,Metal,.012f);
        b.tube(joint-.033f*axle,joint+.026f*axle,.061f,steel,Metal,10);
    }
    b.section(slot,Motion::Track);
    b.box(base + V(side*.35f,.838f,0), {.022f,.057f,.97f}, dark, Metal,.012f);
    b.section();
    b.box(base + V(0,1.106f,0), {.372f,.066f,1.442f}, amber, Paint,.035f);
    if (b.detail) {
        for (int i=-4; i<=4; ++i)
            b.box(base + V(0,1.178f,.31f*i), {.34f,.011f,.105f}, dark, Rubber);
        for (float end : {-1.f,1.f})
            b.box(base + V(side*.373f,1.107f,end*1.24f), {.009f,.023f,.076f}, {1,.34f,.045f}, Light);
    }
}

inline void Atlas(Builder& b)
{
    const V amber(.94f,.356f,.041f), steel(.405f,.477f,.512f), dark(.072f,.092f,.117f);
    const V white(.795f,.806f,.748f), blue(.061f,.198f,.284f), black(.016f,.023f,.029f);
    const V glazing(.032f,.115f,.157f), signal(1,.159f,.028f);
    b.box({0,.904f,0},{.89f,.312f,2.81f},dark,Metal,.094f);
    b.box({0,1.208f,-1.074f},{1.47f,.097f,1.873f},steel,Metal,.045f);
    b.box({0,1.165f,1.87f},{1.47f,.052f,1.077f},steel,Metal,.036f);
    b.box({0,1.309f,-1.082f},{1.425f,.023f,1.822f},dark,Rubber);
    for (float s : {-1.f,1.f}) {
        for (float end : {-1.f,1.f}) AtlasCrawler(b,s,end*1.493f,amber,steel,dark);
        b.box({s*1.488f,1.225f,-1.075f},{.04f,.07f,1.846f},dark,Metal);
        if (b.detail) {
            for (int i=0; i<9; ++i) {
                const float z = -2.76f + i*.416f;
                b.box({s*1.53f,1.244f,z},{.011f,.035f,.129f},i%2 ? white : amber,Paint);
                b.box({s*1.453f,1.319f,z},{.053f,.023f,.058f},steel,Metal);
            }
        }
    }

    // The cab windshield rakes back from the sill. Exposed side edges of
    // the window section are closed with matching trapezoids.
    b.box({0,1.545f,2.777f},{1.374f,.341f,.112f},amber,Paint,.058f);
    b.box({0,2.041f,.983f},{1.293f,.826f,.18f},amber,Paint,.071f);
    b.box({0,2.89f,1.689f},{1.392f,.057f,.903f},amber,Paint,.039f);
    b.box({0,1.868f,2.725f},{1.355f,.045f,.135f},dark,Rubber,.026f);
    Cockpit::ChildSeat(b,4,amber);
    Cockpit::Driver(b,4,amber);
    b.box({0,1.163f,2.956f},{1.413f,.158f,.114f},dark,Metal,.052f);
    b.box({0,1.56f,2.884f},{.664f,.154f,.025f},black,Rubber);
    b.beam({0,1.877f,2.777f},{0,2.861f,2.443f},.032f,.045f,amber,Paint);
    if (b.detail) {
        for (int i=-2;i<=2;++i)
            b.box({0,1.56f+i*.058f,2.915f},{.63f,.01f,.012f},steel,Metal);
        b.box({0,2.966f,1.49f},{.65f,.042f,.463f},white,Paint,.03f);
        for (int i=0;i<9;++i)
            b.box({0,3.008f,1.19f+.075f*i},{.51f,.006f,.018f},dark,Matte);
    }
    for (float s : {-1.f,1.f}) {
        const V A(1.282f*s,1.886f,2.776f), B(1.282f*s,2.854f,2.445f);
        const V C(A.x,A.y,1.151f), D(B.x,B.y,1.151f);
        const V E(0,A.y,A.z), F(0,B.y,B.z);
        b.box({1.3f*s,1.556f,2.556f},{.071f,.342f,.206f},amber,Paint,.034f);
        Cockpit::Window(b,E,F,B,A,dark,glazing);
        const V lower(A.x,A.y,2.35f),upper(B.x,B.y,2.35f);
        Cockpit::Window(b,A,B,upper,lower,dark,glazing);
        b.slidingDoor(s,1.31f);
        b.box({1.3f*s,1.556f,1.714f},{.071f,.342f,.636f},amber,Paint,.034f);
        Cockpit::Window(b,lower,upper,D,C,dark,glazing);
        b.section();
        b.beam(A,B,.063f,.063f,amber,Paint,.026f);
        b.beam(C,D,.058f,.058f,dark,Rubber);
        b.box({s*1.023f,1.567f,2.88f},{.254f,.139f,.05f},dark,Metal,.043f);
        b.box({s*1.023f,1.594f,2.933f},{.204f,.047f,.015f},{.91f,.97f,1},Light,.01f);
        b.box({s*1.01f,1.18f,-2.96f},{.248f,.079f,.022f},signal,Light);
        b.box({s*.976f,2.955f,1.13f},{.132f,.02f,.13f},dark,Metal,.014f);
        b.tube({s*.976f,2.971f,1.13f},{s*.976f,3.03f,1.13f},.089f,signal,Light,12);
        if (!b.detail) continue;
        b.slidingDoor(s,1.31f);
        b.beam({s*1.295f,1.875f,2.23f},{s*1.295f,2.85f,2.23f},.035f,.033f,dark,Metal);
        b.box({s*1.377f,1.585f,1.797f},{.012f,.208f,.461f},dark,Rubber,.01f);
        b.box({s*1.393f,1.585f,1.797f},{.014f,.186f,.438f},amber,Paint,.01f);
        b.box({s*1.42f,1.69f,1.529f},{.019f,.029f,.092f},dark,Metal,.013f);
        b.section();
        b.box({s*1.481f,1.314f,1.798f},{.119f,.028f,.482f},steel,Metal,.017f);
        for (float z : {1.24f,2.355f}) {
            V lo(s*1.365f,1.459f,z), hi(s*1.365f,1.873f,z);
            V offset(s*.12f,0,0);
            b.tube(lo,lo+offset,.019f,steel,Metal,8);
            b.tube(hi,hi+offset,.019f,steel,Metal,8);
            b.tube(lo+offset,hi+offset,.019f,steel,Metal,8);
        }
        for (float z : {1.12f,2.378f})
            b.tube({s*1.264f,2.865f,z},{s*1.264f,2.784f,z},.023f,steel,Metal,8);
        b.tube({s*1.264f,2.865f,1.11f},{s*1.264f,2.865f,2.39f},.022f,steel,Metal,8);
        b.tube({s*.753f,1.895f,2.79f},{s*.753f,1.93f,2.79f},.029f,dark,Metal,10);
        b.beam({s*.753f,1.914f,2.79f},{s*.448f,2.134f,2.681f},.014f,.014f,black,Rubber);
        b.beam({s*.168f,2.134f,2.681f},{s*1.061f,2.134f,2.681f},.015f,.015f,black,Rubber);
        b.ring({s*.956f,1.175f,3.035f},{1,0,0},.081f,.022f,amber,Paint);
        for (int i=0;i<5;++i) {
            float x = s*(.14f+.14f*i);
            b.beam({x,1.057f,3.073f},{x+s*.074f,1.261f,3.073f},.006f,.036f,amber,Paint);
        }
    }

    // Port-side tank with tapered shoulders, fill port and steel saddles.
    const V tank(-.605f,2.098f,0);
    const V Z(0,0,1);
    const int n = b.detail ? 32 : 12;
    b.tube(tank-2.46f*Z,tank+.31f*Z,.654f,blue,Paint,n);
    for (float s : {-1.f,1.f}) {
        V end = tank + (s<0 ? -2.46f : .31f)*Z;
        b.cone(end,end+s*.176f*Z,.654f,.532f,blue,Paint,n);
        b.cone(end+s*.176f*Z,end+s*.255f*Z,.532f,.307f,blue,Paint,n);
    }
    b.tube(tank-2.713f*Z,tank-2.769f*Z,.245f,dark,Metal,n);
    b.tube(tank-2.763f*Z,tank-2.818f*Z,.152f,steel,Metal,n);
    b.tube(tank-2.817f*Z,tank-2.853f*Z,.082f,signal,Paint,10);
    b.tube(tank+V(0,.62f,-1.08f),tank+V(0,.754f,-1.08f),.223f,dark,Metal,n);
    b.tube(tank+V(0,.751f,-1.08f),tank+V(0,.812f,-1.08f),.247f,steel,Metal,n);
    if (b.detail) {
        b.ring(tank-2.714f*Z,Z,.313f,.023f,white,Paint);
        b.ring(tank-2.865f*Z,Z,.161f,.017f,signal,Paint);
        for (int i=0;i<3;++i) {
            float t=i*2.0943951f;
            b.tube(tank-2.842f*Z,tank+V(.156f*glm::cos(t),.156f*glm::sin(t),-2.864f),.012f,signal,Paint,6);
        }
        for (float z : {-2.415f,-1.517f,-.618f,.26f}) {
            b.tube(tank+(z-.032f)*Z,tank+(z+.032f)*Z,.659f,white,Paint,n);
        }
        for (float x : {-1.349f,.148f}) {
            b.tube({x,1.566f,-2.91f},{x,1.566f,.581f},.041f,steel,Metal,10);
            b.tube({x,1.309f,-2.855f},{x,1.573f,-2.855f},.038f,steel,Metal,10);
        }
    }
    for (float z : {-2.12f,-.064f}) {
        b.box({tank.x,1.429f,z},{.728f,.126f,.118f},steel,Metal,.042f);
        b.tube(tank+(z-.085f)*Z,tank+(z+.085f)*Z,.672f,dark,Rubber,n);
        b.tube(tank+(z-.051f)*Z,tank+(z+.051f)*Z,.685f,amber,Paint,n);
        for (float s : {-1.f,1.f}) {
            V low(tank.x+.708f*s,1.415f,z), high(tank.x+.681f*s,2.104f,z);
            b.beam(low,high,.046f,.029f,amber,Paint);
            b.box(low+V(0,.232f,0),{.043f,.088f,.071f},steel,Metal,.013f);
        }
    }

    // Three interchangeable instrument cases seated on the starboard rail.
    // Carry the webbing over the lids and down to both deck anchors.
    const V strap(.933f,.255f,.027f);
    for (int i=0;i<3;++i) {
        const float z = -2.307f+i*1.145f;
        const float lid = i==1 ? 2.232f : 2.454f;
        b.box({.815f,(lid+1.311f)*.5f,z},{.546f,(lid-1.311f)*.5f,.525f},i==1 ? blue : white,Paint,.068f);
        b.box({.815f,lid-.088f,z},{.56f,.035f,.54f},dark,Rubber,.009f);
        b.box({.815f,lid,z},{.562f,.067f,.54f},steel,Metal,.032f);
        for (float s : {-1.f,1.f}) {
            float line = z+s*.342f;
            const float length = (lid-1.309f)*.5f;
            b.box({.815f,lid+.08f,line},{.578f,.014f,.043f},strap,Fabric);
            for (float x : {.239f,1.391f})
                b.box({x,lid+.088f-length,line},{.014f,length+.006f,.043f},strap,Fabric);
            b.box({1.391f,1.398f,line},{.064f,.092f,.073f},dark,Metal,.017f);
            if (!b.detail) continue;
            b.box({1.437f,1.444f,line},{.036f,.027f,.056f},steel,Metal,.016f);
            b.box({1.375f,lid-.087f,z+.162f*s},{.03f,.076f,.039f},steel,Metal,.011f);
            b.box({.815f,lid+.077f,z+.166f*s},{.418f,.018f,.039f},white,Paint,.01f);
            b.box({.815f,lid-.259f,z+.527f*s},{.176f,.062f,.011f},dark,Rubber);
            b.tube({.711f,lid-.237f,z+.546f*s},{.919f,lid-.237f,z+.546f*s},.017f,steel,Metal,8);
        }
        if (b.detail) {
            b.box({1.366f,lid-.352f,z},{.012f,.094f,.194f},dark,Matte);
            for (int h=0;h<=i;++h)
                b.box({1.381f,lid-.352f,z-.108f+h*.091f},{.006f,.057f,.027f},white,Paint);
            for (int h=0;h<5;++h)
                b.box({1.364f,1.569f,z-.212f+h*.106f},{.018f,.097f,.018f},steel,Metal);
        }
    }
}

inline void Scout(Builder& b)
{
    const V teal(.022f,.217f,.236f), mint(.155f,.862f,.545f), pearl(.846f,.868f,.834f);
    const V dark(.055f,.083f,.098f), black(.012f,.021f,.03f), steel(.418f,.508f,.549f);
    const V solar(.021f,.051f,.171f), optic(.017f,.214f,.324f), light(.708f,.96f,1);
    const V X(1,0,0),Y(0,1,0),Z(0,0,1);
    const int n=b.detail ? 18 : 8;

    // Sealed electronics tray and removable white upper shell.
    b.box({0,.561f,-.044f},{.422f,.092f,.961f},dark,Metal,.056f);
    b.box({0,.77f,-.337f},{.501f,.118f,.736f},teal,Paint,.075f);
    b.box({0,.869f,-.337f},{.516f,.029f,.74f},black,Rubber,.021f);
    b.box({0,.948f,-.337f},{.522f,.061f,.742f},pearl,Paint,.038f);
    b.box({0,.617f,.908f},{.37f,.052f,.018f},black,Matte,.017f);
    // Keep the sampling tools operational around a central, ride-on perch.
    b.box({0,.707f,.97f},{.362f,.136f,.055f},teal,Paint,.029f);
    b.box({0,.922f,.981f},{.089f,.142f,.053f},steel,Metal,.029f);
    Cockpit::Driver(b,5,mint);
    b.box({0,.757f,-1.076f},{.237f,.055f,.014f},dark,Metal,.013f);
    for (float s : {-1.f,1.f}) {
        b.box({s*.301f,.783f,1.035f},{.046f,.025f,.012f},light,Light,.007f);
        b.box({s*.359f,.777f,-1.073f},{.056f,.017f,.009f},{.937f,.176f,.056f},Light);
        // Split suspension, with a two-wheel equalizer at the rear.
        const V pivot(s*.518f,.651f,-.149f);
        const V bogie(s*.528f,.546f,-.632f);
        b.tube(pivot-.134f*s*X,pivot+.049f*s*X,.087f,dark,Metal,n);
        b.tube(pivot+.048f*s*X,pivot+.069f*s*X,.058f,mint,Paint,n);
        b.beam(pivot,bogie,.044f,.047f,steel,Metal,.012f);
        b.tube(bogie-.07f*X,bogie+.07f*X,.072f,teal,Paint,n);
        for (int i=0; i<3; ++i) {
            V axis(.524f*s,.307f,-.991f+i*.73f), hub(.699f*s,.307f,axis.z);
            const int slot=b.wheel(hub,.307f,.233f,mint);
            b.section(slot,Motion::Axle);
            b.tube(axis-.053f*s*X,hub,.073f,dark,Metal,n);
            V link = i==2 ? pivot : bogie;
            b.section(slot,Motion::Link,axis,link);
            b.beam(link,axis,.038f,.042f,pearl,Paint,.014f);
            if (b.detail) {
                const V offset = s*.041f*X;
                b.beam(link+offset,axis+offset,.008f,.017f,teal,Paint);
                b.section(slot,Motion::Axle);
                b.tube(axis-.068f*s*X,axis-.05f*s*X,.045f,steel,Metal,10);
            }
            b.section();
        }

        // Tilted solar tables with individual cell rows and hinge barrels.
        const V center(.603f*s,1.062f,-.27f);
        const V span = glm::normalize(V(1,-.168f*s,0));
        const V up = glm::cross(Z,span);
        const glm::mat3 frame(span,up,Z);
        b.box(center,{.241f,.023f,.797f},steel,Metal,.014f,frame);
        b.box(center+.023f*up,{.225f,.005f,.78f},solar,Glass,0,frame);
        for (float z : {-.844f,.326f}) {
            b.box({s*.399f,1.049f,z},{.071f,.029f,.077f},dark,Metal,.011f);
            if (b.detail) b.tube({s*.364f,1.098f,z-.086f},{s*.364f,1.098f,z+.086f},.026f,teal,Metal,10);
        }
        if (!b.detail) continue;
        for (int i=-2; i<=2; ++i)
            b.box(center+.029f*up+.075f*i*span,{.0016f,.0017f,.779f},steel,Metal,0,frame);
        for (int i=-9; i<=9; ++i)
            b.box(center+.029f*up+.078f*i*Z,{.225f,.0013f,.0014f},steel,Metal,0,frame);
        for (int i=0; i<12; ++i)
            b.box({s*.503f,.765f,-.812f+i*.073f},{.006f,.044f,.019f},dark,Matte);
        b.box({s*.527f,.96f,.319f},{.008f,.036f,.182f},mint,Paint);
        b.tube({s*.318f,.826f,1.016f},{s*.318f,.627f,.954f},.017f,steel,Metal,8);
        b.tube({s*.318f,.627f,.954f},{s*.318f,.617f,.857f},.017f,steel,Metal,8);
    }
    if (b.detail) {
        b.tube({-.318f,.826f,1.016f},{.318f,.826f,1.016f},.017f,steel,Metal,8);
        b.tube({-.318f,.627f,.954f},{.318f,.627f,.954f},.017f,steel,Metal,8);
        for (int i=0;i<9;++i)
            b.box({-.19f+i*.047f,.756f,-1.092f},{.012f,.039f,.008f},steel,Metal);
    }

    // Stereo navigation head. The narrow baseline camera between the
    // shrouded main lenses doubles as a close-range inspection imager.
    const V foot(.221f,1.002f,-.779f), head(foot.x,1.761f,foot.z);
    b.tube(foot,foot+.106f*Y,.149f,teal,Paint,n);
    b.tube(foot+.105f*Y,head,.061f,steel,Metal,n);
    b.tube(foot+.128f*Y,foot+.426f*Y,.081f,pearl,Paint,n);
    b.tube(foot+.414f*Y,foot+.461f*Y,.084f,mint,Paint,n);
    b.tube(head-.183f*Y,head-.083f*Y,.103f,dark,Metal,n);
    b.box(head,{.352f,.126f,.114f},pearl,Paint,.049f);
    b.box(head+.101f*Z,{.326f,.099f,.034f},black,Rubber,.023f);
    b.box(head+.131f*Y,{.341f,.018f,.154f},teal,Paint,.012f);
    for (float s : {-1.f,1.f}) {
        V lens=head+s*.216f*X+.126f*Z;
        b.tube(lens,lens+.071f*Z,.087f,steel,Metal,n);
        b.tube(lens+.068f*Z,lens+.096f*Z,.072f,black,Matte,n);
        b.tube(lens+.093f*Z,lens+.104f*Z,.052f,optic,Glass,n);
        b.tube(head+s*.34f*X,head+s*.365f*X,.07f,teal,Paint,n);
        if (b.detail) {
            b.ring(lens+.072f*Z,Z,.077f,.006f,mint,Paint);
            b.oval(lens+.101f*Z,{.034f,.034f,.014f},optic,Glass);
            b.box(head+s*.353f*X+.063f*Y,{.007f,.012f,.05f},mint,Light);
            b.tube(foot+s*.085f*X+.083f*Y,head+s*.085f*X-.106f*Y,.011f,dark,Rubber,8);
        }
    }
    b.tube(head+.133f*Z,head+.154f*Z,.049f,steel,Metal,n);
    b.tube(head+.153f*Z,head+.157f*Z,.032f,optic,Glass,n);

    // High gain antenna: double-sided shallow paraboloid and feed tripod.
    const V dish(-.377f,1.278f,-.769f);
    const V axis=glm::normalize(V(.43f,.81f,-.445f));
    const glm::mat3 frame=Builder::axes(axis);
    b.tube(dish-.27f*Y,dish,.055f,steel,Metal,n);
    b.tube(dish-.27f*Y,dish-.174f*Y,.122f,teal,Paint,n);
    b.tube(dish-.084f*axis,dish+.022f*axis,.089f,dark,Metal,n);
    const int facets=b.detail ? 30 : 12;
    auto bowl = [&](int i,float t) {
        return dish + .317f*t*(frame*Builder::circle(i,facets)) + axis*(.088f*t*t);
    };
    const V shell=.009f*axis;
    for (int i=0;i<facets;++i) {
        for (int j=0;j<3;++j) {
            V a=bowl(i,j/3.f), c=bowl(i,(j+1)/3.f);
            V d=bowl(i+1,(j+1)/3.f), e=bowl(i+1,j/3.f);
            b.quad(a,c,d,e,pearl,Paint);
            b.quad(e-shell,d-shell,c-shell,a-shell,teal,Paint);
            if (j==2) b.quad(c,c-shell,d-shell,d,steel,Metal);
        }
        if (i%(facets/3)==0)
            b.tube(bowl(i,1),dish+.236f*axis,.009f,steel,Metal,6);
        if (b.detail && i%3==0)
            b.beam(dish-.048f*axis,bowl(i,1),.007f,.008f,steel,Metal);
    }
    b.tube(dish+.205f*axis,dish+.281f*axis,.034f,dark,Metal,n);
    if (b.detail) b.ring(dish+.088f*axis,axis,.316f,.009f,steel,Metal);

    // Twin fork arm, driven elbow and a suspended split sampling scoop.
    const V shoulder(-.56f,1.17f,.328f), elbow(-.56f,1.375f,.931f), wrist(-.56f,.535f,1.309f);
    b.tube(shoulder-.25f*Y,shoulder,.116f,dark,Metal,n);
    b.tube(shoulder-.123f*Y,shoulder-.083f*Y,.123f,mint,Paint,n);
    for (float s : {-1.f,1.f}) {
        V off = s*.065f*X;
        b.beam(shoulder+off,elbow+off,.027f,.048f,teal,Paint,.013f);
        b.beam(elbow+off,wrist+off,.027f,.042f,pearl,Paint,.012f);
    }
    for (V joint : {shoulder,elbow,wrist}) {
        b.tube(joint-.105f*X,joint+.105f*X,.089f,dark,Metal,n);
        for (float s : {-1.f,1.f}) {
            b.tube(joint+s*.103f*X,joint+s*.118f*X,.064f,mint,Paint,n);
            if (b.detail) {
                b.tube(joint+s*.117f*X,joint+s*.123f*X,.04f,steel,Metal,n);
                b.tube(joint+s*.122f*X,joint+s*.13f*X,.02f,dark,Metal,6);
            }
        }
    }
    if (b.detail) {
        const V a=shoulder+.093f*Y, c=elbow+.091f*Y, d=wrist+.063f*Z;
        for (float s : {-1.f,1.f}) {
            V dx=s*.056f*X;
            V bend=c+.078f*Z;
            b.tube(shoulder+dx,a+dx,.012f,black,Rubber,8);
            b.tube(a+dx,c+dx,.012f,black,Rubber,8);
            b.tube(c+dx,bend+dx,.012f,black,Rubber,8);
            b.tube(bend+dx,d+dx,.012f,black,Rubber,8);
        }
        V drive=glm::mix(elbow,wrist,.349f);
        b.tube(shoulder,drive,.021f,steel,Metal,n);
        b.tube(shoulder,glm::mix(shoulder,drive,.522f),.036f,dark,Metal,n);
        b.tube(elbow,wrist,.017f,steel,Metal,n);
    }
    const V tool=wrist-.176f*Y;
    b.cone(wrist,tool,.059f,.085f,steel,Metal,n);
    b.box(tool,{.121f,.042f,.065f},teal,Paint,.016f);
    for (float s : {-1.f,1.f}) {
        V hinge=tool+s*.052f*Z, knuckle=hinge+s*.097f*Z-.117f*Y;
        V tip=tool+s*.061f*Z-.202f*Y;
        b.beam(hinge,knuckle,.084f,.013f,dark,Metal);
        b.beam(knuckle,tip,.084f,.016f,steel,Metal);
        if (b.detail) {
            b.tube(hinge-.134f*X,hinge+.134f*X,.028f,steel,Metal,10);
            for (int k=-2;k<=2;++k) {
                V tooth=tip+.034f*k*X;
                b.beam(tooth,tooth-.029f*Y-s*.034f*Z,.009f,.009f,dark,Metal);
            }
        }
    }
}

} // namespace Fleet
