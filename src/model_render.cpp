#include "renderer.h"
#include "modulation.h"
#include "blending.h"
#include "primitive_uv.h"
#include "face_visibility.h"
#include <windows.h>
#include <GL/gl.h>
#include <algorithm>
#include <cmath>

namespace {
// MR_LIGHT uses the light's Z axis as a row in the light matrix. Rotate
// that row into the object's local axes before evaluating its MOF normals.
Vec localLight(Vec axis,const Basis& basis) {
    float length=std::sqrt(axis.x*axis.x+axis.y*axis.y+axis.z*axis.z);
    if (!length) return {};
    auto dot=[&](Vec v){return (v.x*axis.x+v.y*axis.y+v.z*axis.z)/(4096*length);};
    return {dot(basis[0]),dot(basis[1]),dot(basis[2])};
}

// MR_LIGHT.C scales the chosen ambient and directional light separately.
Vec scaleColour(Vec c,Vec tint) {
    return {std::floor(c.x*tint.x/128),std::floor(c.y*tint.y/128),std::floor(c.z*tint.z/128)};
}
Vec shade(Vec ambient,Vec parallel,Vec light,Vec normal,Vec color) {
    float d=std::max(0.f,(normal.x*light.x+normal.y*light.y+normal.z*light.z)/4096);
    return {color.x*(ambient.x+d*parallel.x)/256,
            color.y*(ambient.y+d*parallel.y)/256,
            color.z*(ambient.z+d*parallel.z)/256};
}

void draw(Materials& materials,const Frame& frame,const Mesh& item,PickColor pick,bool translucent,const RGBBlend& blend,bool shadow) {
    if (pick) pick(item.editorIndex);
    const auto& model=materials.model(item.model);
    if (translucent && !model.hasTranslucency) return;
    auto pose=model.pose(item.animation,item.time);
    std::vector<float> scales;
    bool scaled=false;
    if (!item.parts.empty() && !model.vertexParts.empty()) {
        scales.resize(model.namedParts().size(),1);
        for (const auto& overridePart:item.parts) {
            auto part=model.namedParts().find(overridePart.name);
            if (part==model.namedParts().end()) continue;
            scales[part->second]=overridePart.scale;
            if (overridePart.scale!=0) scaled=true;
        }
    }
    Model::Sample sample;
    auto from=pose;
    if (item.blendFrom>=0 && materials.lighting.options.smoothModels(item.interpolate)) {
        from=model.pose(item.animation,item.blendFrom);
        if (item.blendFrom==item.time && item.poseBlend>0) {
            auto next=item.time+1;
            if (item.looped || next%model.duration(item.animation)!=0)
                pose=model.pose(item.animation,next);
        }
    }
    if (scaled || from!=pose) sample=model.interpolate(from,pose,from==pose?1:item.poseBlend,scales);
    const auto& positions=sample.vertices.empty()?model.vertices(pose):sample.vertices;
    Vec light=localLight(frame.lightDirection,item.axes);
    Vec ambient=scaleColour(item.ambient,item.tint),parallel=scaleColour(frame.lightColor,item.tint);
    glPushMatrix();
    glTranslatef(item.position.x,item.position.y,item.position.z);
    auto [x,y,z]=item.axes;
    float s=item.scale/4096;
    const float matrix[]={x.x*s,x.y*s,x.z*s,0,y.x*s,y.y*s,y.z*s,0,z.x*s,z.y*s,z.z*s,0,0,0,0,1};
    glMultMatrixf(matrix);
    float view[16];
    glGetFloatv(GL_MODELVIEW_MATRIX,view);
    const bool cull=frame.cullFaces && !shadow && !pick && !item.doubleSided;
    const double imageTick=item.imageTick+(item.editorIndex>=0?frame.tick*item.imageStep:0);
    for (size_t i=0;i<model.faces.size();++i) {
        const auto& face=model.faces[i];
        // Rigid MOF primitives belong to one part, including in the picking pass.
        if (!scales.empty() && !scales[model.vertexParts.at(face.corners[0].vertex)]) continue;
        if (translucent && !face.translucent()) continue;
        if (cull && !face_visibility::model(positions,face,view)) continue;
        auto image=materials.lookup(face.material,imageTick);
        if (!pick && face.translucent()) {
            if (!translucent && !image.solid) continue;
            image=image.portion(translucent);
        }
        float alpha=translucent?blend.set(face.blend):1.f;
        PrimitiveUV uv{image,view};
        materials.lighting.surface(image,shadow || item.receiveShadows);
        if (image.handle) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D,image.handle);
        } else glDisable(GL_TEXTURE_2D);
        float factor=frame.brightness*(image.handle?WorldModulation::textured:WorldModulation::plain);
        glBegin(GL_TRIANGLE_STRIP);
        for (int j=0;j<face.count;++j) {
            const auto& c=face.corners[j];
            auto rgb=c.color;
            if (!model.shades.empty() && !materials.lighting.faceted())
                rgb=shade(ambient,parallel,light,(sample.normals.empty()?model.directions(pose):sample.normals)[model.shades[i][j]],rgb);
            else rgb=scaleColour(rgb,item.tint);
            const auto& p=positions[c.vertex];
            if (!pick) glColor4f(rgb.x*factor,rgb.y*factor,rgb.z*factor,alpha);
            if (image.handle) uv.emitCorner(c,p);
            glVertex3f(p.x,p.y,p.z);
        }
        glEnd();
    }
    glPopMatrix();
}
}

void renderModels(Materials& materials,const Frame& frame,PickColor pick,bool translucent,bool behind,bool shadow) {
    RGBBlend blend(pick!=nullptr);
    if (!translucent) blend.set("Opaque");
    for (const auto& item:frame.meshes)
        if (item.visible && !item.model.empty() && (pick || item.drawBehind==behind))
            draw(materials,frame,item,pick,translucent,blend,shadow);
}
