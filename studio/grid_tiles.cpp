#include "grid_tiles.h"
#include <algorithm>
#include <cmath>
#include <tuple>

GridLayer gridFace(const Geometry& mesh,int index) {
    auto& face=mesh.faces.at(index);
    Vec sum{};
    for (int k=0;k<4;++k) {
        auto p=mesh.vertices.at(face.corners[std::min(k,face.count-1)].vertex);
        sum.x+=p.x;sum.y+=p.y;sum.z+=p.z;
    }
    return {int(std::floor(sum.x/1024)),int(std::floor(sum.z/1024)),int(std::floor(sum.y/4)),index};
}

std::map<GridCell,GridLayer> gridTargets(const Geometry& mesh,const Document& doc,int height) {
    std::set<int> linked;
    for (const auto& obj:doc.objects)
        if (obj.type=="GridSquare" && obj.properties.contains("Surface"))
            linked.insert(std::stoi(obj.properties.at("Surface")));
    std::map<GridCell,GridLayer> result;
    for (int i=0;i<int(mesh.faces.size());++i) {
        const auto& face=mesh.faces[i];
        if (linked.contains(i) || (face.flags&6)) continue;
        auto layer=gridFace(mesh,i);
        // Use the same snapped center as GRID.C. Reject walls, undersides
        // and detail polygons that do not cover the cell's center.
        auto side=[&](int a,int b) {
            auto p=mesh.vertices.at(face.corners[a].vertex),q=mesh.vertices.at(face.corners[b].vertex);
            return (layer.x*256+128-p.x)*(q.z-p.z)-(layer.z*256+128-p.z)*(q.x-p.x);
        };
        auto inside=[&](int a,int b,int c) {
            auto u=side(a,b),v=side(b,c),w=side(c,a);
            return u>=0 && v>=0 && w>=0 && u+v+w>0;
        };
        if (!inside(0,1,2) && !(face.count==4 && inside(2,1,3))) continue;
        auto [it,added]=result.emplace(GridCell{layer.x,layer.z},layer);
        if (!added && std::abs(layer.y-height)<std::abs(it->second.y-height)) it->second=layer;
    }
    return result;
}

std::set<int> appendGridLayers(Document& doc,Geometry& mesh,const std::vector<GridLayer>& layers) {
    int next=1,parent=0,folder=0;
    std::map<int,int> rows,depth;
    std::map<GridCell,int> stacks;
    for (const auto& obj:doc.objects) {
        next=std::max(next,obj.id+1);
        if (obj.type=="LevelGeometry") parent=obj.id;
        if (obj.type=="Folder" && obj.parent==parent && obj.name=="Collision Grid") folder=obj.id;
        if (obj.type=="GridStack") {
            int x=std::stoi(obj.properties.at("TileX")),z=std::stoi(obj.properties.at("TileZ"));
            stacks[{x,z}]=obj.id;
            if (obj.parent!=parent) rows[z]=obj.parent;
        }
        if (obj.type=="GridSquare") ++depth[obj.parent];
    }
    if (!parent) throw std::runtime_error("This scene needs Level Geometry.");
    std::map<std::string,int> emptyRows;
    for (const auto& obj:doc.objects) if (folder && obj.parent==folder && obj.type=="Folder")
        emptyRows.emplace(obj.name,obj.id);

    std::set<int> added;
    std::map<std::tuple<int,int,int>,size_t> points;
    for (auto [x,z,y,index,flags]:layers) {
        auto& stack=stacks[{x,z}];
        if (!stack) {
            if (!folder) {
                folder=next++;
                doc.objects.push_back({folder,parent,"Folder","Collision Grid"});
            }
            auto& row=rows[z];
            if (!row) {
                auto name="Row "+std::to_string(z);
                if (emptyRows.contains(name)) row=emptyRows.at(name);
                else {
                    row=next++;
                    doc.objects.push_back({row,folder,"Folder",name});
                }
            }
            stack=next++;
            auto col=std::to_string(x),line=std::to_string(z);
            doc.objects.push_back({stack,row,"GridStack","Tile "+col+", "+line,
                {{"TileX",col},{"TileZ",line},{"Average",std::to_string(y)}}});
        }
        added.insert(int(doc.objects.size()));
        Object square{next++,stack,"GridSquare","Layer "+std::to_string(++depth[stack]),
                      {{"HeightOffset","0"},{"Flags",std::to_string(flags)}}};
        if (index>=0) square.properties["Surface"]=std::to_string(index);
        else for (int k=0;k<4;++k) {
            // GRID.C corner order is NW, NE, SW, SE. Share edges within a
            // stroke without welding invisible collision to nearby scenery.
            int a=(x+(k&1))*256,b=(z+1-(k>>1))*256;
            auto [it,fresh]=points.emplace(std::tuple{a,y,b},mesh.vertices.size());
            if (fresh) mesh.vertices.push_back({float(a),float(y),float(b)});
            square.properties["Vertex"+std::to_string(k)]=std::to_string(it->second);
        }
        doc.objects.push_back(std::move(square));
    }
    return added;
}
