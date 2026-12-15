#pragma once
#include "renderer.h"
#include <windows.h>
#include <GL/gl.h>

// MAPLOAD.C ResolveMapPolys and MR_STAT.C resolve each corner to a whole
// texel before the GPU interpolates it. Scrolling is in texels as well.
struct PrimitiveUV {
    Image image;
    const float* view;
    int du=0,dv=0;

    void emitCorner(const Corner& c,Vec p) const {
        float u=int(c.u*(image.width-image.hitX)/255)+du;
        float v=int(c.v*(image.height-image.hitY)/255)+dv;
        project(u,v,p);
    }

    void environment(Vec p,Vec eye) const {
        // MAPASM.S addresses the full page. The exported 254x254
        // environment image excludes the one-pixel DupAll border.
        auto texel=[](float x,float camera,int size){
            int coord=(((int(x)-int(camera))>>5)+128)&255;
            return (coord-1)*(size/254.f);
        };
        project(texel(p.x,eye.x,image.width),texel(p.z,eye.z,image.height),p);
    }

private:
    void project(float u,float v,Vec p) const {
        // Cancel perspective correction with clip W for PSX affine UVs.
        float w=-(view[2]*p.x+view[6]*p.y+view[10]*p.z+view[14]);
        glTexCoord4f(u*w/image.width,v*w/image.height,0,w);
    }
};
