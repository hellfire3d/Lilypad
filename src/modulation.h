#pragma once
#include <windows.h>
#include <GL/gl.h>
#include <GL/glext.h>

// Textured PSX primitives multiply by RGB / 128. GL clamps vertex
// colors before texturing, so apply the second half of the gain after
// modulation. Leave alpha alone for cutouts and semi-transparency.
class WorldModulation {
public:
    static constexpr float textured=1.f/256;
    static constexpr float plain=1.f/255;

    explicit WorldModulation(bool picking) {
        glPushAttrib(GL_TEXTURE_BIT);
        if (picking) return; // Studio supplies a primary-color combiner.
        glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_COMBINE);
        glTexEnvi(GL_TEXTURE_ENV,GL_COMBINE_RGB,GL_MODULATE);
        glTexEnvi(GL_TEXTURE_ENV,GL_SOURCE0_RGB,GL_TEXTURE);
        glTexEnvi(GL_TEXTURE_ENV,GL_SOURCE1_RGB,GL_PRIMARY_COLOR);
        glTexEnvi(GL_TEXTURE_ENV,GL_RGB_SCALE,2);
    }
    ~WorldModulation() { glPopAttrib(); }
    WorldModulation(const WorldModulation&)=delete;
    WorldModulation& operator=(const WorldModulation&)=delete;
};
