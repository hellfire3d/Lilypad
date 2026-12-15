#pragma once
#include "document.h"
#include <charconv>
#include <set>
#include <stdexcept>

// Slots belong to the siblings in one goals folder. Copying an entire
// folder keeps its numbering, while copies within a folder need free slots.
class CheckpointSlots {
    std::map<int,std::set<int>> taken;
    static int slot(const Object& obj) {
        auto field=obj.properties.find("Slot");
        if (field==obj.properties.end()) return 0;
        const auto& s=field->second;
        int n;
        auto end=s.data()+s.size();
        auto result=std::from_chars(s.data(),end,n);
        return result.ec==std::errc{} && result.ptr==end && n>0?n:0;
    }
public:
    static bool checkpoint(const Object& obj) {
        auto it=obj.properties.find("Collision");
        return obj.type=="MeshEntity" && it!=obj.properties.end() && it->second=="\"Checkpoint\"";
    }
    explicit CheckpointSlots(const Document& doc) {
        for (auto& obj:doc.objects) if (checkpoint(obj)) taken[obj.parent].insert(slot(obj));
    }
    void assign(Object& obj) {
        auto& used=taken[obj.parent];
        int n=slot(obj);
        if (!n || used.contains(n)) {
            n=1;
            while (used.contains(n)) ++n;
            obj.properties["Slot"]=std::to_string(n);
        }
        used.insert(n);
    }
    static void validate(const Document& doc,const Object& obj) {
        int n=slot(obj);
        if (!n) throw std::runtime_error("Checkpoint Slot must be a positive integer.");
        for (auto& other:doc.objects)
            if (other.parent==obj.parent && other.id!=obj.id && checkpoint(other) && slot(other)==n)
                throw std::runtime_error("Slot "+std::to_string(n)+" is already used by "+other.name+".");
    }
};
