#include "playback.h"
#include "model.h"
#include <algorithm>
#include <cmath>

using namespace std::chrono_literals;

namespace {
constexpr int ticksPerSecond=30;

float mix(float a,float b,float t) {
    return a+(b-a)*t;
}
Vec mix(Vec a,Vec b,float t) {
    return {mix(a.x,b.x,t),mix(a.y,b.y,t),mix(a.z,b.z,t)};
}
bool moved(Vec a,Vec b) {
    return a.x!=b.x || a.y!=b.y || a.z!=b.z;
}
CameraView interpolateView(const CameraView& a,const CameraView& b,float t) {
    if (t<=0) return a;
    if (t>=1) return b;
    CameraView out{interpolateBasis(a.axes,b.axes,t),mix(a.eye,b.eye,t),{}};
    auto translation=[](const CameraView& view,int i) {
        auto axis=view.axes[i],eye=view.eye;
        return -(axis.x*eye.x+axis.y*eye.y+axis.z*eye.z)/4096;
    };
    // Rotate about the moving eye. Carry the original sub-unit rounding
    // error between ticks so the view meets each integer pose exactly.
    auto component=[&](int i,float from,float to) {
        return translation(out,i)+mix(from-translation(a,i),to-translation(b,i),t);
    };
    out.translation={component(0,a.translation.x,b.translation.x),
                     component(1,a.translation.y,b.translation.y),
                     component(2,a.translation.z,b.translation.z)};
    return out;
}
int mixRadius(int a,int b,float t) {
    return int(std::lround(a+(double(b)-a)*t));
}
}

Playback::Playback(const fs::path& runtime,const Document& doc,const Geometry& geometry,ModelLibrary& models,GuiViewport size,int initialTicks,LevelSession* session)
    : scene(runtime,doc,true,geometry,models,size,session),audio(models.directory()) {
    for (int i=0;i<initialTicks && !scene.leaving();++i) scene.step();
    if (initialTicks) scene.discardSounds();
    previous=current=view=scene.snapshot();
    last=Clock::now();
}

const Frame& Playback::advance(Clock::time_point now) {
    if (frozen || scene.leaving()) return view;
    // Scale elapsed time instead of rounding a tick to 33 ms. Limit catch-up
    // after a stall to the same quarter second as the original player.
    auto elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(now-last);
    last=now;
    phase+=std::clamp(elapsed,0ns,std::chrono::nanoseconds(250ms))*ticksPerSecond;
    if (phase>=1s) {
        do {
            previous=std::move(current);
            scene.step();
            audio.playFrame(scene.takeSounds());
            current=scene.snapshot();
            phase-=1s;
        } while (phase>=1s && !scene.leaving());
        view=current;
        if (scene.leaving()) return view;
    }
    interpolate();
    return view;
}

void Playback::pause(bool value) {
    if (frozen==value) return;
    frozen=value;
    audio.pause(value);
    last=Clock::now();
}

void Playback::stepOnce() {
    scene.step();
    scene.discardSounds();
    previous=current=view=scene.snapshot();
    phase=0ns;
    last=Clock::now();
}

void Playback::key(const char* name,bool down) {
    scene.key(name,down);
    if (!down) return;
    refresh();
}

void Playback::resizeGui(GuiViewport size) {
    if (scene.resizeGui(size,current)) view.gui=current.gui;
}

void Playback::click(float x,float y,float width,float height) {
    if (frozen || width<=0 || height<=0) return;
    const auto size=scene.viewportSize();
    scene.click(x*size.width/width,y*size.height/height);
    refresh();
}

void Playback::refresh() {
    // A key handler can cut straight to a pickup between ticks. Only reset
    // the channels it changed so ordinary held keys don't interrupt motion.
    Frame next=scene.snapshot();
    if (moved(current.camera.position,next.camera.position)) previous.camera.position=next.camera.position;
    if (current.camera.yaw!=next.camera.yaw) previous.camera.yaw=next.camera.yaw;
    if (current.camera.pitch!=next.camera.pitch) previous.camera.pitch=next.camera.pitch;
    if (current.camera.distance!=next.camera.distance) previous.camera.distance=next.camera.distance;
    if (next.camera.view.has_value()!=current.camera.view.has_value() ||
        (next.camera.view && (moved(current.camera.view->eye,next.camera.view->eye) ||
         moved(current.camera.view->axes[2],next.camera.view->axes[2]))))
        previous.camera.view=next.camera.view;
    if (moved(current.target,next.target)) previous.target=next.target;
    if (current.inner!=next.inner) previous.inner=next.inner;
    if (current.outer!=next.outer) previous.outer=next.outer;
    current=std::move(next);
    view=current;
    interpolate();
}

void Playback::interpolate() {
    if (previous.tick==current.tick) return;
    const float t=std::chrono::duration<float>(phase).count();
    const auto& a=previous.camera;
    const auto& b=current.camera;
    view.vertexOffsets.resize(std::max(current.vertexOffsets.size(),previous.vertexOffsets.size()));
    for (size_t i=0;i<view.vertexOffsets.size();++i) {
        Vec start=i<previous.vertexOffsets.size()?previous.vertexOffsets[i]:Vec{};
        Vec end=i<current.vertexOffsets.size()?current.vertexOffsets[i]:Vec{};
        view.vertexOffsets[i]=mix(start,end,t);
    }
    view.camera.position=mix(a.position,b.position,t);
    view.camera.distance=mix(a.distance,b.distance,t);
    view.camera.pitch=mix(a.pitch,b.pitch,t);
    view.camera.yaw=a.yaw+std::remainder(b.yaw-a.yaw,360.f)*t;
    if (a.view && b.view) view.camera.view=interpolateView(*a.view,*b.view,t);
    if (previous.cameraCut!=current.cameraCut) view.camera=b;
    for (size_t i=0;i<current.quads.size();++i) {
        auto& end=current.quads[i];
        if (!end.owner || previous.cameraCut!=current.cameraCut) continue;
        auto& list=previous.quads;
        auto from=std::find_if(list.begin(),list.end(),[&](const DrawQuad& q){
            return q.owner==end.owner && q.section==end.section && q.screenOffsets==end.screenOffsets;
        });
        if (from==list.end()) continue;
        auto& out=view.quads[i];
        if (end.screenOffsets) out.screenOrigin=mix(from->screenOrigin,end.screenOrigin,t);
        for (int j=0;j<4;++j) out.corners[j]=mix(from->corners[j],end.corners[j],t);
        out.v0=mix(from->v0,end.v0,t);
        out.v1=mix(from->v1,end.v1,t);
    }
    for (size_t i=0;i<view.ribbons.size() && i<previous.ribbons.size();i++) {
        const auto& from=previous.ribbons[i].points;
        const auto& to=current.ribbons[i].points;
        auto& out=view.ribbons[i].points;
        if (from.empty() || to.empty()) continue;
        out.resize(std::max(from.size(),to.size()));
        for (size_t j=0;j<out.size();j++) {
            const auto& p=from[std::min(j,from.size()-1)];
            const auto& q=to[std::min(j,to.size()-1)];
            out[j]={mix(p.center,q.center,t),mix(p.left,q.left,t),mix(p.right,q.right,t)};
        }
    }
    // Mesh slots stay in creation order even while hidden or destroyed.
    for (size_t i=0;i<current.meshes.size() && i<previous.meshes.size();++i) {
        const auto& start=previous.meshes[i];
        const auto& end=current.meshes[i];
        if (!start.visible || !end.visible || start.cut!=end.cut) continue;
        auto& item=view.meshes[i];
        // A virtual cel can span several ticks. Blend across the full hold,
        // including the interval that advances the integer pose index.
        if (start.model==end.model && start.animation==end.animation) {
            bool advanced=end.time==start.time+1;
            if (advanced || (end.time==start.time && end.poseProgress>=start.poseProgress)) {
                item.blendFrom=start.time;
                item.poseBlend=mix(start.poseProgress,advanced?1.f:end.poseProgress,t);
            }
        }
        item.position=mix(start.position,end.position,t);
        if (moved(start.axes[0],end.axes[0]) || moved(start.axes[1],end.axes[1]) || moved(start.axes[2],end.axes[2]))
            item.axes=interpolateBasis(start.axes,end.axes,t);
        item.scale=mix(start.scale,end.scale,t);
    }
    view.target=mix(previous.target,current.target,t);
    view.inner=mixRadius(previous.inner,current.inner,t);
    view.outer=mixRadius(previous.outer,current.outer,t);
    view.clear=mix(previous.clear,current.clear,t);
    view.ambient=mix(previous.ambient,current.ambient,t);
    view.lightDirection=mix(previous.lightDirection,current.lightDirection,t);
    view.lightColor=mix(previous.lightColor,current.lightColor,t);
    view.brightness=mix(previous.brightness,current.brightness,t);

    // Visibility and materials belong to the current tick. A removed pickup
    // shifts the visible list, so match the underlying objects before blending.
    const auto& old=previous.sprites;
    for (size_t i=0;i<current.sprites.size();++i) {
        auto& out=view.sprites[i];
        const auto& sprite=current.sprites[i];
        auto from=i<old.size()?old.begin()+i:old.end();
        if (from==old.end() || from->source!=sprite.source) {
            from=std::find_if(old.begin(),old.end(),[&](const Sprite& s){ return s.source==sprite.source; });
            if (from==old.end()) continue;
        }
        if (from->cut!=sprite.cut) continue;
        out.position=mix(from->position,sprite.position,t);
        if (sprite.depthOffset) continue; // Particle fades advance in discrete simulation ticks.
        out.tint=mix(from->tint,sprite.tint,t);
        out.imageTint=mix(from->imageTint,sprite.imageTint,t);
        out.glowScale=mix(from->glowScale,sprite.glowScale,t);
        out.scale=mix(from->scale,sprite.scale,t);
    }
}
