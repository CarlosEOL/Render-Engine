#pragma once
#include <glad/glad.h>
#include <glm/gtc/type_ptr.hpp>
#include <cmath>

unsigned int compileShaderProgram(const char*,const char*);

// One directional radiance cache per view. Each nearby ship places its own
// spherical projection volume around its hull. Hull and glazing use exactly
// the same volume and observation history, even for moving glass.
struct ShipProbe {
    struct Site {glm::vec4 sphere{};float air=0;};
    struct Receiver {
        int map=-1,volume=-1,air=-1;
        void Resolve(unsigned program){
            map=glGetUniformLocation(program,"shipRadiance");
            volume=glGetUniformLocation(program,"probeVolume");
            air=glGetUniformLocation(program,"probeAir");
        }
        void Apply(const Site& site)const{
            glUniform4fv(volume,1,glm::value_ptr(site.sphere));
            glUniform1f(air,site.air);
        }
    };
    static constexpr auto glsl=R"(
uniform sampler2D shipRadiance;
uniform vec4 probeVolume;
uniform float probeAir;
vec3 localReflection(vec3 p,vec3 ray,vec3 up,vec3 lamp,float blur){
    float h=clamp(dot(ray,up),-1.,1.);
    float sun=smoothstep(-.1,.13,dot(up,lamp));
    float width=.025+.48*blur*blur;
    float forwardLight=max(0.,dot(ray,lamp));
    vec3 ground=mix(vec3(.06,.041,.035),vec3(.19,.147,.103),1.+min(0.,h));
    vec3 vault=mix(vec3(.53,.69,.98),vec3(.08,.22,.50),sqrt(max(0.,h)));
    vec3 sky=mix(ground,vault,smoothstep(-width,width,h));
    sky+=vec3(1.6,1.44,1.27)*exp(-abs(h-.06)/width)*(.44+.56*forwardLight);
    vec3 space=vec3(.019,.042,.081)+vec3(.15,.27,.39)*max(0.,-h);
    space+=vec3(.19,.36,.54)*exp(-abs(h+.22)/(width+.04));
    // A broad key and its brighter rim give the fallback environment a
    // continuous light source to reflect across the crown of a curved hull.
    // Broaden and attenuate the rim as the reflected cone grows.
    float spread=.055+width;
    float key=(h-.46)/(.32+width);
    float rim=(h-.55)/spread;
    space+=vec3(1.,.977,.958)*(.48+.52*forwardLight)*
           (.52*exp(-key*key)+.175/spread*exp(-rim*rim));
    vec3 ambient=vec3(.011,.018,.032)+sun*mix(space,sky,probeAir);
    ambient+=vec3(.84,.79,.75)*pow(forwardLight,18.)*sun;
    if(probeVolume.w<=0.)return ambient;

    // Intersect the reflected ray with the finite local capture sphere.
    // Projection changes with position on the hull as well as the normal.
    vec3 origin=(p-probeVolume.xyz)*probeVolume.w;
    float r2=dot(origin,origin);
    if(r2>=1.)return ambient;
    float b=dot(origin,ray);
    vec3 d=origin+ray*(sqrt(max(0.,b*b+1.-r2))-b);
    d/=dot(abs(d),vec3(1.));
    vec2 oct=d.z>=0.?d.xy:(1.-abs(d.yx))*mix(vec2(-1.),vec2(1.),step(vec2(0),d.xy));
    vec4 sampleLight=textureLod(shipRadiance,.5+.5*oct,clamp(blur*blur*8.,0.,4.));
    float weight=(1.-smoothstep(.62,1.,r2))*.92;
    return ambient*(1.-weight*sampleLight.a)+weight*sampleLight.rgb;
}
)";

    // Captured colours are linear HDR, premultiplied by directional
    // confidence. Unseen directions decay toward the analytic environment.
    static constexpr int size=128;
    unsigned program=0,target=0,image[2]{};
    int scene=-1,history=-1,projection=-1,retain=-1;
    int current=0;
    double stamp=-1;
    glm::vec3 heading{};
    unsigned source=0;
    bool Prepare(){
        const char* vertex=R"(#version 330 core
out vec2 uv;
void main(){
    uv=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));
    gl_Position=vec4(uv*2.-1.,0.,1.);
})";
        const char* fragment=R"(#version 330 core
in vec2 uv;
uniform sampler2D scene,history;
uniform mat4 projection;
uniform float retain;
layout(location=0) out vec4 radiance;
void main(){
    vec2 oct=uv*2.-1.;
    vec3 d=vec3(oct,1.-abs(oct.x)-abs(oct.y));
    if(d.z<0.)d.xy=(1.-abs(oct.yx))*sign(oct);
    vec4 h=projection*vec4(d,0.);
    vec2 q=h.xy/max(.001,h.w);
    radiance=retain>0.?textureLod(history,uv,0.)*retain:vec4(0.);
    float cover=1.-smoothstep(.83,1.,max(abs(q.x),abs(q.y)));
    if(h.w<=0. || cover<=0.)return;
    vec2 p=.5+.5*q;
    // Four taps suppress sparkling subpixel stars. Keep the solar disc
    // bounded here since the material already integrates direct sunlight.
    vec2 tap=vec2(.004,.0025);
    vec3 rgb=.25*(textureLod(scene,p+tap,0.).rgb+textureLod(scene,p-tap,0.).rgb+
                  textureLod(scene,p+vec2(-tap.x,tap.y),0.).rgb+
                  textureLod(scene,p+vec2(tap.x,-tap.y),0.).rgb);
    float peak=max(rgb.r,max(rgb.g,rgb.b));
    rgb=clamp(rgb,vec3(0.),vec3(16.))/(1.+min(16.,peak)*.09);
    // Empty colour clears in catalogue turntables have no incoming light.
    cover*=smoothstep(.012,.058,peak);
    radiance=mix(radiance,vec4(rgb,1.),cover);
})";
        program=compileShaderProgram(vertex,fragment);
        int linked=0;
        if(program)glGetProgramiv(program,GL_LINK_STATUS,&linked);
        if(!linked)return false;
        scene=glGetUniformLocation(program,"scene");
        history=glGetUniformLocation(program,"history");
        projection=glGetUniformLocation(program,"projection");
        retain=glGetUniformLocation(program,"retain");
        return true;
    }

    // Enter with an existing VAO, no blending/culling, and texture unit
    // 0 active. The caller restores textures 0 and 2 after the fleet draw.
    unsigned Capture(const glm::mat4& vp,const int* viewport,double now){
        int fbo=0,type=0,hdr=0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING,&fbo);
        if(!fbo || viewport[0] || viewport[1] || viewport[2]<1 || viewport[3]<1)return 0;
        glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE,&type);
        if(type!=GL_TEXTURE)return 0;
        glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME,&hdr);
        if(!hdr || unsigned(hdr)==image[0] || unsigned(hdr)==image[1])return 0;
        const auto forward=glm::normalize(glm::vec3(glm::transpose(vp)[3]));
        const double age=now-stamp;
        const bool valid=source==unsigned(hdr) && age>=0. && age<.75;
        if(valid && age<1./15. && glm::dot(heading,forward)>.985f)return image[current];
        if(!target){
            glGenFramebuffers(1,&target);
            glGenTextures(2,image);
            for(unsigned map:image){
                glBindTexture(GL_TEXTURE_2D,map);
                glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,size,size,0,GL_RGBA,GL_FLOAT,nullptr);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            }
        }
        const int next=1-current;
        glBindFramebuffer(GL_FRAMEBUFFER,target);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,image[next],0);
        if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){
            glBindFramebuffer(GL_FRAMEBUFFER,fbo);
            return 0;
        }
        glViewport(0,0,size,size);
        glDisable(GL_DEPTH_TEST);
        glUseProgram(program);
        glUniformMatrix4fv(projection,1,GL_FALSE,glm::value_ptr(vp));
        glUniform1f(retain,valid?float(std::exp(-age*1.45)):0.f);
        glBindTexture(GL_TEXTURE_2D,hdr);
        glUniform1i(scene,0);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D,valid?image[current]:unsigned(hdr));
        glUniform1i(history,2);
        glDrawArrays(GL_TRIANGLES,0,3);
        glBindFramebuffer(GL_FRAMEBUFFER,fbo);
        glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        glEnable(GL_DEPTH_TEST);
        glBindTexture(GL_TEXTURE_2D,image[next]);
        glGenerateMipmap(GL_TEXTURE_2D);
        glActiveTexture(GL_TEXTURE0);
        stamp=now;source=hdr;current=next;heading=forward;
        return image[current];
    }
    void Release(){
        if(target)glDeleteFramebuffers(1,&target);
        if(image[0])glDeleteTextures(2,image);
        if(program)glDeleteProgram(program);
        *this={};
    }
};
