#include "tree_change.h"
#include "checkpoint_slots.h"
#include <algorithm>
#include <unordered_set>

namespace {
bool control(const std::string& type) {
    return type=="Frame" || type=="TextLabel" || type=="TextButton" ||
           type=="ImageLabel" || type=="ImageButton";
}

bool accepts(const Object& parent,const Object& child,bool workspace) {
    const auto& p=parent.type;
    const auto& c=child.type;
    if (!child.parent) return false;
    if (control(c)) return p=="ScreenGui" || control(p);
    if (c=="ScreenGui") return p=="StarterGui";
    if (c.ends_with("Value")) return true;
    if (!workspace) return false;
    if (c=="Script" || c=="Sound" || c=="Folder") return true;
    if (c=="MeshEntity" || c=="SpriteBillboard" || c=="CameraZone" || c=="Path" || c=="SoundGroup")
        return p=="Workspace" || p=="Folder";
    if (c=="CollisionBox" || c=="CollisionSphere" || c=="CollisionCylinder" || c=="CollisionPoint")
        return p=="MeshEntity";
    // Form grids, camera headings and path segments have ordered owners.
    return false;
}
}

TreeMove::TreeMove(const Document& doc,const std::vector<int>& selection,int target)
    : before(selection) {
    const auto& objects=doc.objects;
    const auto& parent=objects.at(target);
    std::unordered_set<int> selected(selection.begin(),selection.end()),moving,workspace,grid,retained;
    std::vector<int> displaced;
    CheckpointSlots occupied(doc);
    for (int i=0;i<int(objects.size());++i) {
        const auto& obj=objects[i];
        if (obj.type=="Workspace" || workspace.contains(obj.parent)) workspace.insert(obj.id);
        if (obj.type=="GridStack" || obj.type=="GridSquare" ||
            (obj.type=="Folder" && obj.name=="Collision Grid") || grid.contains(obj.parent)) grid.insert(obj.id);
    }
    if (grid.contains(parent.id)) throw std::runtime_error("Use the grid editor for grid rows.");
    for (int i=0;i<int(objects.size());++i) {
        const auto& obj=objects[i];
        if (retained.contains(obj.parent) || (selected.contains(i) && obj.parent==parent.id)) {
            retained.insert(obj.id);
            continue;
        }
        if (!moving.contains(obj.parent)) {
            if (!selected.contains(i)) continue;
            if (grid.contains(obj.id) || !accepts(parent,obj,workspace.contains(parent.id)))
                throw std::runtime_error(obj.name+" cannot be moved under "+parent.name+".");
            Root root{parent.id,{}};
            if (CheckpointSlots::checkpoint(obj)) {
                auto copy=obj;
                copy.parent=parent.id;
                occupied.assign(copy);
                root.slot=copy.properties.at("Slot");
            }
            roots.emplace(obj.id,std::move(root));
        }
        if (i==target) throw std::runtime_error("An object cannot contain itself.");
        moving.insert(obj.id);
        if (i<target) displaced.push_back(i);
    }
    if (roots.empty()) throw std::runtime_error("The selection already belongs to this object.");
    // Lift newly inserted folders ahead of the moved rows. This keeps
    // entity updates and Lua startup in the exact authored order.
    if (!displaced.empty()) {
        std::set<int> folders;
        int ancestor=parent.id;
        for (int i=target;i>=displaced.front();--i) {
            if (objects[i].id!=ancestor) continue;
            if (objects[i].type!="Folder") {folders.clear();break;}
            folders.insert(i);
            ancestor=objects[i].parent;
        }
        if (!folders.empty()) {
            for (int i=0;i<=target;++i) {
                if (i==displaced.front()) order.insert(order.end(),folders.begin(),folders.end());
                if (!folders.contains(i)) order.push_back(i);
            }
        } else {
            // For other parents, relocate just the rows that precede them.
            for (int i=0;i<=target;++i) if (!moving.contains(objects[i].id)) order.push_back(i);
            order.insert(order.end(),displaced.begin(),displaced.end());
        }
    }
    for (int i=0;i<int(objects.size());++i)
        if (roots.contains(objects[i<int(order.size())?order[i]:i].id)) after.push_back(i);
}

const std::vector<int>& TreeMove::exchange(Document& doc) {
    auto& objects=doc.objects;
    for (auto& obj:objects) {
        auto it=roots.find(obj.id);
        if (it==roots.end()) continue;
        auto& root=it->second;
        std::swap(obj.parent,root.parent);
        if (CheckpointSlots::checkpoint(obj)) {
            obj.properties["Slot"].swap(root.slot);
            if (obj.properties.at("Slot").empty()) obj.properties.erase("Slot");
        }
    }
    std::vector<Object> rows(order.size());
    for (size_t i=0;i<order.size();++i)
        rows[forward?i:order[i]]=std::move(objects[forward?order[i]:i]);
    std::move(rows.begin(),rows.end(),objects.begin());
    forward=!forward;
    return forward?before:after;
}
