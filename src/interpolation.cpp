#include "model.h"
#include <algorithm>
#include <cmath>

namespace {
using Matrix=std::array<int,12>;
struct Rotation {float w,x,y,z;};

float dot(Rotation a,Rotation b) {return a.w*b.w+a.x*b.x+a.y*b.y+a.z*b.z;}
Rotation unit(Rotation q) {
    float n=std::sqrt(dot(q,q));
    if (!n) return {1,0,0,0};
    return {q.w/n,q.x/n,q.y/n,q.z/n};
}

// Use the largest diagonal term to avoid losing the axis near a half turn.
Rotation rotation(const Matrix& m) {
    float a=m[0],b=m[4],c=m[8];
    float terms[]={4096+a+b+c,4096+a-b-c,4096-a+b-c,4096-a-b+c};
    float x=m[7]-m[5],y=m[2]-m[6],z=m[3]-m[1];
    float xy=m[1]+m[3],xz=m[2]+m[6],yz=m[5]+m[7];
    switch(std::max_element(terms,terms+4)-terms) {
        case 0:return unit({terms[0],x,y,z});
        case 1:return unit({x,terms[1],xy,xz});
        case 2:return unit({y,xy,terms[2],yz});
        default:return unit({z,xz,yz,terms[3]});
    }
}
Rotation slerp(Rotation a,Rotation b,float t) {
    float d=dot(a,b),u=1-t,v=t;
    if (std::abs(d)<.9995f) {
        float angle=std::acos(std::abs(d));
        u=std::sin(u*angle);
        v=std::sin(v*angle);
    }
    if (d<0) v=-v;
    return unit({u*a.w+v*b.w,u*a.x+v*b.x,u*a.y+v*b.y,u*a.z+v*b.z});
}
Vec rotate(Rotation q,Vec p) {
    Vec t{2*(q.y*p.z-q.z*p.y),2*(q.z*p.x-q.x*p.z),2*(q.x*p.y-q.y*p.x)};
    return {p.x+q.w*t.x+q.y*t.z-q.z*t.y,
            p.y+q.w*t.y+q.z*t.x-q.x*t.z,
            p.z+q.w*t.z+q.x*t.y-q.y*t.x};
}
Vec mix(Vec a,Vec b,float t) {
    return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
}
// Retain fixed-point scale and rounding at both endpoints while following
// the rotational arc between them. The matrices aren't perfectly orthogonal.
struct Arc {
    Rotation start,end,q;
    float t;
    Arc(Rotation a,Rotation b,float f):start(a),end(b),q(slerp(a,b,f)),t(f){}
    Vec sample(Vec local,Vec a,Vec b) const {
        if (t<=0 || t>=1) return t<=0?a:b;
        Vec base=mix(a,b,t);
        Vec chord=mix(rotate(start,local),rotate(end,local),t);
        Vec arc=rotate(q,local);
        return {base.x+(arc.x-chord.x),base.y+(arc.y-chord.y),base.z+(arc.z-chord.z)};
    }
};
}

Basis interpolateBasis(const Basis& a,const Basis& b,float t) {
    if (t<=0) return a;
    if (t>=1) return b;
    auto orientation=[](const Basis& basis){
        auto [x,y,z]=basis;
        return rotation({int(x.x),int(y.x),int(z.x),int(x.y),int(y.y),int(z.y),
                         int(x.z),int(y.z),int(z.z),0,0,0});
    };
    Arc arc(orientation(a),orientation(b),t);
    Basis result={Vec{4096,0,0},Vec{0,4096,0},Vec{0,0,4096}};
    for (size_t i=0;i<3;++i) result[i]=arc.sample(result[i],a[i],b[i]);
    return result;
}

Model::Sample Model::interpolate(size_t from,size_t to,float t,const std::vector<float>& scales) const {
    Sample sample;
    sample.vertices.reserve(poses[from].size());
    if (!normals.empty()) sample.normals.reserve(normals[from].size());
    if (transforms.empty()) {
        // Flipbooks contain complete vertex cels, without part transforms.
        for (size_t i=0;i<poses[from].size();++i)
            sample.vertices.push_back(mix(poses[from][i],poses[to][i],t));
        if (!normals.empty()) for (size_t i=0;i<normals[from].size();++i)
            sample.normals.push_back(mix(normals[from][i],normals[to][i],t));
        return sample;
    }
    for (size_t i=0;i<parts.size();++i) {
        auto& a=transforms[from][i];
        auto& b=transforms[to][i];
        Arc arc(rotation(a),rotation(b),t);
        float scale=scales.empty() || scales[i]==0?1:scales[i];
        auto first=scaled(a,scale),last=scaled(b,scale);
        auto append=[&](Vec local,const auto& frames,auto& output,bool direction) {
            auto index=output.size();
            if (scale==1) output.push_back(arc.sample(local,frames[from][index],frames[to][index]));
            else output.push_back(arc.sample({local.x*scale,local.y*scale,local.z*scale},
                transform(first,local,direction),transform(last,local,direction)));
        };
        for (auto local:parts[i]) append(local,poses,sample.vertices,false);
        if (!partNormals.empty()) for (auto n:partNormals[i]) append(n,normals,sample.normals,true);
    }
    return sample;
}
