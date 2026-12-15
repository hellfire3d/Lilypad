#pragma once
#include "scene.h"

namespace face_visibility {
inline Vec position(const std::vector<Vec>& vertices,const Frame& frame,size_t index) {
    Vec p=vertices[index];
    if (index>=frame.vertexOffsets.size()) return p;
    auto d=frame.vertexOffsets[index];
    return {p.x+d.x,p.y+d.y,p.z+d.z};
}

// MAPASM.S and MR_M_* use positive NCLIP for 0,1,2 and negative for
// 1,2,3 after the importer changes MOF perimeter order to strip order.
// Evaluate the same winding before the perspective divide, with screen Y
// pointing down. The original submits the whole quad if either side passes.
inline bool front(Vec eye,Vec a,Vec b,Vec c) {
    const double x=b.x-a.x,y=b.y-a.y,z=b.z-a.z;
    const double u=c.x-a.x,v=c.y-a.y,w=c.z-a.z;
    return (y*w-z*v)*(a.x-eye.x)+(z*u-x*w)*(a.y-eye.y)+(x*v-y*u)*(a.z-eye.z)>0;
}

template<class Point>
inline bool visible(Vec eye,int count,Point point) {
    auto b=point(1),c=point(2);
    return front(eye,point(0),b,c) || (count==4 && front(eye,c,b,point(3)));
}

inline bool map(const Geometry& geometry,const Frame& frame,const Face& face,Vec eye) {
    return visible(eye,face.count,[&](int i){
        return position(geometry.vertices,frame,face.corners[i].vertex);
    });
}

inline bool model(const std::vector<Vec>& vertices,const Face& face,const float* view) {
    // The model-view transform includes the interpolated basis and scale.
    // Flipping both Y and Z for OpenGL preserves the winding.
    return visible({},face.count,[&](int i){
        auto p=vertices[face.corners[i].vertex];
        auto axis=[&](int k){return view[k]*p.x+view[k+4]*p.y+view[k+8]*p.z+view[k+12];};
        return Vec{axis(0),axis(1),axis(2)};
    });
}
}
