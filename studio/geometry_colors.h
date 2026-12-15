#pragma once
#include "handles.h"
#include <algorithm>
#include <set>
#include <optional>

// MAP stores color with the polygon, even where two polygons share a
// position. A selected edge affects its incident faces only.
class GeometryColors {
    struct Target { int face,corner; };
    std::vector<Target> targets;

    static bool same(Vec a,Vec b) {
        return a.x==b.x && a.y==b.y && a.z==b.z;
    }
public:
    GeometryColors(const Geometry& mesh,const Selection& selection,Tool tool) {
        if (tool==Tool::Face) {
            for (const auto& e:selection.elements)
                for (int i=0;i<mesh.faces.at(e.face).count;++i) targets.push_back({e.face,i});
            return;
        }
        std::set<std::pair<size_t,size_t>> edges;
        if (tool==Tool::Edge)
            for (const auto& e:selection.elements) edges.insert(std::minmax(e.ids.front(),e.ids.back()));
        std::vector<bool> vertices(mesh.vertices.size());
        if (tool==Tool::Vertex) for (auto id:selection.ids) vertices.at(id)=true;
        for (int f=0;f<int(mesh.faces.size());++f) {
            const auto& face=mesh.faces[f];
            auto index=[&](int i){return face.count==4?quadLoop[i]:i;};
            bool selected[4]={};
            for (int i=0;i<face.count;++i) {
                int a=index(i),b=index((i+1)%face.count);
                auto u=face.corners[a].vertex,v=face.corners[b].vertex;
                if (vertices[u]) selected[a]=true;
                if (!edges.empty() && edges.contains(std::minmax(u,v))) selected[a]=selected[b]=true;
            }
            for (int i=0;i<face.count;++i) if (selected[i]) targets.push_back({f,i});
        }
    }

    std::optional<Vec> common(const Geometry& mesh) const {
        std::optional<Vec> result;
        for (auto [f,i]:targets) {
            Vec c=mesh.faces[f].corners[i].color;
            if (result && !same(*result,c)) return {};
            result=c;
        }
        return result;
    }

    void apply(Geometry& mesh,Vec color,int corner=-1) const {
        for (auto [f,i]:targets)
            if (corner<0 || corner==i) mesh.faces[f].corners[i].color=color;
        // Check after all writes so uniform recoloring retains F3/F4 and FT3/FT4.
        for (auto [f,i]:targets) {
            auto& face=mesh.faces[f];
            if (face.kind.front()!='F') continue;
            for (int j=1;j<face.count;++j)
                if (!same(face.corners[0].color,face.corners[j].color)) face.kind.front()='G';
        }
    }
};
