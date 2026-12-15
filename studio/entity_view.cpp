#include "viewport.h"
#include <QOpenGLFramebufferObject>
#include <algorithm>

namespace {
QVector3D point(Vec p) {return {p.x,p.y,p.z};}
void encode(int index) {
    unsigned v=index+1;
    glColor3ub(v&255,(v>>8)&255,(v>>16)&255);
}
}

// Render the opaque surfaces and entities with their normal alpha tests.
// Keep texture alpha, replacing just RGB with a document slot for this pass.
std::set<int> Viewport::visibleObjects(QRect area) {
    auto ratio=devicePixelRatioF();
    int w=int(width()*ratio),h=int(height()*ratio);
    auto pixels=QRect(int(area.x()*ratio),int(area.y()*ratio),
                      std::max(1,int(area.width()*ratio)),std::max(1,int(area.height()*ratio)))
                      .intersected(QRect(0,0,w,h));
    if (pixels.isEmpty()) return {};
    QOpenGLFramebufferObject ids(w,h,QOpenGLFramebufferObject::Depth);
    if (!ids.isValid() || !ids.bind()) throw std::runtime_error("Cannot allocate the selection buffer");
    std::vector<std::array<unsigned char,4>> data(pixels.width()*pixels.height());
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    glPixelStorei(GL_PACK_ROW_LENGTH,0);
    glPixelStorei(GL_PACK_SKIP_ROWS,0);
    glPixelStorei(GL_PACK_SKIP_PIXELS,0);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    try {
        glDisable(GL_DITHER);
        glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_COMBINE);
        glTexEnvi(GL_TEXTURE_ENV,GL_COMBINE_RGB,GL_REPLACE);
        glTexEnvi(GL_TEXTURE_ENV,GL_SOURCE0_RGB,GL_PRIMARY_COLOR);
        renderWorld(*materials,geometry,frame,w,h,false,encode);
        glReadPixels(pixels.x(),h-pixels.bottom()-1,pixels.width(),pixels.height(),
                     GL_RGBA,GL_UNSIGNED_BYTE,data.data());
    } catch (...) {
        glPopClientAttrib();
        glPopAttrib();
        ids.release();
        throw;
    }
    glPopClientAttrib();
    glPopAttrib();
    ids.release();
    std::set<int> hits;
    for (auto p:data) {
        int code=p[0]+(p[1]<<8)+(p[2]<<16);
        if (code) hits.insert(code-1);
    }
    return hits;
}

int Viewport::objectAt(QPoint p) {
    if (!materials || simulation || wireframe) return -1;
    for (auto it=speakers.rbegin();it!=speakers.rend();++it)
        if (speakerRect(it->first,it->second).contains(p)) return it->first;
    makeCurrent();
    std::set<int> hits;
    try {hits=visibleObjects(QRect(p,QSize(1,1)));}
    catch (const std::exception& e) {doneCurrent();fail(e);return -1;}
    doneCurrent();
    return hits.empty()?-1:*hits.begin();
}

void Viewport::pickObjects(QPoint p,Qt::KeyboardModifiers mods,QRect box) {
    if (!materials || !picked) return;
    if (pathPoints.active()) {pickPathPoints(p,mods,box);return;}
    if (!points.empty()) {
        auto hits=pointHits(p,box);
        if (!hits.empty() || !box.isEmpty()) {
            picked(hits,mods);
            return;
        }
    }
    if (!zoneParts.empty()) {
        auto hits=zoneHits(box.isEmpty()?QRect(p,QSize(1,1)).adjusted(-4,-4,4,4):box);
        if (!hits.empty()) {
            if (box.isEmpty()) {
                // A new region initially shares all four edges with its parent.
                auto next=std::find_if(hits.begin(),hits.end(),[this](int i){return !objects.contains(i);});
                picked({next==hits.end()?*hits.begin():*next},mods);
            } else picked(hits,mods);
            return;
        }
    }
    if (box.isEmpty()) {
        int hit=objectAt(p);
        std::set<int> hits;
        if (hit>=0) hits.insert(hit);
        picked(hits,mods);
        return;
    }
    std::set<int> sources;
    for (const auto& [index,obj]:speakers) {
        auto icon=speakerRect(index,obj);
        if (box.intersects(icon)) sources.insert(index);
    }
    makeCurrent();
    std::set<int> hits;
    try {hits=visibleObjects(box);}
    catch (const std::exception& e) {doneCurrent();fail(e);return;}
    doneCurrent();
    hits.insert(sources.begin(),sources.end());
    picked(hits,mods);
}

void Viewport::selectObjects(const Document& doc,const std::vector<int>& indices) {
    objects.clear();
    bounds={};
    if (pathPoints.active()) {
        if (selectSegments(doc,indices)) {
            pathPoints.load(objects,true);
            update();
            return;
        }
        pathPoints={};
    }
    if (!pointField.empty() && selectLocalPoints(doc,indices)) {update();return;}
    if (selectZones(doc,indices)) {update();return;}
    if (selectSegments(doc,indices)) {update();return;}
    for (int index:indices) {
        const auto& obj=doc.objects.at(index);
        if (entities::isVolume(obj.type) && indices.size()==1 && volumeFrames.contains(obj.id)) {
            const auto& volume=volumeFrames.at(obj.id);
            if (volume.scale>0) {
                for (int i=0;i<3;++i) {
                    owner.setColumn(i,QVector4D(point(volume.parent[i])*(volume.scale/4096),0));
                    volumeWorld.setColumn(i,QVector4D(point(volume.axes[i])*(volume.scale/4096),0));
                }
                volumeWorld.setColumn(3,QVector4D(point(volume.center),1));
                objects.emplace(index,obj);
            }
        } else if (obj.type=="MeshEntity" || obj.type=="SpriteBillboard" || speakers.contains(index))
            objects.emplace(index,obj);
    }
    if (objects.size()!=indices.size()) objects.clear();
    update();
}

void Viewport::drawObjects(const QMatrix4x4& view) {
    bounds={};
    if (objects.empty()) return;
    auto color=palette().color(QPalette::Highlight);
    auto& first=objects.begin()->second;
    if (!points.empty()) {
        for (auto& [index,obj]:objects)
            for (auto p:points.at(index).positions) bounds.include(entityDrag.transform().map(p));
    } else if (pathPoints.active()) {
        for (auto& p:pathPoints.handles) if (p.selected) bounds.include(pathPoints.position(p));
    } else if (!zoneParts.empty()) {
        bounds=zoneBounds(true);
    } else if (first.type.ends_with("Segment")) {
        for (auto& [index,node]:objects) {
            for (auto p:routeLine(node.id)) bounds.include(point(p));
        }
        if (bounds.valid) bounds.draw(color);
    } else if (entities::isVolume(first.type)) {
        auto half=entities::volumeHalfSize(first);
        bounds={-half,half,volumeWorld,true};
        if (entityDrag.active()) bounds=entityDrag.volumePreview(first);
        bounds.draw(color);
    } else {
        size_t count=drawRanges();
        auto include=[&](const entities::Bounds& b){
            if (!b.valid) return;
            bounds.include(b.lo);
            bounds.include(b.hi);
            b.draw(color);
            ++count;
        };
        for (const auto& m:frame.meshes) if (objects.contains(m.editorIndex) && !m.model.empty()) {
            const auto& model=models->get(m.model);
            auto world=entities::matrix(m);
            entities::Bounds b;
            for (auto p:model.vertices(model.pose(m.animation,m.time))) b.include(world.map(point(p)));
            include(b);
        }
        auto inverse=view.inverted();
        for (const auto& s:frame.sprites) if (objects.contains(s.editorIndex)) {
            auto center=point(s.position);
            auto half=spriteHalfSize(materials->lookup(s.image,s.frameAt(frame.tick)),-view.map(center).z(),s.scale,s.worldSize,s.depthOffset);
            entities::Bounds b;
            for (int i:{-1,1}) for (int j:{-1,1})
                b.include(center+inverse.mapVector({i*half.x,j*half.y,0}));
            include(b);
        }
        if (count!=objects.size()) bounds.valid=false;
    }
    if (!bounds.valid || operation==Operation::Select) return;
    rig=handles::layout(bounds.lo,bounds.hi,view.inverted().map(QVector3D()),bounds.world);
    if (!zoneParts.empty()) rig[1].radius=rig[4].radius=0;
    handles::draw(rig,operation,geometry);
}
