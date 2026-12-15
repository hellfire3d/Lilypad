#include "renderer.h"
#include "modulation.h"
#include "blending.h"
#include <algorithm>
#include <cmath>

namespace {
// Offset ordering depth without shifting the projected screen coordinates.
// One 1P ordering table slot spans two view-space distance units.
Vec viewPoint(Vec p,const float* m) {
    auto coord=[&](int i){return m[i]*p.x+m[i+4]*p.y+m[i+8]*p.z+m[i+12];};
    return {coord(0),coord(1),coord(2)};
}
void vertex(Vec p,float offset) {
    float z=p.z;
    float scale=z< -16 ? std::max(16.f,-z+offset*2)/(-z) : 1.f;
    glVertex3f(p.x*scale,p.y*scale,z*scale);
}

void draw(const DrawQuad& q,Image image,const float* m,float alpha) {
    Vec center;
    if (q.screenOffsets) {
        center=viewPoint(q.screenOrigin,m);
        if (center.z>=-16) return;
    }
    if (image.handle) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D,image.handle);
    } else glDisable(GL_TEXTURE_2D);
    float gain=image.handle?WorldModulation::textured:WorldModulation::plain;
    glBegin(GL_TRIANGLE_STRIP);
    for (int i=0;i<4;++i) {
        auto c=i<2?q.color:q.endColor;
        float v=i<2?q.v0:q.v1;
        glColor4f(c.x*gain,c.y*gain,c.z*gain,alpha);
        if (image.handle) {
            if (q.customUV) glTexCoord2f(q.uv[i].x,q.uv[i].y);
            else glTexCoord2f(i&1,std::floor(v*image.height)/image.height);
        }
        if (q.screenOffsets) {
            // Same 256-unit focal length as the HUD's WorldToScreen.
            float pixel=-center.z/256;
            auto p=q.corners[i];
            vertex({center.x+p.x*pixel,center.y-p.y*pixel,center.z},q.depthOffset);
        } else vertex(viewPoint(q.corners[i],m),q.depthOffset);
    }
    glEnd();
}
}

void renderQuads(Materials& materials,const Frame& frame,const float* m,QuadLayer layer) {
    auto matches=[layer](const DrawQuad& q){return q.layer==layer;};
    if (std::none_of(frame.quads.begin(),frame.quads.end(),matches)) return;
    RGBBlend blend;
    glPushAttrib(GL_ENABLE_BIT|GL_DEPTH_BUFFER_BIT|GL_CURRENT_BIT);
    glDepthMask(GL_FALSE);
    if (layer==QuadLayer::Foreground) glDisable(GL_DEPTH_TEST);
    glPushMatrix();
    glLoadIdentity();
    try {
        for (const auto& q:frame.quads) if (matches(q)) {
            auto image=materials.lookup(q.image,q.imageTick<0?frame.tick:q.imageTick);
            if (image.solid && q.blend!="Opaque") {
                draw(q,image.portion(false),m,blend.set("Opaque"));
                image=image.portion(true);
            }
            draw(q,image,m,blend.set(q.blend));
        }
    } catch (...) {
        glPopMatrix();
        glPopAttrib();
        throw;
    }
    glPopMatrix();
    glPopAttrib();
}
