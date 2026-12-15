#include "handles.h"
#include <algorithm>
#include <stdexcept>

namespace {
using Edge=std::pair<size_t,size_t>;
Edge edgeKey(size_t a,size_t b) {return std::minmax(a,b);}

void appendWall(Geometry& mesh,int index,size_t a,size_t b,size_t topA,size_t topB) {
    Face wall=mesh.faces[index];
    auto corner=[&](size_t id) {
        for (int i=0;i<wall.count;++i)
            if (wall.corners[i].vertex==id) return wall.corners[i];
        throw std::logic_error("Extrusion edge is outside its face");
    };
    auto first=corner(a),second=corner(b);
    wall.count=4;
    wall.kind.back()='4';
    wall.corners={first,second,first,second};
    wall.corners[2].vertex=topA;
    wall.corners[3].vertex=topB;
    for (int j=0;j<4;j++) {
        wall.corners[j].u=(j&1)?255:0;
        wall.corners[j].v=(j&2)?255:0;
    }
    mesh.faces.push_back(std::move(wall));
}
}

void extrudeGeometry(Geometry& mesh,Selection& sel,Vec d) {
    if (sel.elements.empty() || sel.elements.front().ids.size()<2) return;
    const bool edges=sel.elements.front().ids.size()==2;
    std::map<Edge,int> incidence;
    if (!edges) for (auto& e:sel.elements)
        for (size_t i=0;i<e.ids.size();++i)
            ++incidence[edgeKey(e.ids[i],e.ids[(i+1)%e.ids.size()])];

    std::map<size_t,size_t> lifted;
    for (auto id:sel.ids) {
        Vec p=mesh.vertices[id];
        lifted[id]=mesh.vertices.size();
        mesh.vertices.push_back({p.x+d.x,p.y+d.y,p.z+d.z});
    }
    for (auto& e:sel.elements) {
        for (size_t i=0;i<(edges?1:e.ids.size());++i) {
            auto a=e.ids[i],b=e.ids[(i+1)%e.ids.size()];
            if (a==b || (!edges && incidence.at(edgeKey(a,b))!=1)) continue;
            appendWall(mesh,e.face,a,b,lifted.at(a),lifted.at(b));
            if (edges) e.face=int(mesh.faces.size()-1);
        }
        if (!edges) {
            auto& face=mesh.faces[e.face];
            for (int i=0;i<face.count;++i) {
                auto& id=face.corners[i].vertex;
                id=lifted.at(id);
            }
        }
        for (auto& id:e.ids) id=lifted.at(id);
    }
    for (auto& id:sel.ids) id=lifted.at(id);
}
