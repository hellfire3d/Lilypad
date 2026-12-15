#include "ambient_occlusion.h"
#include "occlusion_shader.h"
#include <windows.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <cstdio>
#include <stdexcept>
#include <string>

namespace {
template<class T> T procedure(const char* name) {
    auto p=wglGetProcAddress(name);
    if (!p) throw std::runtime_error(std::string("Ambient occlusion requires ")+name);
    return reinterpret_cast<T>(reinterpret_cast<void*>(p));
}
struct ScreenProgram {
    PFNGLUSEPROGRAMPROC use=procedure<PFNGLUSEPROGRAMPROC>("glUseProgram");
    PFNGLUNIFORM1FPROC set1=procedure<PFNGLUNIFORM1FPROC>("glUniform1f");
    PFNGLUNIFORM2FPROC set2=procedure<PFNGLUNIFORM2FPROC>("glUniform2f");
    PFNGLUNIFORM4FPROC set4=procedure<PFNGLUNIFORM4FPROC>("glUniform4f");
    PFNGLDELETEPROGRAMPROC destroy=procedure<PFNGLDELETEPROGRAMPROC>("glDeleteProgram");
    GLuint program=0;
    GLint pixel=-1,projection=-1,level=-1;

    explicit ScreenProgram(const char* text) {
        auto create=procedure<PFNGLCREATESHADERPROC>("glCreateShader");
        auto source=procedure<PFNGLSHADERSOURCEPROC>("glShaderSource");
        auto compile=procedure<PFNGLCOMPILESHADERPROC>("glCompileShader");
        auto remove=procedure<PFNGLDELETESHADERPROC>("glDeleteShader");
        auto make=procedure<PFNGLCREATEPROGRAMPROC>("glCreateProgram");
        auto attach=procedure<PFNGLATTACHSHADERPROC>("glAttachShader");
        auto link=procedure<PFNGLLINKPROGRAMPROC>("glLinkProgram");
        auto query=procedure<PFNGLGETPROGRAMIVPROC>("glGetProgramiv");
        auto log=procedure<PFNGLGETSHADERINFOLOGPROC>("glGetShaderInfoLog");
        auto uniform=procedure<PFNGLGETUNIFORMLOCATIONPROC>("glGetUniformLocation");
        GLuint shader=create(GL_FRAGMENT_SHADER);
        source(shader,1,&text,nullptr);
        compile(shader);
        program=make();
        attach(program,shader);
        link(program);
        GLint linked=0;
        query(program,GL_LINK_STATUS,&linked);
        char message[1024]={};
        if (!linked) log(shader,sizeof(message),nullptr,message);
        remove(shader);
        if (!linked) {
            destroy(program);
            throw std::runtime_error(std::string("Ambient occlusion shader failed. ")+message);
        }
        pixel=uniform(program,"pixel");
        projection=uniform(program,"projection");
        level=uniform(program,"strength");
    }
    ~ScreenProgram() { destroy(program); }
    void draw(int w,int h,const GLfloat* m,int strength) const {
        use(program);
        set1(level,float(strength));
        set2(pixel,1.f/w,1.f/h);
        set4(projection,1.f/m[0],1.f/m[5],m[10],m[14]);
        glRectf(-1,-1,1,1);
        use(0);
    }
};

void allocate(GLuint texture,int w,int h,bool depth) {
    glBindTexture(GL_TEXTURE_2D,texture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D,0,depth?GL_DEPTH_COMPONENT24:GL_RGBA16F,w,h,0,
                 depth?GL_DEPTH_COMPONENT:GL_RGBA,depth?GL_UNSIGNED_INT:GL_FLOAT,nullptr);
}
}

struct AmbientOcclusion::Pass {
    ScreenProgram horizon{occlusionShader},resolve{resolveShader};
    PFNGLBINDFRAMEBUFFERPROC bind=procedure<PFNGLBINDFRAMEBUFFERPROC>("glBindFramebuffer");
    PFNGLFRAMEBUFFERTEXTURE2DPROC attach=procedure<PFNGLFRAMEBUFFERTEXTURE2DPROC>("glFramebufferTexture2D");
    PFNGLDELETEFRAMEBUFFERSPROC destroy=procedure<PFNGLDELETEFRAMEBUFFERSPROC>("glDeleteFramebuffers");
    PFNGLCHECKFRAMEBUFFERSTATUSPROC check=procedure<PFNGLCHECKFRAMEBUFFERSTATUSPROC>("glCheckFramebufferStatus");
    GLuint buffer=0,depth=0,visibility=0;
    int width=0,height=0;

    Pass() {
        procedure<PFNGLGENFRAMEBUFFERSPROC>("glGenFramebuffers")(1,&buffer);
        glGenTextures(1,&depth);
        glGenTextures(1,&visibility);
    }
    ~Pass() {
        destroy(1,&buffer);
        glDeleteTextures(1,&depth);
        glDeleteTextures(1,&visibility);
    }
    void draw(int w,int h,int strength) {
        GLfloat m[16];
        GLint target;
        glGetFloatv(GL_PROJECTION_MATRIX,m);
        glGetIntegerv(GL_FRAMEBUFFER_BINDING,&target);
        glPushAttrib(GL_COLOR_BUFFER_BIT|GL_ENABLE_BIT|GL_DEPTH_BUFFER_BIT|GL_TEXTURE_BIT|GL_TRANSFORM_BIT);
        if (width!=w || height!=h) {
            allocate(depth,w,h,true);
            allocate(visibility,w,h,false);
            bind(GL_FRAMEBUFFER,buffer);
            attach(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,visibility,0);
            auto status=check(GL_FRAMEBUFFER);
            bind(GL_FRAMEBUFFER,target);
            if (status!=GL_FRAMEBUFFER_COMPLETE) {
                glPopAttrib();
                throw std::runtime_error("Ambient occlusion requires a floating-point render target.");
            }
            width=w;
            height=h;
        }
        glBindTexture(GL_TEXTURE_2D,depth);
        glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,0,0,w,h);
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        glDisable(GL_ALPHA_TEST);
        glDisable(GL_BLEND);
        glMatrixMode(GL_PROJECTION);
        glPushMatrix();
        glLoadIdentity();
        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();
        glLoadIdentity();
        bind(GL_FRAMEBUFFER,buffer);
        horizon.draw(w,h,m,strength);
        bind(GL_FRAMEBUFFER,target);
        glBindTexture(GL_TEXTURE_2D,visibility);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ZERO,GL_SRC_COLOR);
        resolve.draw(w,h,m,strength);
        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glPopAttrib();
    }
};

AmbientOcclusion::AmbientOcclusion()=default;
AmbientOcclusion::~AmbientOcclusion()=default;

void AmbientOcclusion::apply(int width,int height,int strength) {
    if (failed || !strength || width<=0 || height<=0) return;
    try {
        if (!pass) pass=std::make_unique<Pass>();
        pass->draw(width,height,strength);
    } catch (const std::runtime_error& error) {
        // Older compatibility drivers can still run the fixed-function game.
        failed=true;
        std::fprintf(stderr,"%s Disabling ambient occlusion for this view.\n",error.what());
    }
}
