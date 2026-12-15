#include "handles.h"
#include <cmath>
#include <limits>

namespace handles {
namespace {
struct Ray {QVector3D origin,direction;};
Ray unproject(const QMatrix4x4& view,QSize size,QPoint point) {
    auto inv=view.inverted();
    float x=2.f*point.x()/size.width()-1, y=1-2.f*point.y()/size.height();
    auto p=inv.map(QVector3D(x,y,-1));
    auto q=inv.map(QVector3D(x,y,0));
    return {p,(q-p).normalized()};
}
float dot(QVector3D a,QVector3D b) {return QVector3D::dotProduct(a,b);}
float onAxis(Ray ray,QVector3D origin,QVector3D axis) {
    auto d=ray.origin-origin;
    float c=dot(axis,ray.direction);
    return (dot(axis,d)-c*dot(ray.direction,d))/(1-c*c);
}
}

bool AxisDrag::begin(const Rig& rig,const QMatrix4x4& view,QSize size,QPoint point,Operation mode) {
    if (mode==Operation::Select || active()) return false;
    auto ray=unproject(view,size,point);
    float best=std::numeric_limits<float>::max();
    for (const auto& h:rig) {
        if (h.radius<=0) continue;
        if (std::abs(dot(h.axis,ray.direction))>.99999f) continue;
        // OpenRBX DragTool::hitTestHandles uses the same sphere for both tools.
        auto toCenter=h.center-ray.origin;
        float depth=dot(toCenter,ray.direction);
        float off2=(toCenter-depth*ray.direction).lengthSquared();
        float radius2=h.radius*h.radius;
        if (off2<=radius2) {
            depth-=std::sqrt(radius2-off2);
        } else if (mode==Operation::Move) {
            // Also accept the visible shaft of the arrow.
            float t=onAxis(ray,h.base,h.axis);
            constexpr float length=3.5f*stud/1.3f;
            if (t<=0 || t>length) continue;
            auto toShaft=h.base+h.axis*t-ray.origin;
            depth=dot(toShaft,ray.direction);
            if ((toShaft-depth*ray.direction).length()>length*.025f) continue;
        } else continue;
        if (depth<=0 || depth>=best) continue;
        best=depth;
        origin=h.center;
        axis=h.axis;
        base=dot(h.base,h.axis);
    }
    if (best==std::numeric_limits<float>::max()) return false;
    start=onAxis(ray,origin,axis);
    op=mode;
    return true;
}

bool Drag::begin(const Rig& rig,const QMatrix4x4& view,QSize size,QPoint point,
                 Operation mode,const Geometry& mesh,const Selection& selection) {
    if (!AxisDrag::begin(rig,view,size,point,mode)) return false;
    prior=selection;
    vertexCount=mesh.vertices.size();
    faceCount=mesh.faces.size();
    originals.clear();
    if (mode==Operation::Extrude)
        for (auto& e:selection.elements) originals.try_emplace(e.face,mesh.faces[e.face]);
    positions.clear();
    for (auto id:selection.ids) positions.push_back(mesh.vertices[id]);
    distance=0;
    return true;
}

float Snap::offset(float delta,float base) const {
    if (step<=1) return std::round(delta);
    if (!world || std::fmod(base,step)==0) return std::round(delta/step)*step;
    // Keep the original position as a stop between grid lines. Clicking
    // an off-grid handle or dragging it home must never create a wall.
    float target=base+delta;
    float nearest=std::round(target/step)*step;
    return std::abs(target-nearest)<std::abs(delta)?nearest-base:0.f;
}

float AxisDrag::displacement(const QMatrix4x4& view,QSize size,QPoint point,float previous,Snap snap) const {
    auto ray=unproject(view,size,point);
    if (std::abs(dot(ray.direction,axis))>.99999f) return previous;
    float delta=snap.offset(onAxis(ray,origin,axis)-start,base);
    return std::isfinite(delta) && std::abs(delta)<=1000000?delta:previous;
}

void Drag::move(const QMatrix4x4& view,QSize size,QPoint point,Geometry& mesh,Selection& selection,Snap snap) {
    float delta=displacement(view,size,point,distance,snap);
    if (delta==distance) return;
    if (op==Operation::Extrude && !distance && delta) extrudeGeometry(mesh,selection,{});
    distance=delta;
    if (!distance) {reset(mesh,selection); return;}
    auto offset=axis*distance;
    for (size_t i=0;i<selection.ids.size();++i) {
        auto p=positions[i];
        mesh.vertices[selection.ids[i]]={p.x+offset.x(),p.y+offset.y(),p.z+offset.z()};
    }
}

void Drag::reset(Geometry& mesh,Selection& selection) {
    mesh.vertices.resize(vertexCount);
    mesh.faces.resize(faceCount);
    for (auto& [index,face]:originals) mesh.faces[index]=face;
    selection=prior;
    for (size_t i=0;i<prior.ids.size();++i) mesh.vertices[prior.ids[i]]=positions[i];
}

bool Drag::finish(Geometry& mesh,Selection& selection,bool cancel) {
    if (!active()) return false;
    if (cancel) reset(mesh,selection);
    op=Operation::Select;
    return !cancel && distance!=0;
}
}
