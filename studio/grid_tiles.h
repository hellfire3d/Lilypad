#pragma once
#include "scene.h"
#include <set>

using GridCell=std::pair<int,int>; // X,Z in tile coordinates
struct GridLayer {
    int x,z,y,face;
    unsigned flags=3;
};
GridLayer gridFace(const Geometry&,int index);
std::map<GridCell,GridLayer> gridTargets(const Geometry&,const Document&,int height);
std::set<int> appendGridLayers(Document&,Geometry&,const std::vector<GridLayer>&);
