#pragma once
#include "scene.h"
#include <set>

struct TreeEdit {
    virtual ~TreeEdit()=default;
    virtual const std::vector<int>& exchange(Document&)=0;
};

// Keep only the affected rows. Restoring the same order also restores
// all document indices held by earlier property and geometry commands.
class TreeChange : public TreeEdit {
    std::map<int,Object> rows;
    std::map<int,std::string> segments;
    std::vector<int> before,after;
    bool insert,copy;
public:
    TreeChange(const Document&,const Geometry&,const std::vector<int>&,bool duplicate);
    const std::vector<int>& exchange(Document&) override;
};

class TreeMove : public TreeEdit {
    struct Root { int parent; std::string slot; };
    std::map<int,Root> roots;
    std::vector<int> before,after,order;
    bool forward=true;
public:
    TreeMove(const Document&,const std::vector<int>&,int target);
    const std::vector<int>& exchange(Document&) override;
};
