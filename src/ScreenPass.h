#pragma once
#include "glad/glad.h"
#include <glm/glm.hpp>
#include <algorithm>

// Screen-space effects render with the original viewport and UVs. Clip
// rasterization only, since a deflected ray can sample outside the patch.
namespace ScreenPass {
inline glm::ivec4 SphereBounds(const glm::mat4& viewProjection,const glm::dvec3& center,
                               double shellRadius,const int* viewport,double minPixels=0.){
    const glm::dmat4 vp(viewProjection);
    const auto clip=vp*glm::dvec4(center,1);
    const glm::dvec3 rowW(vp[0][3],vp[1][3],vp[2][3]);
    const double extentW=shellRadius*glm::length(rowW);
    if(clip.w+extentW<=0)return {};
    if(clip.w>extentW){
        const glm::dvec2 ndc=glm::dvec2(clip)/clip.w;
        glm::dvec2 extent;
        for(int axis=0;axis<2;++axis){
            const glm::dvec3 row(vp[0][axis],vp[1][axis],vp[2][axis]);
            extent[axis]=shellRadius*glm::length(row-ndc[axis]*rowW)/(clip.w-extentW);
        }
        if(glm::any(glm::greaterThan(glm::abs(ndc)-extent,glm::dvec2(1))))return {};
        const glm::dvec2 size(viewport[2],viewport[3]);
        if(std::max(extent.x*size.x,extent.y*size.y)<minPixels)return {};
        const auto lo=glm::floor((ndc-extent)*size*.5+size*.5)-2.0;
        const auto hi=glm::ceil((ndc+extent)*size*.5+size*.5)+2.0;
        const glm::ivec2 start(glm::clamp(lo,glm::dvec2(0),size)),end(glm::clamp(hi,glm::dvec2(0),size));
        return glm::ivec4(start,end-start);
    }
    return {0,0,viewport[2],viewport[3]};
}

inline void Draw(const int* viewport,const glm::ivec4& region){
    const bool bounded=region.z!=viewport[2] || region.w!=viewport[3];
    const bool scissor=bounded && glIsEnabled(GL_SCISSOR_TEST);
    int previousScissor[4];
    if(bounded){
        glm::ivec2 lo(viewport[0]+region.x,viewport[1]+region.y),hi=lo+glm::ivec2(region.z,region.w);
        if(scissor){
            glGetIntegerv(GL_SCISSOR_BOX,previousScissor);
            lo=glm::max(lo,glm::ivec2(previousScissor[0],previousScissor[1]));
            hi=glm::min(hi,glm::ivec2(previousScissor[0]+previousScissor[2],previousScissor[1]+previousScissor[3]));
        }else glEnable(GL_SCISSOR_TEST);
        const auto size=glm::max(glm::ivec2(0),hi-lo);
        glScissor(lo.x,lo.y,size.x,size.y);
    }
    glDrawArrays(GL_TRIANGLES, 0, 3);
    if(bounded){
        if(scissor)glScissor(previousScissor[0],previousScissor[1],previousScissor[2],previousScissor[3]);
        else glDisable(GL_SCISSOR_TEST);
    }
}
}
