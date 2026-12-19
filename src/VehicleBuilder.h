#pragma once
#include "AstronautMesh.h"
#include "WheelRig.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace Fleet {
using V=glm::vec3;
enum Finish { Matte=0,Metal=2,Light=3,Fabric=4,Paint=12,Rubber=13,Glass=14,Wood=21,Leather=22,Polished=23 };

// All parts retain chassis-space vertices so the same buffer can also be
// rendered as one rigid model for placement previews and parked vehicles.
enum class Motion { Fixed,Tire,Hub,Axle,Link,Fork,Track,Roller,Door };
struct WheelPart {
    int first,count,slot;
    Motion motion;
    V hub,anchor,end;
    glm::mat4 Transform(const glm::mat4& chassis,const WheelRig::Poses& poses,float door=0)const;
};

struct Builder {
    std::vector<AstronautMesh::Vertex>& vertices;
    bool detail;
    std::vector<WheelPart>* parts=nullptr;
    int nextWheel=0;
    void section(int slot=-1,Motion motion=Motion::Fixed,V hub={},V anchor={},V end={});
    void slidingDoor(float side,float travel){
        section(-1,Motion::Door,{side,0,0},{side*.24f,0,-travel});
    }
    void finishSections();
    void vertex(V p,V n,V tint,int mat){
        vertices.push_back({p,n,tint,0,float(mat)});
    }
    void tri(V a,V b,V c,V tint,int mat=Paint){
        V n=glm::cross(b-a,c-a);
        if(glm::dot(n,n)<1e-20f)return;
        n=glm::normalize(n);
        vertex(a,n,tint,mat);vertex(b,n,tint,mat);vertex(c,n,tint,mat);
    }
    void quad(V a,V b,V c,V d,V tint,int mat=Paint){
        tri(a,b,c,tint,mat);tri(a,c,d,tint,mat);
    }
    void box(V center,V half,V tint,int mat=Paint,float bevel=0,glm::mat3 frame=glm::mat3(1)){
        const float cut=detail?std::min({bevel,.85f*half.x,.85f*half.y,.85f*half.z}):0.f;
        const V inner=half-cut;
        for(int k=0;k<3;++k){
            int i=(k+1)%3,j=(k+2)%3;
            for(float s:{-1.f,1.f}){
                V p=center+frame[k]*(half[k]*s),u=frame[i]*inner[i],v=frame[j]*(inner[j]*s);
                quad(p-u-v,p+u-v,p+u+v,p-u+v,tint,mat);
                if(cut<=0)continue;
                for(float t:{-1.f,1.f}){
                    V edge=center+frame[i]*(inner[i]*s)+frame[j]*(inner[j]*t);
                    V a=edge+frame[i]*(cut*s),b=edge+frame[j]*(cut*t),w=frame[k]*(inner[k]*s*t);
                    quad(a-w,b-w,b+w,a+w,tint,mat);
                }
            }
        }
        if(cut>0)for(float x:{-1.f,1.f})for(float y:{-1.f,1.f})for(float z:{-1.f,1.f}){
            V p=center+frame*(inner*V(x,y,z)),a=p+frame[0]*(x*cut),b=p+frame[1]*(y*cut);
            if(x*y*z<0)std::swap(a,b);
            tri(a,b,p+frame[2]*(z*cut),tint,mat);
        }
    }
    static glm::mat3 axes(V dir){
        V z=glm::normalize(dir),x=glm::normalize(glm::cross(std::abs(z.y)<.995f?V(0,1,0):V(0,0,1),z));
        return glm::mat3(x,glm::cross(z,x),z);
    }
    void beam(V a,V end,float halfWidth,float halfHeight,V tint,int mat=Metal,float bevel=0){
        float len=glm::length(end-a);
        if(len>1e-6f)box(.5f*(a+end),V(halfWidth,halfHeight,.5f*len),tint,mat,bevel,axes(end-a));
    }
    static V circle(int i,int n){
        float a=6.28318530718f*float(i%n)/float(n);
        return {std::cos(a),std::sin(a),0};
    }
    void cone(V a,V end,float ra,float rb,V tint,int mat=Metal,int sides=0){
        float len=glm::length(end-a);
        if(len<1e-6f)return;
        auto f=axes(end-a);
        int n=sides>2?sides:(detail?16:7);
        auto slope=f[2]*((ra-rb)/len);
        V u=f[0],nu=glm::normalize(u+slope);
        for(int i=1;i<=n;++i){
            V v=f*circle(i,n),nv=glm::normalize(v+slope);
            V p=a+ra*u,q=a+ra*v,r=end+rb*v,s=end+rb*u;
            if(ra>0){
                vertex(p,nu,tint,mat);vertex(q,nv,tint,mat);vertex(r,nv,tint,mat);
                tri(a,q,p,tint,mat);
            }
            if(rb>0){
                vertex(p,nu,tint,mat);vertex(r,nv,tint,mat);vertex(s,nu,tint,mat);
                tri(end,s,r,tint,mat);
            }
            u=v;nu=nv;
        }
    }
    void tube(V a,V end,float radius,V tint,int mat=Metal,int sides=0){
        cone(a,end,radius,radius,tint,mat,sides);
    }
    // Adjacent faces share positions and normals. Reuse two columns while
    // emitting the original unindexed triangle order, including the seam.
    template<int maxSteps, class MakeColumn>
    void sweep(int n,int steps,bool poles,MakeColumn column){
        AstronautMesh::Vertex rows[2][maxSteps+1];
        column(rows[0],circle(0,n));
        for(int i=0;i<n;++i){
            auto& a=rows[i%2];
            auto& b=rows[(i+1)%2];
            column(b,circle(i+1,n));
            for(int j=0;j<steps;++j){
                if(!poles || j){
                    vertices.push_back(a[j]);vertices.push_back(b[j]);vertices.push_back(b[j+1]);
                }
                if(!poles || j+1<steps){
                    vertices.push_back(a[j]);vertices.push_back(b[j+1]);vertices.push_back(a[j+1]);
                }
            }
        }
    }
    void oval(V center,V radii,V tint,int mat=Paint,glm::mat3 frame=glm::mat3(1)){
        constexpr int maxSteps=10;
        const int m=detail?maxSteps:4;
        glm::vec2 arc[maxSteps+1];
        for(int j=1;j<m;++j){
            const float angle=3.14159265f*(float(j)/m-.5f);
            arc[j]={std::cos(angle),std::sin(angle)};
        }
        sweep<maxSteps>(2*m,m,true,[&](auto& row,V u){
            for(int j=0;j<=m;++j){
                const V d=j==0||j==m ? V(0,j?1.f:-1.f,0) : V(u.x*arc[j].x,arc[j].y,-u.y*arc[j].x);
                row[j]={center+frame*(d*radii),frame*glm::normalize(d/radii),tint,0,float(mat)};
            }
        });
    }
    void ring(V center,V axis,float major,float minor,V tint,int mat=Metal){
        constexpr int maxSteps=8;
        const auto f=axes(axis);
        const int m=detail?maxSteps:4;
        V arc[maxSteps];
        for(int j=0;j<m;++j)arc[j]=circle(j,m);
        sweep<maxSteps>(detail?24:10,m,false,[&](auto& row,V direction){
            const V u=f*direction;
            for(int j=0;j<m;++j){
                const V normal=u*arc[j].x+f[2]*arc[j].y;
                row[j]={center+major*u+minor*normal,normal,tint,0,float(mat)};
            }
            row[m]=row[0];
        });
    }
    int wheel(V center,float radius,float width,V rimTint);
};
#include "VehicleWheel.inl"
}
