#pragma once
#include "scene.h"
#include <algorithm>
#include <cmath>

// Transform view-space points into an orthographic, texel-aligned light
// volume. Anchor the axes to the world so a camera turn cannot spin the map.
struct LightProjection {
    float matrix[16]{};
    Vec sun;
    LightProjection(const Frame& f,const float* view) {
        auto dot=[](Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;};
        auto normal=[&](Vec v) {
            float k=1/std::sqrt(dot(v,v));
            return Vec{v.x*k,v.y*k,v.z*k};
        };
        auto axis=[&](Vec v) {
            auto row=[&](int i){return dot(v,{view[i],view[i+4],view[i+8]});};
            return Vec{row(0),row(1),row(2)};
        };
        Vec d=f.lightDirection;
        d=dot(d,d)>0?normal(d):Vec{0,1,0};
        Vec x=std::abs(d.y)>0.9999f?normal({d.y,-d.x,0}):normal({d.z,0,-d.x});
        Vec y={d.y*x.z-d.z*x.y,d.z*x.x-d.x*x.z,d.x*x.y-d.y*x.x};
        Vec ray=axis(d);
        sun={-ray.x,-ray.y,-ray.z};
        const float span=std::max(3072.f,std::ceil(f.camera.distance/512.f)*1024.f);
        auto row=[&](int i,Vec v,float extent) {
            Vec a=axis(v);
            float center=dot(f.camera.position,v);
            if (i!=2) center=std::round(center*1024/extent)*extent/1024;
            matrix[i]=a.x/extent;
            matrix[i+4]=a.y/extent;
            matrix[i+8]=a.z/extent;
            matrix[i+12]=(-dot(a,{view[12],view[13],view[14]})-center)/extent;
        };
        row(0,x,span);
        row(1,y,span);
        row(2,d,16384);
        matrix[15]=1;
    }
};
