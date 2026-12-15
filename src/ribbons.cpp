#include "renderer.h"
#include "modulation.h"
#include <windows.h>
#include <GL/gl.h>
#include <algorithm>
#include <cmath>

namespace {
void vertex(Vec p) { glVertex3f(p.x,p.y,p.z); }

void tip(const Ribbon& ribbon,Image image,const float* m) {
    if (!image.handle) return;
    const auto p=ribbon.points.back().center;
    auto coord=[&](int i){return m[i]*p.x+m[i+4]*p.y+m[i+8]*p.z+m[i+12];};
    float x=coord(0), y=coord(1), z=coord(2);
    if (z>=-16) return;
    // EFFECTS.C uses the last section's ordering-table depth and a
    // screen-space half-size in the original 256-unit projection.
    int otz=std::clamp((int(-z)>>1)+int(ribbon.depthOffset),1,4095);
    float radius=(std::floor(ribbon.tipSize/otz)+ribbon.pulse)*(-z/256);
    auto c=ribbon.tipColor;
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D,image.handle);
    constexpr auto gain=WorldModulation::textured;
    glColor3f(c.x*gain,c.y*gain,c.z*gain);
    glPushMatrix();
    glLoadIdentity();
    glBegin(GL_QUADS);
    glTexCoord2f(0,0); glVertex3f(x-radius,y+radius,z);
    glTexCoord2f(1,0); glVertex3f(x+radius,y+radius,z);
    glTexCoord2f(1,1); glVertex3f(x+radius,y-radius,z);
    glTexCoord2f(0,1); glVertex3f(x-radius,y-radius,z);
    glEnd();
    glPopMatrix();
}
}

void renderRibbons(Materials& materials,const Frame& frame,const float* modelView) {
    for (const auto& ribbon:frame.ribbons) {
        if (ribbon.points.size()<2) continue;
        auto image=materials.lookup(ribbon.image,frame.tick);
        glDepthMask(GL_FALSE);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE);
        glDisable(GL_TEXTURE_2D);
        auto c=ribbon.color;
        for (int side=0;side<2;++side) {
            glBegin(GL_TRIANGLE_STRIP);
            for (auto& p:ribbon.points) {
                glColor3f(c.x/255,c.y/255,c.z/255);
                vertex(p.center);
                glColor3f(0,0,0);
                vertex(side?p.left:p.right);
            }
            glEnd();
        }
        tip(ribbon,image,modelView);
    }
}
