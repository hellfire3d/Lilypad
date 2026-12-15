#include "path_points.h"
#include <algorithm>
#include <set>
#include <tuple>

namespace {
constexpr const char* fields[]={"Start","Control1","Control2","End","Center"};
// MRCalculateSplineBezierMatrix shifts coordinates before forming the rows.
constexpr int unit=8;
QVector3D snap(QVector3D d,int step) {
    for (int i=0;i<3;++i) d[i]=qRound(d[i]/step)*step;
    return d;
}
}

void PathPoints::load(const entities::Objects& objects,bool retain) {
    PathPoints next;
    for (const auto& [index,obj]:objects) {
        next.segmentIds.push_back(obj.id);
        auto add=[&](Role role,QVector3D p){next.handles.push_back({index,role,p});};
        if (obj.properties.contains("Constant")) {
            auto row=[&](const char* key){return entities::field(obj,key)*unit;};
            auto a=row("Cubic"),b=row("Quadratic"),c=row("Linear"),k=row("Constant");
            add(Start,k);
            add(Control1,k+c/3);
            add(Control2,k+(2*c+b)/3);
            add(End,k+c+b+a);
        } else {
            for (auto role:{Start,Control1,Control2,End,Center})
                if (obj.properties.contains(fields[role])) add(role,entities::field(obj,fields[role]));
        }
    }
    if (retain) {
        if (next.segmentIds!=segmentIds || next.handles.size()!=handles.size()) {
            *this={};
            return;
        }
        for (size_t i=0;i<handles.size();++i) next.handles[i].selected=handles[i].selected;
    }
    *this=std::move(next);
}

QVector3D PathPoints::snapped(const entities::Objects& objects,QVector3D d) const {
    int step=1;
    for (auto& p:handles) if (p.selected && objects.at(p.index).properties.contains("Constant")) {
        step=unit;
        break;
    }
    return snap(d,step);
}

entities::Objects PathPoints::edits(const entities::Objects& objects) const {
    if (delta.isNull()) return {};
    Shifts shifts;
    for (auto& p:handles) if (p.selected) shifts[p.index][p.role]=delta;
    return apply(objects,shifts,1);
}

entities::Objects PathPoints::transformed(const entities::Objects& objects,const QMatrix4x4& change) {
    PathPoints points;
    points.load(objects);
    // An imported endpoint can also belong to a line or authored curve.
    // Snap their shared displacement once in the coarser coordinate system.
    std::set<std::tuple<int,float,float,float>> joints;
    auto key=[](int path,QVector3D v){return std::tuple{path,v.x(),v.y(),v.z()};};
    for (const auto& p:points.handles) {
        const auto& obj=objects.at(p.index);
        if ((p.role==Start || p.role==End) && obj.properties.contains("Constant"))
            joints.insert(key(obj.parent,p.position));
    }
    float scale=change.mapVector({1,0,0}).length();
    Shifts shifts;
    for (const auto& p:points.handles) {
        const auto& obj=objects.at(p.index);
        bool coarse=obj.properties.contains("Constant") || (scale==1 && !joints.empty()) ||
            ((p.role==Start || p.role==End) && joints.contains(key(obj.parent,p.position)));
        shifts[p.index][p.role]=snap(change.map(p.position)-p.position,coarse?unit:1);
    }
    return apply(objects,shifts,scale);
}

entities::Objects PathPoints::apply(const entities::Objects& objects,const Shifts& shifts,float scale) {
    entities::Objects result;
    for (const auto& [index,d]:shifts) {
        auto& obj=result.emplace(index,objects.at(index)).first->second;
        auto offset=[&](const char* key,QVector3D change) {
            if (!change.isNull()) obj.properties[key]=entities::text(entities::field(obj,key)+change);
        };
        if (obj.properties.contains("Constant")) {
            // Apply only the change of basis. Never round-trip the original
            // rows via fractional handles, or refit the speed table.
            auto p=d[Start]/unit,q=d[Control1]/unit,r=d[Control2]/unit,s=d[End]/unit;
            offset("Constant",p);
            offset("Linear",3*(q-p));
            offset("Quadratic",3*(p-2*q+r));
            offset("Cubic",s-3*r+3*q-p);
        } else {
            for (auto role:{Start,Control1,Control2,End,Center}) offset(fields[role],d[role]);
            if (obj.type!="ArcSegment") continue;
            if (scale!=1) {
                for (auto key:{"Radius","Pitch","Length"}) {
                    int value=qRound(entities::field(obj,key).x()*scale);
                    if (std::string_view(key)!="Pitch") value=std::max(1,value);
                    obj.properties[key]=std::to_string(value);
                }
            } else if (d[Start]!=d[Center]) {
                auto radius=(entities::field(obj,"Start")-entities::field(obj,"Center")).length();
                if (radius<1) return {};
                obj.properties["Radius"]=std::to_string(qRound(radius));
            }
        }
    }
    return result;
}
