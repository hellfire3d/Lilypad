#include "decimal.h"
#include "entity_tools.h"
#include <QColor>
#include <QtGui/qopengl.h>
#include <algorithm>
#include <cmath>
#include <sstream>

namespace entities {
namespace {
QVector3D point(Vec p) {return {p.x,p.y,p.z};}
std::string number(float v) {return decimal::number(v);}
}
std::string text(QVector3D p) {return number(p.x())+" "+number(p.y())+" "+number(p.z());}

namespace {
template<class Items,class F>
void visit(Items& items,const Items& source,const Objects& selected,F apply) {
    for (size_t i=0;i<items.size();++i)
        if (selected.contains(items[i].editorIndex)) apply(items[i],source[i]);
}
}

QVector3D field(const Object& obj,const char* key) {
    auto it=obj.properties.find(key);
    if (it==obj.properties.end()) return {};
    std::istringstream input(it->second);
    QVector3D value;
    input>>value[0]>>value[1]>>value[2];
    return value;
}

QMatrix4x4 matrix(const Mesh& m) {
    QMatrix4x4 world;
    for (int i=0;i<3;++i) world.setColumn(i,QVector4D(point(m.axes[i])*(m.scale/4096),0));
    world.setColumn(3,QVector4D(point(m.position),1));
    return world;
}

void Bounds::include(QVector3D p) {
    if (!valid) lo=hi=p;
    valid=true;
    for (int i=0;i<3;++i) {lo[i]=std::min(lo[i],p[i]);hi[i]=std::max(hi[i],p[i]);}
}

void Bounds::draw(QColor color) const {
    glColor3f(color.redF(),color.greenF(),color.blueF());
    glPushMatrix();
    glMultMatrixf(world.constData());
    glBegin(GL_LINES);
    for (int i=0;i<8;++i) {
        QVector3D p(i&1?hi.x():lo.x(),i&2?hi.y():lo.y(),i&4?hi.z():lo.z());
        for (int k=0;k<3;++k) if (!(i&(1<<k))) {
            auto q=p;
            q[k]=hi[k];
            glVertex3f(p.x(),p.y(),p.z());
            glVertex3f(q.x(),q.y(),q.z());
        }
    }
    glEnd();
    glPopMatrix();
}

bool Drag::begin(const handles::Rig& rig,const QMatrix4x4& view,QSize size,QPoint p,Operation mode,const Bounds& b) {
    if (!b.valid || !AxisDrag::begin(rig,view,size,p,mode)) return false;
    initial=b;
    distance=0;
    change.setToIdentity();
    return true;
}

namespace {
int cylinderAxis(const Object& obj) {
    if (obj.type!="CollisionCylinder") return -1;
    const auto& axis=obj.properties.at("Axis");
    return axis=="\"X\""?0:axis=="\"Y\""?1:2;
}
}

QVector3D volumeHalfSize(const Object& obj) {
    if (obj.type=="CollisionBox") return field(obj,"HalfSize");
    float r=std::sqrt(field(obj,"RadiusSquared").x());
    QVector3D half(r,r,r);
    if (int k=cylinderAxis(obj);k>=0) half[k]=field(obj,"HalfLength").x();
    return half;
}

Bounds Drag::volumePreview(const Object& obj) const {
    auto b=initial;
    auto delta=b.world.inverted().mapVector(axis*distance);
    if (op==Operation::Move) {b.lo+=delta;b.hi+=delta;}
    else {
        auto local=b.world.inverted().mapVector(axis);
        for (int k=0;k<3;++k) if (std::abs(local[k])>local.length()*.5f) {
            auto& edge=local[k]>0?b.hi[k]:b.lo[k];
            edge+=delta[k];
            float minimum=std::min(2.f,initial.hi[k]-initial.lo[k]);
            if (b.hi[k]-b.lo[k]<minimum)
                edge=local[k]>0?b.lo[k]+minimum:b.hi[k]-minimum;
            // Keep the opposite handle anchored. Radial drags resize
            // the other radial axes about their original centers.
            int axial=cylinderAxis(obj);
            if (obj.type!="CollisionBox" && k!=axial) {
                float r=(b.hi[k]-b.lo[k])*.5f;
                for (int i=0;i<3;++i) if (i!=k && i!=axial) {
                    float center=(initial.lo[i]+initial.hi[i])*.5f;
                    b.lo[i]=center-r;
                    b.hi[i]=center+r;
                }
            }
        }
    }
    return b;
}

void Drag::move(const QMatrix4x4& view,QSize size,QPoint p,const Frame& original,Frame& preview,const Objects& selected,handles::Snap snap) {
    distance=displacement(view,size,p,distance,snap);
    const auto& type=selected.begin()->second.type;
    if (isVolume(type) || type=="CameraZone" || type=="CameraRegion") return;
    change.setToIdentity();
    float ratio=1;
    if (op==Operation::Move) change.translate(axis*distance);
    else {
        auto diag=initial.hi-initial.lo;
        float span=std::abs(QVector3D::dotProduct(diag,axis));
        if (span==0) return;
        ratio=std::max(std::min(1.f,1.f/span),1+distance/span);
        auto pivot=(initial.hi+initial.lo-axis*span)*.5f;
        change.translate(pivot);
        change.scale(ratio);
        change.translate(-pivot);
    }
    if (type.ends_with("Segment")) return;
    auto apply=[&](auto& item,const auto& src){
        auto pos=change.map(point(src.position));
        item.position={pos.x(),pos.y(),pos.z()};
        item.scale=src.scale*ratio;
    };
    visit(preview.meshes,original.meshes,selected,apply);
    visit(preview.sprites,original.sprites,selected,apply);
}

Objects Drag::finish(Frame& preview,const Frame& original,const Objects& selected,bool cancel,const Objects& zoneParts,
                     const QMatrix4x4& owner) {
    Objects edits;
    if (!active()) return edits;
    if (!zoneParts.empty()) {
        if (!cancel) edits=zoneEdits(selected,zoneParts);
        op=Operation::Select;
        return edits;
    }
    if (selected.begin()->second.type.ends_with("Segment")) {
        op=Operation::Select;
        change.setToIdentity();
        return edits;
    }
    if (!cancel && distance && isVolume(selected.begin()->second.type)) {
        const auto& obj=selected.begin()->second;
        auto b=volumePreview(obj);
        edits=selected;
        auto& fields=edits.begin()->second.properties;
        // Deltas follow the volume axes, but Offset belongs to the parent.
        auto delta=b.world.mapVector((b.hi+b.lo)*.5f);
        fields["Offset"]=text(field(obj,"Offset")+owner.inverted().mapVector(delta));
        if (op==Operation::Extrude) {
            auto half=(b.hi-b.lo)*.5f;
            if (obj.type=="CollisionBox") fields["HalfSize"]=text(half);
            else {
                int axial=cylinderAxis(obj);
                if (axial>=0) fields["HalfLength"]=number(half[axial]);
                int radial=axial==0?1:0;
                if (half[radial]!=(initial.hi[radial]-initial.lo[radial])*.5f)
                    fields["RadiusSquared"]=number(half[radial]*half[radial]);
            }
        }
    }
    auto restore=[&](auto& item,const auto& src) {
        auto delta=point(item.position)-point(src.position);
        if (!cancel && distance && (!delta.isNull() || item.scale!=src.scale)) {
            int index=item.editorIndex;
            auto& obj=edits.emplace(index,selected.at(index)).first->second;
            auto key=obj.properties.contains("Path")?"PathOffset":"Position";
            if (!delta.isNull()) obj.properties[key]=text(field(obj,key)+delta);
            if (item.scale!=src.scale) obj.properties["Scale"]=number(item.scale);
        }
        item.position=src.position;
        item.scale=src.scale;
    };
    visit(preview.meshes,original.meshes,selected,restore);
    visit(preview.sprites,original.sprites,selected,restore);
    if (!cancel && distance) for (const auto& [index,obj]:selected) if (obj.type=="Sound") {
        auto& fields=edits.emplace(index,obj).first->second.properties;
        fields["Position"]=text(change.map(field(obj,"Position")));
        if (op==Operation::Extrude) {
            auto ratio=change.mapVector(QVector3D(1,0,0)).length();
            for (auto name:{"MinRadius","MaxRadius"}) fields[name]=number(field(obj,name).x()*ratio);
        }
    }
    op=Operation::Select;
    change.setToIdentity();
    return edits;
}
}
