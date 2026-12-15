#include "viewport.h"
#include <QMouseEvent>
#include <QVector3D>
#include <algorithm>
#include <set>

namespace {
QVector3D world(Vec v) {return {v.x,v.y,v.z};}
float cross(QPointF a,QPointF b) {return float(a.x()*b.y()-a.y()*b.x());}
using Key=std::pair<size_t,size_t>;
Key identity(const Element& e) {
    if (e.ids.size()>2) return {size_t(e.face),0};
    return std::minmax(e.ids.front(),e.ids.back());
}
}

void Selection::rebuild() {
    ids.clear();
    std::set<size_t> visited;
    for (const auto& e:elements)
        for (auto id:e.ids) if (visited.insert(id).second) ids.push_back(id);
}

// Pick against the same matrices and triangle split as the fixed-function renderer.
void Viewport::pick(QPoint point,Qt::KeyboardModifiers modifiers,QRect box) {
    std::vector<QVector3D> screen;
    for (auto& v:geometry.vertices) {
        auto clip=transform*QVector4D(world(v),1);
        auto p=clip.toVector3DAffine();
        screen.emplace_back((1+p.x())*width()/2,(1-p.y())*height()/2,clip.w());
    }
    std::map<Key,Element> hits;
    auto inside=[&](size_t id) {
        auto p=screen[id];
        return p.z()>=16 && p.z()<frame.camera.farPlane && QRectF(box).contains(p.toPointF());
    };
    auto include=[&](Element e){hits.try_emplace(identity(e),std::move(e));};
    float depth=frame.camera.farPlane;
    auto accept=[&](int fi,float z,std::vector<size_t> ids) {
        if (z>=16 && z<depth) {hits.clear();include({fi,std::move(ids)});depth=z;}
    };
    for (int fi=0;fi<int(geometry.faces.size());fi++) {
        const auto& face=geometry.faces[fi];
        std::vector<size_t> ids;
        for (int j=0;j<face.count;j++) ids.push_back(face.corners[face.count==4?quadLoop[j]:j].vertex);
        if (!box.isEmpty()) {
            if (tool==Tool::Face) {
                if (std::all_of(ids.begin(),ids.end(),inside)) include({fi,ids});
            } else for (int j=0;j<face.count;j++) {
                auto a=ids[j],b=ids[(j+1)%face.count];
                if (!inside(a)) continue;
                if (tool==Tool::Vertex) include({fi,{a}});
                else if (a!=b && inside(b)) include({fi,{a,b}});
            }
            continue;
        }
        if (tool==Tool::Face) {
            auto triangle=[&](int i,int j,int k) {
                auto a=screen[ids[i]], b=screen[ids[j]], c=screen[ids[k]];
                if (std::min({a.z(),b.z(),c.z()})<16) return;
                auto u=(b-a).toPointF(), v=(c-a).toPointF(), d=QPointF(point)-a.toPointF();
                float area=cross(u,v);
                if (std::abs(area)<.00001f) return;
                float s=cross(d,v)/area, t=cross(u,d)/area;
                if (s>=0 && t>=0 && s+t<=1)
                    accept(fi,1.f/((1-s-t)/a.z()+s/b.z()+t/c.z()),ids);
            };
            triangle(0,1,face.count-1);
            if (face.count==4) triangle(1,2,3);
        } else {
            for (int i=0;i<face.count;i++) {
                auto ia=ids[i],ib=ids[(i+1)%face.count];
                auto a=screen[ia], b=screen[ib];
                auto d=QPointF(point)-a.toPointF(), e=(b-a).toPointF();
                if (tool==Tool::Vertex) {
                    if (QPointF::dotProduct(d,d)<49) accept(fi,a.z(),{ia});
                } else if (a.z()>16 && b.z()>16) {
                    auto len=QPointF::dotProduct(e,e);
                    if (len==0) continue;
                    auto t=std::clamp(QPointF::dotProduct(d,e)/len,0.,1.);
                    auto delta=d-e*t;
                    if (QPointF::dotProduct(delta,delta)<25)
                        accept(fi,1/((1-t)/a.z()+t/b.z()),{ia,ib});
                }
            }
        }
    }
    const bool toggle=modifiers.testFlag(Qt::ControlModifier);
    if (!toggle && !modifiers.testFlag(Qt::ShiftModifier)) selection.elements.clear();
    else std::erase_if(selection.elements,[&](const Element& e){
        return hits.erase(identity(e)) && toggle;
    });
    for (auto& [key,e]:hits) selection.elements.push_back(std::move(e));
    selection.rebuild();
    inspect();
    update();
}

void Viewport::overlay() {
    float mv[16],pr[16];
    glGetFloatv(GL_MODELVIEW_MATRIX,mv);
    glGetFloatv(GL_PROJECTION_MATRIX,pr);
    auto view=QMatrix4x4(mv).transposed();
    transform=QMatrix4x4(pr).transposed()*view;
    if (!wireframe) {drawObjects(view);return;}
    if (!hasSelection()) return;
    auto c=palette().color(QPalette::Highlight);
    glColor3f(c.redF(),c.greenF(),c.blueF());
    glLineWidth(3);
    glPointSize(9);
    auto vertex=[&](size_t id){
        auto p=geometry.vertices[id];
        glVertex3f(p.x,p.y,p.z);
    };
    glBegin(tool==Tool::Vertex?GL_POINTS:GL_LINES);
    for (auto& e:selection.elements) {
        if (tool!=Tool::Face) for (auto id:e.ids) vertex(id);
        else for (size_t i=0;i<e.ids.size();++i) {
            vertex(e.ids[i]);
            vertex(e.ids[(i+1)%e.ids.size()]);
        }
    }
    glEnd();
    glLineWidth(1);
    glPointSize(1);
    rig=handles::layout(geometry,selection,view.inverted().map(QVector3D()));
    handles::draw(rig,operation,geometry);
}
