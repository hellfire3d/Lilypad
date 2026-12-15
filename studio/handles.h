#pragma once
#include "scene.h"
#include <QMatrix4x4>
#include <QPoint>
#include <QSize>

enum class Tool { None, Vertex, Edge, Face };
enum class Operation { Select, Move, Extrude };

struct Element {
    int face=-1;
    std::vector<size_t> ids;
};

struct Selection {
    std::vector<Element> elements;
    std::vector<size_t> ids; // Shared corners move only once.
    void rebuild();
};

void extrudeGeometry(Geometry&,Selection&,Vec delta);

namespace handles {
constexpr float stud=256.f; // One Frogger grid square.
struct Snap {
    int step=1;
    bool world=false;
    float offset(float delta,float base) const;
};
struct Handle {
    QVector3D base, axis, center;
    float radius;
};
using Rig=std::array<Handle,6>;
Rig layout(const Geometry&,const Selection&,QVector3D eye);
Rig layout(QVector3D lo,QVector3D hi,QVector3D eye,const QMatrix4x4& world={});
void draw(const Rig&,Operation,const Geometry&);

class AxisDrag {
protected:
    QVector3D origin,axis;
    float start=0,base=0;
    Operation op=Operation::Select;
public:
    bool active() const {return op!=Operation::Select;}
    bool begin(const Rig&,const QMatrix4x4&,QSize,QPoint,Operation);
    float displacement(const QMatrix4x4&,QSize,QPoint,float previous,Snap) const;
};

class Drag : public AxisDrag {
    float distance=0;
    Selection prior;
    std::vector<Vec> positions;
    size_t vertexCount=0,faceCount=0;
    std::map<int,Face> originals;
    void reset(Geometry&,Selection&);
public:
    bool begin(const Rig&,const QMatrix4x4&,QSize,QPoint,Operation,const Geometry&,const Selection&);
    void move(const QMatrix4x4&,QSize,QPoint,Geometry&,Selection&,Snap);
    bool finish(Geometry&,Selection&,bool cancel);
};
}
