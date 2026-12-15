#include "world_lighting.h"
#include "world_shaders.h"
#include "light_projection.h"
#include "materials.h"
#include <windows.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <stdexcept>
#include <cstdio>

namespace {
template<class T> T proc(const char* name) {
    auto p=wglGetProcAddress(name);
    if (!p) throw std::runtime_error(std::string("Driver lacks ")+name);
    return reinterpret_cast<T>(reinterpret_cast<void*>(p));
}

struct ShadowTarget {
    PFNGLBINDFRAMEBUFFERPROC bind=proc<PFNGLBINDFRAMEBUFFERPROC>("glBindFramebuffer");
    PFNGLDELETEFRAMEBUFFERSPROC destroy=proc<PFNGLDELETEFRAMEBUFFERSPROC>("glDeleteFramebuffers");
    GLuint depth=0,buffer=0;
    ShadowTarget() {
        auto generate=proc<PFNGLGENFRAMEBUFFERSPROC>("glGenFramebuffers");
        auto attach=proc<PFNGLFRAMEBUFFERTEXTURE2DPROC>("glFramebufferTexture2D");
        auto check=proc<PFNGLCHECKFRAMEBUFFERSTATUSPROC>("glCheckFramebufferStatus");
        GLint target;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING,&target);
        generate(1,&buffer);
        bind(GL_FRAMEBUFFER,buffer);
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);
        glGenTextures(1,&depth);
        glBindTexture(GL_TEXTURE_2D,depth);
        glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,2048,2048,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        attach(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,depth,0);
        auto status=check(GL_FRAMEBUFFER);
        bind(GL_FRAMEBUFFER,target);
        if (status!=GL_FRAMEBUFFER_COMPLETE) {
            release();
            throw std::runtime_error("Cannot create a depth-only shadow map.");
        }
    }
    void release() {destroy(1,&buffer);glDeleteTextures(1,&depth);}
    ~ShadowTarget() {release();}
};
}

struct WorldLighting::Pipeline {
    PFNGLUSEPROGRAMPROC use=proc<PFNGLUSEPROGRAMPROC>("glUseProgram");
    PFNGLDELETEPROGRAMPROC destroy=proc<PFNGLDELETEPROGRAMPROC>("glDeleteProgram");
    PFNGLACTIVETEXTUREPROC activate=proc<PFNGLACTIVETEXTUREPROC>("glActiveTexture");
    PFNGLGETUNIFORMLOCATIONPROC location=proc<PFNGLGETUNIFORMLOCATIONPROC>("glGetUniformLocation");
    PFNGLUNIFORM1IPROC integer=proc<PFNGLUNIFORM1IPROC>("glUniform1i");
    PFNGLUNIFORM1FPROC scalar=proc<PFNGLUNIFORM1FPROC>("glUniform1f");
    PFNGLUNIFORM3FPROC vector=proc<PFNGLUNIFORM3FPROC>("glUniform3f");
    PFNGLUNIFORM3FVPROC color=proc<PFNGLUNIFORM3FVPROC>("glUniform3fv");
    PFNGLUNIFORMMATRIX4FVPROC matrix=proc<PFNGLUNIFORMMATRIX4FVPROC>("glUniformMatrix4fv");
    std::unique_ptr<ShadowTarget> shadow;
    GLuint program=0;
    GLint textured=-1,palette=-1,casting=-1,shadows=-1;
    bool receiving=true;
    Pipeline() {
        auto create=proc<PFNGLCREATESHADERPROC>("glCreateShader");
        auto source=proc<PFNGLSHADERSOURCEPROC>("glShaderSource");
        auto compile=proc<PFNGLCOMPILESHADERPROC>("glCompileShader");
        auto remove=proc<PFNGLDELETESHADERPROC>("glDeleteShader");
        auto attach=proc<PFNGLATTACHSHADERPROC>("glAttachShader");
        auto link=proc<PFNGLLINKPROGRAMPROC>("glLinkProgram");
        auto query=proc<PFNGLGETPROGRAMIVPROC>("glGetProgramiv");
        auto log=proc<PFNGLGETPROGRAMINFOLOGPROC>("glGetProgramInfoLog");
        program=proc<PFNGLCREATEPROGRAMPROC>("glCreateProgram")();
        auto stage=[&](GLenum type,const char* code) {
            auto shader=create(type);
            source(shader,1,&code,nullptr);
            compile(shader);
            attach(program,shader);
            remove(shader);
        };
        stage(GL_VERTEX_SHADER,worldVertex);
        stage(GL_FRAGMENT_SHADER,worldFragment);
        link(program);
        GLint linked=0;
        query(program,GL_LINK_STATUS,&linked);
        if (!linked) {
            char message[1024]={};
            log(program,sizeof(message),nullptr,message);
            destroy(program);
            throw std::runtime_error(std::string("World lighting failed. ")+message);
        }
        textured=location(program,"textured");
        palette=location(program,"palette[0]");
        casting=location(program,"casting");
        shadows=location(program,"shadows");
    }
    ~Pipeline() {destroy(program);}
};

WorldLighting::WorldLighting()=default;
WorldLighting::~WorldLighting()=default;

void WorldLighting::prepare(const Frame& frame,const float* view,const std::function<void()>& casters) {
    if (!options.facets && !options.shadows && !options.detail) return;
    try {
        if (!pipeline) pipeline=std::make_unique<Pipeline>();
        if (options.shadows && !pipeline->shadow) pipeline->shadow=std::make_unique<ShadowTarget>();
    } catch (const std::runtime_error& e) {
        std::fprintf(stderr,"%s\n",e.what());
        options.facets=options.detail=options.shadows=0;
        return;
    }
    auto& p=*pipeline;
    LightProjection light(frame,view);
    p.use(p.program);
    auto loc=[&](const char* name){return p.location(p.program,name);};
    p.integer(loc("shadowMap"),1);
    p.integer(loc("facets"),options.facets);
    p.receiving=true;
    p.integer(p.shadows,options.shadows);
    p.scalar(loc("reduction"),options.detail==1?0.65f:options.detail==2?1.f:0.f);
    p.vector(loc("sun"),light.sun.x,light.sun.y,light.sun.z);
    p.matrix(loc("lightMatrix"),1,GL_FALSE,light.matrix);
    if (options.shadows) {
        GLint previous;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING,&previous);
        glPushAttrib(GL_VIEWPORT_BIT|GL_ENABLE_BIT|GL_POLYGON_BIT);
        p.shadow->bind(GL_FRAMEBUFFER,p.shadow->buffer);
        glViewport(0,0,2048,2048);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(1.f,2.f);
        glClear(GL_DEPTH_BUFFER_BIT);
        p.integer(p.casting,1);
        active=true;
        auto restore=[&] {
            active=false;
            p.integer(p.casting,0);
            p.shadow->bind(GL_FRAMEBUFFER,previous);
            glPopAttrib();
            p.use(0);
        };
        try {casters();} catch (...) {restore();throw;}
        restore();
    } else p.use(0);
}

void WorldLighting::begin() {
    if (!pipeline || (!options.facets && !options.shadows && !options.detail)) return;
    active=true;
    if (options.shadows) {
        pipeline->activate(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D,pipeline->shadow->depth);
        pipeline->activate(GL_TEXTURE0);
    }
    pipeline->use(pipeline->program);
}
void WorldLighting::surface(const Image& image,bool receiveShadows) {
    if (!active) return;
    if (options.shadows && pipeline->receiving!=receiveShadows) {
        pipeline->integer(pipeline->shadows,receiveShadows?options.shadows:0);
        pipeline->receiving=receiveShadows;
    }
    pipeline->integer(pipeline->textured,image.handle!=0);
    static_assert(sizeof(Vec)==3*sizeof(float));
    if (options.detail && image.palette)
        pipeline->color(pipeline->palette,4,&image.palette->front().x);
}
void WorldLighting::end() {
    if (!active) return;
    pipeline->use(0);
    if (options.shadows) {
        pipeline->activate(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D,0);
        pipeline->activate(GL_TEXTURE0);
    }
    active=false;
}
