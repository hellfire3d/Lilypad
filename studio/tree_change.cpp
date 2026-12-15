#include "tree_change.h"
#include "camera_parent.h"
#include "checkpoint_slots.h"
#include <algorithm>
#include <charconv>
#include <stdexcept>

namespace {
int link(const std::string& text) {
    if (!text.starts_with('@')) return 0;
    int value=0;
    auto end=text.data()+text.size();
    auto result=std::from_chars(text.data()+1,end,value);
    return result.ec==std::errc{} && result.ptr==end?value:0;
}
bool fixed(const Object& o) {
    return !o.parent || o.type=="Darkness" || o.type=="LevelGeometry" ||
           (o.type=="Camera" && !o.properties.contains("Heading"));
}
}

TreeChange::TreeChange(const Document& doc,const Geometry& geometry,const std::vector<int>& selection,bool duplicate)
    : before(selection),insert(duplicate),copy(duplicate) {
    std::set<int> selected(selection.begin(),selection.end()),ids,roots;
    int next=1;
    const auto& objects=doc.objects;
    std::map<int,std::vector<int>> paths;
    for (int i=0;i<int(objects.size());++i) {
        const auto& o=objects[i];
        next=std::max(next,o.id+1);
        if (o.type.ends_with("Segment")) paths[o.parent].push_back(o.id);
        if (!ids.contains(o.parent)) {
            if (!selected.contains(i)) continue;
            if (fixed(o)) throw std::runtime_error(o.name+" is part of the level structure.");
            roots.insert(o.id);
        }
        ids.insert(o.id);
        rows.try_emplace(i);
    }
    if (rows.empty()) throw std::runtime_error("Select an object first.");
    if (duplicate) {
        CheckpointSlots slotsInUse(doc);
        std::map<int,int> remap;
        for (auto& [index,row]:rows) remap.emplace(objects[index].id,next++);
        std::map<int,Object> copies;
        for (auto& [index,row]:rows) {
            auto o=objects[index];
            int target=int(objects.size()+copies.size());
            if (roots.contains(o.id)) {
                if (CheckpointSlots::checkpoint(o)) slotsInUse.assign(o);
                if (o.type=="Camera" && zoneShot(doc,o)) {
                    std::set<int> used;
                    for (const auto& sibling:objects) if (sibling.parent==o.parent && sibling.type=="Camera")
                        used.insert(std::stoi(sibling.properties.at("Heading")));
                    for (const auto& [i,sibling]:copies) if (sibling.parent==o.parent && sibling.type=="Camera")
                        used.insert(std::stoi(sibling.properties.at("Heading")));
                    int h=0;
                    while (used.contains(h)) ++h;
                    if (h>=4) throw std::runtime_error("All four headings are in use. Duplicate the zone instead.");
                    o.properties["Heading"]=std::to_string(h);
                }
                after.push_back(target);
            } else o.parent=remap.at(o.parent);
            o.id=remap.at(o.id);
            o.properties.erase("SourceId");
            for (auto& [key,value]:o.properties)
                if (auto it=remap.find(link(value));it!=remap.end()) value="@"+std::to_string(it->second);
            copies.emplace(target,std::move(o));
        }
        rows.swap(copies);
        return;
    }

    for (const auto& face:geometry.faces)
        if (ids.contains(face.scroll)) throw std::runtime_error("Unlink the UV animation from its faces before clearing it.");
    for (int i=0;i<int(objects.size());++i) {
        const auto& o=objects[i];
        if (ids.contains(o.id)) continue;
        for (const auto& [key,value]:o.properties) if (ids.contains(link(value)))
            throw std::runtime_error("Change "+o.name+"."+key+" first. It links to the selection.");
        if (!o.properties.contains("Path") || !o.properties.contains("Segment")) continue;
        auto path=paths.find(link(o.properties.at("Path")));
        if (path==paths.end()) continue;
        const auto& steps=path->second;
        int index=std::stoi(o.properties.at("Segment"));
        if (ids.contains(steps.at(index)))
            throw std::runtime_error("Choose another starting segment for "+o.name+" first.");
        int removed=int(std::count_if(steps.begin(),steps.begin()+index,[&](int id){return ids.contains(id);}));
        if (removed) segments.emplace(o.id,std::to_string(index-removed));
    }
}

const std::vector<int>& TreeChange::exchange(Document& doc) {
    auto& objects=doc.objects;
    std::vector<Object> result;
    size_t size=insert?objects.size()+rows.size():objects.size()-rows.size();
    result.reserve(size);
    auto next=rows.begin();
    size_t source=0;
    for (int i=0;i<int(insert?size:objects.size());++i) {
        if (next!=rows.end() && next->first==i) {
            if (insert) result.push_back(std::move(next->second));
            else next->second=std::move(objects[i]);
            ++next;
        } else {
            auto& obj=objects[insert?source++:i];
            result.push_back(std::move(obj));
        }
    }
    for (auto& o:result) if (auto it=segments.find(o.id);it!=segments.end())
        o.properties.at("Segment").swap(it->second);
    objects.swap(result);
    bool forward=insert==copy;
    insert=!insert;
    return forward?after:before;
}
