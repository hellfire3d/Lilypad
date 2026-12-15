#include "decimal.h"
#include "viewport.h"
#include <QPainterPath>
#include <algorithm>
#include <cmath>

bool Viewport::selectZones(const Document& doc,const std::vector<int>& indices) {
    zoneParts.clear();
    std::set<int> zones;
    for (int i:indices) {
        const auto& node=doc.objects.at(i);
        if (node.type=="CameraZone") zones.insert(node.id);
        else if (node.type=="CameraRegion") zones.insert(node.parent);
        else return false;
    }
    if (zones.empty()) return false;
    for (int i=0;i<int(doc.objects.size());++i) {
        const auto& node=doc.objects[i];
        if ((node.type=="CameraZone" && zones.contains(node.id)) ||
            (node.type=="CameraRegion" && zones.contains(node.parent)))
            zoneParts.emplace(i,node);
    }
    for (int i:indices) objects.emplace(i,doc.objects[i]);
    return true;
}

namespace {
std::string coordinates(QVector3D p) {
    return decimal::number(p.x())+" "+decimal::number(p.y())+" "+decimal::number(p.z());
}

// MapDebugDisplayZoneRegion in mapdebug.c. The importer has already
// converted the inclusive tile range to inclusive world coordinates.
entities::Bounds rectangle(const Object& part) {
    auto lo=entities::field(part,"Minimum"),hi=entities::field(part,"Maximum");
    lo.setY(0);
    hi.setY(0);
    return {lo,hi+QVector3D(1,0,1),{},true};
}
}

entities::Objects entities::Drag::zoneEdits(const Objects& selected,const Objects& parts) const {
    Objects edits;
    if (!active() || parts.empty()) return edits;
    float delta=std::round(distance/handles::stud)*handles::stud;
    if (!delta) return edits;
    int k=axis.x()!=0?0:2;
    std::set<int> moving;
    for (const auto& [index,obj]:selected) {
        if (op==Operation::Move && obj.type=="CameraZone") moving.insert(obj.id);
        if (op==Operation::Extrude) {
            // Stop every selected edge together before any rectangle inverts.
            auto b=rectangle(obj);
            auto tiles=std::floor((b.hi[k]-b.lo[k]-1)/handles::stud);
            delta=std::max(delta,-std::max(0.f,tiles)*handles::stud);
        }
    }
    if (!delta) return edits;
    for (const auto& [index,obj]:parts) {
        if (!selected.contains(index) && !moving.contains(obj.parent)) continue;
        auto& fields=edits.emplace(index,obj).first->second.properties;
        auto shift=[&](const char* key){fields[key]=coordinates(field(obj,key)+axis*delta);};
        if (op==Operation::Move) {
            shift("Minimum");
            shift("Maximum");
            if (obj.type=="CameraZone") shift("PreviewOrigin");
        } else shift(axis[k]>0?"Maximum":"Minimum");
    }
    return edits;
}

std::set<int> Viewport::zoneHits(QRect box) const {
    std::set<int> hits;
    for (const auto& [index,part]:zoneParts) {
        auto b=rectangle(part);
        auto clip=[&](float x,float z){return transform*QVector4D(x,0,z,1);};
        std::array corners={clip(b.lo.x(),b.lo.z()),clip(b.hi.x(),b.lo.z()),
                            clip(b.hi.x(),b.hi.z()),clip(b.lo.x(),b.hi.z())};
        auto project=[this](QVector4D v) {
            return QPointF((1+v.x()/v.w())*width()/2,(1-v.y()/v.w())*height()/2);
        };
        for (int i=0;i<4;++i) {
            auto a=corners[i],b=corners[(i+1)%4];
            if (a.w()>b.w()) std::swap(a,b);
            const auto farPlane=frame.camera.farPlane;
            if (b.w()<16 || a.w()>=farPlane) continue;
            if (a.w()<16) a+=(b-a)*((16-a.w())/(b.w()-a.w()));
            if (b.w()>farPlane) b+=(a-b)*((farPlane-b.w())/(a.w()-b.w()));
            QPainterPath edge(project(a));
            edge.lineTo(project(b));
            if (edge.intersects(QRectF(box))) {hits.insert(index);break;}
        }
    }
    return hits;
}

entities::Bounds Viewport::zoneBounds(bool draw) const {
    auto edits=entityDrag.zoneEdits(objects,zoneParts);
    entities::Bounds result;
    if (draw) {
        glPushAttrib(GL_ENABLE_BIT|GL_CURRENT_BIT|GL_LINE_BIT);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_TEXTURE_2D);
    }
    for (const auto& [index,part]:zoneParts) {
        auto b=rectangle(edits.contains(index)?edits.at(index):part);
        bool selected=objects.contains(index);
        if (selected) {
            result.include(b.lo);
            result.include(b.hi);
        }
        if (draw) {
            glLineWidth(selected?3:1);
            b.draw(part.type=="CameraRegion"?QColor(0,128,0):palette().color(QPalette::Highlight));
        }
    }
    if (draw) glPopAttrib();
    return result;
}
