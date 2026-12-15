#pragma once
#include <windows.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <stdexcept>
#include <string_view>

// Resolve in the current GL context. Studio and the standalone player
// can use different pixel formats and drivers.
class RGBBlend {
    PFNGLBLENDEQUATIONPROC equation;
public:
    explicit RGBBlend(bool picking=false) : equation(reinterpret_cast<PFNGLBLENDEQUATIONPROC>(
        reinterpret_cast<void*>(wglGetProcAddress("glBlendEquation")))) {
        if (!equation) throw std::runtime_error("This OpenGL driver does not support subtractive blending.");
        glPushAttrib(GL_COLOR_BUFFER_BIT);
        if (picking) return;
        glEnable(GL_BLEND);
        // Qt composites the viewport using its alpha channel.
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_FALSE);
    }
    RGBBlend(const RGBBlend&)=delete;
    RGBBlend& operator=(const RGBBlend&)=delete;
    ~RGBBlend() { glPopAttrib(); }
    float set(std::string_view mode) const {
        bool subtract=mode=="Subtract";
        equation(subtract?GL_FUNC_REVERSE_SUBTRACT:GL_FUNC_ADD);
        glBlendFunc(GL_SRC_ALPHA,subtract || mode=="Add" || mode=="QuarterAdd"?GL_ONE:GL_ONE_MINUS_SRC_ALPHA);
        return mode=="Average"?.5f:mode=="QuarterAdd"?.25f:1.f;
    }
};
