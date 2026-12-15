#pragma once
#include "entity_tools.h"

struct PathPoints {
    enum Role { Start, Control1, Control2, End, Center };
    struct Point {
        int index;
        Role role;
        QVector3D position;
        bool selected=false;
    };
    std::vector<Point> handles;
    std::vector<int> segmentIds;
    QVector3D delta;

    bool active() const {return !handles.empty();}
    void load(const entities::Objects&,bool retain=false);
    QVector3D snapped(const entities::Objects&,QVector3D) const;
    entities::Objects edits(const entities::Objects&) const;
    static entities::Objects transformed(const entities::Objects&,const QMatrix4x4&);
    QVector3D position(const Point& p) const {return p.selected?p.position+delta:p.position;}
private:
    using Shifts=std::map<int,std::array<QVector3D,5>>;
    static entities::Objects apply(const entities::Objects&,const Shifts&,float scale);
};

struct RoutePreview {
    entities::Objects edits;
    std::map<int,std::vector<Vec>> lines;
};
