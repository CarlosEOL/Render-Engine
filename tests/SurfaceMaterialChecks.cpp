#include "SurfaceMaterial.h"
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <cmath>
#include <iostream>
#include <string>

// Evaluate the actual material shader before exposure, bloom or tone mapping.
// The floating-point target also catches infinities at grazing incidence.
int main(){
    if(!glfwInit())return 1;
    glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
    auto* window=glfwCreateWindow(16,16,"Material checks",nullptr,nullptr);
    if(!window)return 1;
    glfwMakeContextCurrent(window);
    if(!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))return 1;
    GLuint program=glCreateProgram();
    const auto attach=[&](GLenum type,const char* source){
        GLuint shader=glCreateShader(type);
        glShaderSource(shader,1,&source,nullptr);
        glCompileShader(shader);
        char log[4096]{};
        glGetShaderInfoLog(shader,sizeof(log),nullptr,log);
        if(*log)std::cerr<<log;
        glAttachShader(program,shader);
        glDeleteShader(shader);
    };
    attach(GL_VERTEX_SHADER,R"(#version 330 core
void main(){
    gl_Position=vec4(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.,0.,1.);
})");
    const std::string fragment=std::string("#version 330 core\n")+SurfaceMaterial::GLSL+R"(
out vec4 result;
void main(){
    vec3 n=vec3(0,0,1),red=vec3(.8,.1,.05),side=vec3(1,0,0);
    int i=int(gl_FragCoord.x);
    vec3 c;
    if(i==0)c=pbrDirect(red,.5,0.,.04,n,n,n);
    if(i==1)c=pbrDirect(red,.5,1.,.04,n,n,n);
    if(i==2)c=pbrDirect(red,.5,0.,.04,n,n,-n);
    if(i==3)c=pbrSpecular(.8,vec3(.04),n,n,n);
    if(i==4)c=pbrSpecular(.2,vec3(.04),n,n,n);
    if(i==5)c=pbrDirect(red,0.,1.,.04,n,side,-side);
    if(i==6)c=pbrAmbient(red,.5,1.,.04,n,n);
    if(i==7)c=pbrFresnel(vec3(.0204),0.);
    result=vec4(c,1.);
})";
    attach(GL_FRAGMENT_SHADER,fragment.c_str());
    glLinkProgram(program);
    GLint linked=0;
    glGetProgramiv(program,GL_LINK_STATUS,&linked);
    if(!linked)return 1;
    GLuint vao,fb,tex;
    glGenVertexArrays(1,&vao);
    glBindVertexArray(vao);
    glGenFramebuffers(1,&fb);
    glBindFramebuffer(GL_FRAMEBUFFER,fb);
    glGenTextures(1,&tex);
    glBindTexture(GL_TEXTURE_2D,tex);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA32F,8,1,0,GL_RGBA,GL_FLOAT,nullptr);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,tex,0);
    if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return 1;
    glViewport(0,0,8,1);
    glUseProgram(program);
    glDrawArrays(GL_TRIANGLES,0,3);
    float pixels[8][4]{};
    glReadPixels(0,0,8,1,GL_RGBA,GL_FLOAT,pixels);
    bool ok=glGetError()==GL_NO_ERROR;
    // At normal incidence the GGX specular response is F0 / (4 * r^4).
    const float red[]={.8f,.1f,.05f};
    for(int channel=0;channel<3;++channel){
        const float base=red[channel];
        const float expected[]={.96f*base+.16f,4*base,0,.04f/(4*.4096f),6.25f,0,.8375f*base,1};
        for(int i=0;i<8;++i){
            const float value=pixels[i][channel];
            if(!std::isfinite(value)||std::abs(value-expected[i])>.001f){
                std::cerr<<"Sample "<<i<<" channel "<<channel<<" got "<<value<<" expected "<<expected[i]<<'\n';
                ok=false;
            }
        }
    }
    glfwDestroyWindow(window);
    glfwTerminate();
    std::cout<<"Linear material checks "<<(ok?"passed":"failed")<<'\n';
    return ok?0:1;
}
