#include "renderer.h"
#include "modulation.h"
#include "primitive_uv.h"
#include "face_visibility.h"
#include "blending.h"
#include <windows.h>
#include <GL/gl.h>
#include <cmath>
#include <algorithm>
#include <cstdint>

namespace {
// mapasm.s places MAX_OT at ot_size - 1 and ENVMAP at ot_size - 2.
// Neither layer competes for depth with the platforms sitting on the water.
enum class Layer { Background, Environment, Solid, Translucent };
Layer layer(const Face& face) {
    if (face.flags&2) return Layer::Environment;
    if (face.flags&4) return Layer::Background;
    return face.translucent()?Layer::Translucent:Layer::Solid;
}

Vec lit(const Corner& c,const Frame& f,Vec p) {
    if (!f.darkness || f.outer<=f.inner) return c.color;
    // Original squared-distance falloff uses an integer 16.16 multiplier.
    int64_t x=p.x-f.target.x,y=p.y-f.target.y,z=p.z-f.target.z;
    int64_t d=x*x+y*y+z*z;
    auto factor=(128<<16)/(f.outer-f.inner);
    float value=d<f.inner?128:d>f.outer?0:128-((factor*(d-f.inner))>>16);
    return {value,value,value};
}

UVState animation(const Face& face,const Frame& frame) {
    if (face.scroll) {
        auto it=frame.uvOffsets.find(face.scroll);
        if (it!=frame.uvOffsets.end()) return it->second;
    }
    return {0,0,double(frame.tick)};
}

void drawFace(const std::vector<Vec>& vertices,const Face& face,const Frame& f,PrimitiveUV uv,Vec eye,
              bool wire,bool picking,float alpha) {
    auto image=uv.image;
    if (image.handle) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D,image.handle);
    } else glDisable(GL_TEXTURE_2D);
    float multiplier=f.brightness*(image.handle?WorldModulation::textured:WorldModulation::plain);
    glBegin(wire?GL_LINE_LOOP:GL_TRIANGLES);
    constexpr int order[]={0,1,2,2,1,3};
    for (int j=0;j<(wire?face.count:(face.count==3?3:6));j++) {
        auto& c=face.corners[wire?(face.count==3?j:quadLoop[j]):order[j]];
        auto p=face_visibility::position(vertices,f,c.vertex);
        auto rgb=wire?Vec{255,255,255}:lit(c,f,p);
        if (!picking) glColor4f(rgb.x*multiplier,rgb.y*multiplier,rgb.z*multiplier,alpha);
        if (image.handle) {
            if (face.flags&2) uv.environment(p,eye);
            else uv.emitCorner(c,p);
        }
        glVertex3f(p.x,p.y,p.z);
    }
    glEnd();
}


}

void renderWorld(Materials& materials,const Geometry& geometry,const Frame& f,int width,int height,bool wireframe,PickColor pick) {
    WorldModulation modulation(pick!=nullptr);
    auto& camera=f.camera;
    auto target=camera.position;
    glViewport(0,0,width,height);
    glClearColor(f.clear.x/255,f.clear.y/255,f.clear.z/255,1);
    if (pick) glClearColor(0,0,0,1);
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    double h=16.*camera.verticalSlope, w=h*width/std::max(height,1);
    glFrustum(-w,w,-h,h,16,camera.farPlane);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    if (camera.view) {
        auto [x,y,z]=camera.view->axes;
        auto t=camera.view->translation;
        const float matrix[]={x.x/4096,-y.x/4096,-z.x/4096,0,
                              x.y/4096,-y.y/4096,-z.y/4096,0,
                              x.z/4096,-y.z/4096,-z.z/4096,0,
                              t.x,-t.y,-t.z,1};
        glLoadMatrixf(matrix);
    } else {
        glTranslatef(0,0,-camera.distance);
        glRotatef(camera.pitch,1,0,0);
        glRotatef(camera.yaw,0,1,0);
        glScalef(1,-1,-1);
        glTranslatef(-target.x,-target.y,-target.z);
    }
    float m[16];
    glGetFloatv(GL_MODELVIEW_MATRIX,m);
    Vec eye=camera.view?camera.view->eye:Vec{target.x+m[2]*camera.distance,target.y+m[6]*camera.distance,target.z+m[10]*camera.distance};
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    if (pick) {
        glDisable(GL_BLEND);
        pick(-1);
    } else glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER,0);
    auto& lighting=materials.lighting;
    const bool styled=!pick && !wireframe;
    if (styled) lighting.prepare(f,m,[&] {
        for (const auto& face:geometry.faces) {
            auto pass=layer(face);
            if (pass==Layer::Background || pass==Layer::Environment) continue;
            auto state=animation(face,f);
            auto image=materials.lookup(face.material,state.imageTick,Materials::Usage::MapFace);
            if (face.translucent()) {
                if (!image.solid) continue;
                image=image.portion(false);
            }
            lighting.surface(image);
            drawFace(geometry.vertices,face,f,{image,m,state.u,state.v},eye,false,false,1);
        }
        renderModels(materials,f,nullptr,false,false,true);
    });
    for (auto pass:{Layer::Background,Layer::Environment,Layer::Solid,Layer::Translucent}) {
        if (pick && pass!=Layer::Solid) continue;
        glDepthMask(pass==Layer::Solid?GL_TRUE:GL_FALSE);
        RGBBlend blend(pick!=nullptr);
        if (styled) lighting.begin();
        std::string_view previous;
        float alpha=1;
        for (const auto& face:geometry.faces) {
            auto targetLayer=layer(face);
            bool solidPart=pass==Layer::Solid && targetLayer==Layer::Translucent && !wireframe;
            if (targetLayer!=pass && !solidPart) continue;
            if (f.cullFaces && !face_visibility::map(geometry,f,face,eye)) continue;
            auto state=animation(face,f);
            auto image=wireframe?Image{}:materials.lookup(face.material,state.imageTick,Materials::Usage::MapFace);
            if (solidPart && !image.solid) continue;
            bool translucent=face.translucent() && !wireframe && !solidPart;
            if (translucent && image.solid && pass!=Layer::Translucent) {
                // Background and environment faces stay in their own OT layer.
                blend.set("Opaque");
                lighting.surface(image);
                drawFace(geometry.vertices,face,f,{image.portion(false),m,state.u,state.v},eye,false,false,1);
                previous={};
            }
            std::string_view mode=translucent?std::string_view(face.blend):"Opaque";
            if (mode!=previous) alpha=blend.set(previous=mode);
            PrimitiveUV uv{face.translucent()?image.portion(translucent):image,m,state.u,state.v};
            lighting.surface(image);
            drawFace(geometry.vertices,face,f,uv,eye,wireframe,pick,alpha);
        }
        // MR_OT_FORCE_BACK places the mesh behind the environment layer.
        // Keep self-occlusion without writing depth into subsequent passes.
        if (pass==Layer::Background && !pick && !wireframe &&
            std::any_of(f.meshes.begin(),f.meshes.end(),[](const Mesh& item){return item.drawBehind;})) {
            glDepthMask(GL_TRUE);
            renderModels(materials,f,nullptr,false,true);
            glDepthMask(GL_FALSE);
            renderModels(materials,f,nullptr,true,true);
            glDepthMask(GL_TRUE);
            glClear(GL_DEPTH_BUFFER_BIT);
        }
        if (pass==Layer::Solid && styled) {
            lighting.end();
            renderQuads(materials,f,m,QuadLayer::Ground);
            lighting.begin();
        }
        if (!wireframe && (pass==Layer::Solid || pass==Layer::Translucent))
            renderModels(materials,f,pick,pass==Layer::Translucent);
        lighting.end();
        if (pass==Layer::Solid && styled)
            materials.occlusion.apply(width,height,lighting.options.occlusion);
    }
    if (!pick && !wireframe) renderQuads(materials,f,m,QuadLayer::World);
    renderSprites(materials,f,m,pick,SpritePass::Particles);
    if (!pick) renderRibbons(materials,f,m);
    renderSprites(materials,f,m,pick,SpritePass::Pickups);
    if (!pick && !wireframe) renderQuads(materials,f,m,QuadLayer::Foreground);
    glDepthMask(GL_TRUE);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_BLEND);
}

void render(Materials& materials,const Geometry& geometry,const Frame& f,int width,int height) {
    renderWorld(materials,geometry,f,width,height);
    renderGui(materials,f,width,height);
}
