#pragma once
#include "VehicleBuilder.h"
#include <cstring>

namespace Fleet::Casino {
// Single-stroke engravings. Each pair locates a point on a 6 by 10 grid,
// measured from the bottom left. A space lifts the engraving tool.
inline const char* Glyph(char c){
    switch(c){
        case 'A': return "003a60 1454";
        case 'B': return "000a5a69675505 5564615000";
        case 'C': return "685a1a0802105062";
        case 'D': return "000a4a68624000";
        case 'E': return "6a0a0060 0555";
        case 'F': return "000a6a 0555";
        case 'G': return "685a1a08021050626535";
        case 'H': return "000a 0565 606a";
        case 'I': return "1a5a 3a30 1050";
        case 'J': return "1a6a 5a52401002";
        case 'K': return "000a 046a 2560";
        case 'L': return "0a0060";
        case 'M': return "000a346a60";
        case 'N': return "000a606a";
        case 'O': return "201002081a5a68625020";
        case 'P': return "000a5a69665505";
        case 'Q': return "2103081a5a68634121 3360";
        case 'R': return "000a5a69665505 3560";
        case 'S': return "685a1a090715556462501002";
        case 'T': return "0a6a 3a30";
        case 'U': return "0a021050626a";
        case 'V': return "0a306a";
        case 'W': return "0a1036506a";
        case 'X': return "0a60 006a";
        case 'Y': return "0a356a 3530";
        case 'Z': return "0a6a0060";
        case '0': return "201002081a5a68625020 1268";
        case '1': return "183a30 1050";
        case '2': return "081a5a69670060";
        case '3': return "0a6a35556461501002";
        case '4': return "505a0363";
        case '5': return "6a0a06566562501002";
        case '6': return "5a2a0802105061645505";
        case '7': return "0a6a20";
        case '8': return "155566695a1a09061504011050616455";
        case '9': return "115062685a1a08061565";
        case '+': return "0565 3832";
        case '-': return "0565";
        case '.': return "3031";
        case ':': return "3233 3738";
        default:  return "";
    }
}

inline void Lettering(Builder& b,const char* label,V center,V right,V up,float height,
                      V tint,int material=Metal){
    const float unit=height/11.f;
    const auto point=[](char x){return float(x=='a'?10:x-'0');};
    const float advance=.8f*height;
    V origin=center-(.5f*advance*(float(std::strlen(label))-1.f)+3*unit)*right-5*unit*up;
    for(;*label;++label,origin+=advance*right){
        V last{};
        bool pen=false;
        for(auto p=Glyph(*label);*p;){
            if(*p==' '){pen=false;++p;continue;}
            const V next=origin+unit*(right*point(p[0])+up*point(p[1]));
            p+=2;
            if(pen){
                const V delta=next-last;
                const V stroke=.55f*unit*glm::normalize(delta);
                const V side=glm::cross(glm::cross(right,up),stroke);
                b.quad(last-side-.35f*stroke,next-side+.35f*stroke,
                       next+side+.35f*stroke,last+side-.35f*stroke,tint,material);
            }
            last=next;
            pen=true;
        }
    }
}
}
