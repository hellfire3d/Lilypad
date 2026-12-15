#include "renderer.h"
#include "modulation.h"
#include "blending.h"
#include <cstdint>
#include <algorithm>
#include <cmath>

Vec spriteHalfSize(Image im,float distance,float scale,bool worldSize,std::optional<float> depthOffset) {
    if (!im.handle || !(scale>0 && scale<32768)) return {};
    const int fixed=int(scale*65536);
    // MR_SPRT.C computes full dimensions in world units before halving.
    if (worldSize) {
        auto half=[&](int size){return float(uint16_t((int64_t(size)*fixed)>>16)>>1);};
        return distance>0 ? Vec{half(im.width),half(im.height),0} : Vec{};
    }
    // PARTICLE.C Pickup_disp, 1P OT size 4096, view distance 8192.
    int depth=(int(distance)>>1)+int(depthOffset.value_or(-16));
    if (depth<=0 || depth>=4096) return {};
    if (depthOffset) {
        auto half=[&](int pixels){return std::floor(pixels*scale*256/depth);};
        if (half(im.width)>=96) return {};
        return {half(im.width)*(distance/256),half(im.height)*(distance/256),0};
    }
    auto half=[&](int size){return ((int64_t(size)*fixed/depth)>>8)*(distance/256);};
    return {half(im.width),half(im.height),0};
}

namespace {
void drawSprite(Image im,Vec p,Vec color,Vec half,float alpha,bool picking) {
    auto [hx,hy,unused]=half;
    glBindTexture(GL_TEXTURE_2D,im.handle);
    constexpr auto gain=WorldModulation::textured;
    if (!picking) glColor4f(color.x*gain,color.y*gain,color.z*gain,alpha);
    glBegin(GL_QUADS);
    glTexCoord2f(0,0); glVertex3f(p.x-hx,p.y+hy,p.z);
    glTexCoord2f(1,0); glVertex3f(p.x+hx,p.y+hy,p.z);
    glTexCoord2f(1,1); glVertex3f(p.x+hx,p.y-hy,p.z);
    glTexCoord2f(0,1); glVertex3f(p.x-hx,p.y-hy,p.z);
    glEnd();
}
void drawLayer(Image image,Vec p,Vec tint,float scale,const std::string& mode,const RGBBlend& blend,
               bool picking,bool worldSize,std::optional<float> offset) {
    auto half=spriteHalfSize(image,-p.z,scale,worldSize,offset);
    if (!half.x || !half.y) return;
    if (offset && p.z < -16) {
        // Bias depth without moving the projected center or resizing the image.
        float factor=std::max(16.f,-p.z+*offset*2)/(-p.z);
        p={p.x*factor,p.y*factor,p.z*factor};
        half={half.x*factor,half.y*factor,0};
    }
    if (picking) {
        drawSprite(image,p,tint,half,1,true);
        return;
    }
    if (mode!="Opaque" && image.solid) {
        drawSprite(image.portion(false),p,tint,half,blend.set("Opaque"),false);
        image=image.portion(true);
    }
    drawSprite(image,p,tint,half,blend.set(mode),false);
}
}

void renderSprites(Materials& materials,const Frame& f,const float* m,PickColor pick,SpritePass pass) {
    glEnable(GL_TEXTURE_2D);
    glPushMatrix();
    glLoadIdentity();
    RGBBlend blend(pick!=nullptr);
    for (const auto& item:f.sprites) {
        if (item.depthOffset.has_value()!=(pass==SpritePass::Particles)) continue;
        auto p=item.position;
        auto coord=[&](int i){return m[i]*p.x+m[i+4]*p.y+m[i+8]*p.z+m[i+12];};
        Vec view{coord(0),coord(1),coord(2)};
        // ENTITY_BOOK_XZ_PARALLEL_TO_CAMERA projects the path heading onto
        // the camera axes. Keep the projected length for foreshortening.
        const auto t=item.tangent;
        const bool aligned=t.x || t.y || t.z;
        if (aligned) {
            float dx=(m[0]*t.x+m[4]*t.y+m[8]*t.z)/4096.f;
            float dy=-(m[1]*t.x+m[5]*t.y+m[9]*t.z)/4096.f;
            const float basis[]={-dy,-dx,0,0, dx,-dy,0,0, 0,0,1,0, view.x,view.y,0,1};
            glPushMatrix();
            glMultMatrixf(basis);
            view.x=view.y=0;
        }
        if (pick) pick(item.editorIndex);
        auto tick=item.frameAt(f.tick);
        if (!pick && !item.glow.empty() && item.glowScale>0)
            drawLayer(materials.lookup(item.glow,tick),view,item.tint,item.glowScale,item.glowBlend,blend,false,false,item.depthOffset);
        if (!item.image.empty())
            drawLayer(materials.lookup(item.image,tick),view,item.imageTint,item.scale,item.blend,blend,pick,item.worldSize,item.depthOffset);
        if (aligned) glPopMatrix();
    }
    glPopMatrix();
}
