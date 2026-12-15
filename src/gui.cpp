#include "renderer.h"
#include "blending.h"
#include <algorithm>

namespace {
void color(Vec rgb,float opacity) {
    glColor4f(rgb.x/255,rgb.y/255,rgb.z/255,opacity);
}
void quad(float x,float y,float w,float h,Vec left,Vec right,float alpha,
          float u=0,float v=0,float du=1,float dv=1) {
    glBegin(GL_QUADS);
    color(left,alpha);
    glTexCoord2f(u,v); glVertex2f(x,y);
    glTexCoord2f(u,v+dv); glVertex2f(x,y+h);
    color(right,alpha);
    glTexCoord2f(u+du,v+dv); glVertex2f(x+w,y+h);
    glTexCoord2f(u+du,v); glVertex2f(x+w,y);
    glEnd();
}
void drawControl(const Control& control,Image image,Vec p,Vec s,float alpha) {
    auto c=control.color;
    if (image.handle) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D,image.handle);
    } else glDisable(GL_TEXTURE_2D);
    if (control.type=="TextLabel" || control.type=="TextButton") {
        if (!image.handle) return;
        // GAMEFONT.C std_font_chars, ASCII, 32 cells per row.
        const float glyph=8*control.pixelScale;
        int count=int(std::min(float(control.text.size()),(s.x+.001f)/glyph));
        float x=p.x+(s.x-count*glyph)*control.textAlignment;
        for (int i=0;i<count;++i) {
            unsigned ch=static_cast<unsigned char>(control.text[i]);
            if (ch<32 || ch>126) continue;
            int index=int(ch)-32;
            quad(x+i*glyph,p.y,glyph,glyph,c,c,alpha,(index%32)*8.f/image.width,
                 (index/32)*8.f/image.height,8.f/image.width,8.f/image.height);
        }
    } else if (image.handle || control.type=="Frame")
        quad(p.x,p.y,s.x,s.y,c,control.endColor,alpha);
}
}

void renderGui(Materials& materials,const Frame& frame,int width,int height) {
    if (frame.gui.empty() || width<=0 || height<=0) return;
    RGBBlend blend;
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0,width,height,0,-1,1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    for (const auto& control:frame.gui) {
        auto p=control.position,s=control.size;
        if (s.x<=0 || s.y<=0 || control.opacity<=0 || control.pixelScale<=0) continue;
        auto image=materials.lookup(control.image,control.frameAt(frame.tick));
        if (image.solid && !control.blend.empty() && control.blend!="Normal" && control.blend!="Opaque") {
            drawControl(control,image.portion(false),p,s,control.opacity*blend.set("Normal"));
            image=image.portion(true);
        }
        drawControl(control,image,p,s,control.opacity*blend.set(control.blend));
    }
    glDisable(GL_TEXTURE_2D);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}
