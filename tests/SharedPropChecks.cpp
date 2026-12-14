#include "SharedProp.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <source_location>
#include <stdexcept>

void CheckSharedProps(){
    using namespace SharedProp;
    const auto check=[](bool ok,const char* message){
        if(!ok)throw std::runtime_error(message);
    };
    static_assert(!IsId(first-1) && IsId(first) && IsId(first+limit-1) && !IsId(first+limit));
    const auto normal=glm::normalize(glm::vec3(0,-.5f,1));
    Model source;
    source.name="Teal sail";
    source.hasUV=source.hasColor=source.hasTexture=true;
    source.vertices={
        {{-.5f,0,-.25f},normal,{.13f,.75f,1},{-2.5f,.01f}},
        {{ .5f,0,-.25f},normal,{.31f,.93f,0},{ .45f,1.5f}},
        {{ .1f,1, .25f},normal,{.59f,.17f,.9f},{1.e6f,-1.e6f}}
    };
    const auto invalid=[](const Model& m,std::source_location at=std::source_location::current()){
        if(Valid(m) || !Encode(m).empty())
            throw std::runtime_error("Invalid prop passed validation at line "+std::to_string(at.line()));
    };
    const auto bytes=Encode(source);
    // REP1 fields are fixed-width. Assert the independent byte offsets as
    // well as round-tripping through both sides of the implementation.
    const auto start=16+source.name.size();
    check(bytes.size()==start+60 && bytes.starts_with("REP1") && bytes[6]==7 &&
          bytes[7]==source.name.size() && bytes.substr(16,source.name.size())==source.name,
          "Shared prop header changed");
    const auto copy=Decode(bytes);
    check(copy && Valid(*copy) && copy->name==source.name && copy->vertices.size()==3 &&
          copy->hasUV && copy->hasColor && copy->hasTexture,"Lost shared prop metadata");
    for(size_t i=0;i<source.vertices.size();++i){
        const auto& a=source.vertices[i];
        const auto& b=copy->vertices[i];
        check(glm::distance(a.position,b.position)<.00003f && glm::distance(a.normal,b.normal)<.008f &&
              std::abs(glm::length(b.normal)-1)<1.e-6f,"Position or unit normal changed in transit");
        check(a.uv==b.uv && glm::all(glm::lessThanEqual(glm::abs(a.color-b.color),glm::vec3(.5f/255+.000001f))),
              "Lost texture coordinates or vertex colour");
    }
    std::vector<AstronautMesh::Vertex> mesh;
    Fleet::Builder builder{mesh,true};
    Append(builder,*copy);
    check(mesh.size()==3 && mesh[2].position==copy->vertices[2].position*source.size &&
          mesh[1].color==copy->vertices[1].color && mesh[0].normal==copy->vertices[0].normal &&
          glm::distance(Half(*copy),glm::vec3(.25f,.25f,.125f))<.00003f,
          "Shared prop rendering disagrees with collision bounds");

    for(auto h:{Handling::Static,Handling::Push,Handling::Hand,Handling::Carry}){
        const float cap=h==Handling::Hand?.75f:h==Handling::Carry?1.5f:10.f;
        check(Portable(h)==(h==Handling::Hand || h==Handling::Carry),"Wrong shared prop handling");
        auto model=source;
        model.handling=h;
        for(auto a:{Animation::Still,Animation::Spin,Animation::Bob,Animation::Rock}){
            model.animation=a;
            for(float size:{.05f,cap}){
                model.size=size;
                model.hasColor=size==cap;
                model.hasUV=a==Animation::Bob || a==Animation::Rock;
                model.hasTexture=a==Animation::Rock;
                const auto result=Decode(Encode(model));
                check(result && result->handling==h && result->animation==a && result->size==size &&
                      result->hasColor==model.hasColor && result->hasUV==model.hasUV &&
                      result->hasTexture==model.hasTexture,"Lost prop options at valid size boundary");
            }
        }
        model.size=std::nextafter(cap,11.f);
        check(!Valid(model) && Encode(model).empty(),"Handling size cap ignored during encoding");
        auto tooLarge=bytes;
        tooLarge[4]=char(h);
        std::memcpy(tooLarge.data()+8,&model.size,4);
        check(!Decode(tooLarge),"Peer bypassed the size cap for handling mode");
    }

    auto model=source;
    model.name.assign(96,'a');
    check(Decode(Encode(model))!=nullptr,"Maximum prop name length rejected");
    model.name+='a';invalid(model);
    for(const char* name:{"","   ","folder/name","folder\\name","a\nb","a\x7f"}){
        model.name=name;invalid(model);
    }
    model=source;model.handling=Handling(4);invalid(model);
    model=source;model.animation=Animation(-1);invalid(model);
    model=source;model.size=.049f;invalid(model);
    model=source;model.vertices.clear();invalid(model);
    model=source;model.vertices.pop_back();invalid(model);
    model=source;model.vertices[0].normal={};invalid(model);
    model=source;model.vertices[0].color.r=-.01f;invalid(model);
    model=source;model.vertices[0].color.g=1.01f;invalid(model);
    model=source;model.vertices[0].position.x=-1.1f;invalid(model);
    model=source;model.vertices[1].position.x=.49f;invalid(model);
    model=source;model.vertices[2].uv.y=-1000001.f;invalid(model);
    model=source;
    for(auto& v:model.vertices)v.position.y+=.1f;
    invalid(model);
    model=source;model.vertices[2].position={0,0,-.25f};
    for(auto& v:model.vertices)v.position.z=0;
    invalid(model); // Unit width, centred and grounded, but collinear.

    for(size_t length=0;length<bytes.size();++length)
        check(!Decode(std::string_view(bytes).substr(0,length)),"Truncated prop decoded");
    check(!Decode(bytes+"x"),"Trailing bytes accepted");
    const auto corrupt=[&](size_t offset,auto value){
        auto packet=bytes;
        std::memcpy(packet.data()+offset,&value,sizeof(value));
        if(Decode(packet))
            throw std::runtime_error("Malformed prop decoded at byte "+std::to_string(offset));
    };
    corrupt(3,'2');corrupt(4,'\x04');corrupt(5,'\xff');corrupt(6,'\x08');
    corrupt(7,'\x61');corrupt(16,'\0');
    corrupt(12,std::numeric_limits<std::uint32_t>::max());
    for(std::uint32_t count:{0u,1u,2u}){
        auto incomplete=bytes.substr(0,start+20*count);
        std::memcpy(incomplete.data()+12,&count,4);
        check(!Decode(incomplete),"Payload without a complete triangle decoded");
    }
    corrupt(start,std::int16_t(0));
    corrupt(start+6,std::int8_t(127));
    corrupt(start+12,1000001.f);
    for(float bad:{std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity(),
                   -std::numeric_limits<float>::infinity()}){
        model=source;model.size=bad;invalid(model);
        model=source;model.vertices[0].position.z=bad;invalid(model);
        model=source;model.vertices[1].normal.x=bad;invalid(model);
        model=source;model.vertices[2].color.g=bad;invalid(model);
        model=source;model.vertices[1].uv.y=bad;invalid(model);
        corrupt(8,bad);corrupt(start+12,bad);corrupt(start+20+16,bad);
    }

    // A valid maximum-sized mesh and a complete extra triangle distinguish
    // the vertex budget from the byte limit and packet length checks.
    model=source;
    model.vertices.resize(maxVertices+3);
    for(size_t i=3;i<model.vertices.size();++i)model.vertices[i]=source.vertices[i%3];
    invalid(model);
    model.vertices.resize(maxVertices);
    model.name.assign(maxNameBytes,'A');
    auto full=Encode(model);
    const auto loaded=Decode(full);
    check(loaded && loaded->vertices.size()==300'000 && full.size()==maxBytes,
          "Largest supported prop did not round-trip");
    // A shorter name leaves space for one more triangle in the byte budget.
    full.erase(headerBytes+1,maxNameBytes-1);
    full[7]=1;
    full.append(bytes,start,60);
    const auto extra=std::uint32_t(maxVertices+3);
    std::memcpy(full.data()+12,&extra,4);
    check(full.size()<=maxBytes && !Decode(full),"Oversize triangle list accepted");
    full.resize(maxBytes+1);
    check(!Decode(full),"Oversize asset packet accepted");
    std::cout<<"Shared prop geometry, options, size limits and invalid packet checks passed\n";
}

#ifdef SHARED_PROP_STANDALONE
int main(){
    try{CheckSharedProps();}
    catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
#endif
