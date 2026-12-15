#pragma once
#include "handles.h"

namespace entities {
using Objects=std::map<int,Object>;
inline bool isVolume(const std::string& type) {
    return type=="CollisionBox" || type=="CollisionSphere" || type=="CollisionCylinder";
}
QVector3D volumeHalfSize(const Object&);
struct Bounds {
    QVector3D lo,hi;
    QMatrix4x4 world;
    bool valid=false;
    void include(QVector3D);
    void draw(QColor) const;
};

QVector3D field(const Object&,const char*);
std::vector<QVector3D> worldOffsets(const Document&,const Object&);
std::string text(QVector3D);
QMatrix4x4 matrix(const Mesh&);

class Drag : public handles::AxisDrag {
    Bounds initial;
    float distance=0;
    QMatrix4x4 change;
public:
    bool begin(const handles::Rig&,const QMatrix4x4&,QSize,QPoint,Operation,const Bounds&);
    void move(const QMatrix4x4&,QSize,QPoint,const Frame& original,Frame& preview,const Objects&,handles::Snap);
    Objects finish(Frame& preview,const Frame& original,const Objects&,bool cancel,const Objects& zoneParts,
                   const QMatrix4x4& owner);
    const QMatrix4x4& transform() const {return change;}
    Bounds volumePreview(const Object&) const;
    Objects zoneEdits(const Objects& selected,const Objects& parts) const;
};
}
