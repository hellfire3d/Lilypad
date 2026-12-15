#include "action_choices.h"
#include "viewport.h"
#include "inspector.h"
#include <unordered_map>

// A controller may group its action settings in folders. Resolve each
// selection independently so a bulk edit never offers an incompatible clip.
bool actionChoices(Inspector& inspector,Viewport& view,const Document& doc,
                   const std::vector<int>& selection,QString group,bool mixed) {
    std::unordered_map<int,const Object*> objects;
    for (const auto& obj:doc.objects) objects.emplace(obj.id,&obj);
    QStringList choices;
    size_t ticks=0;
    bool first=true;
    QString current;
    for (int index:selection) {
        const auto& value=doc.objects[index];
        if (value.type!="StringValue" || !value.name.ends_with("Action")) return false;
        auto parent=objects.find(value.parent);
        while (parent!=objects.end() && (parent->second->type=="Folder" || parent->second->type=="Script"))
            parent=objects.find(parent->second->parent);
        if (parent==objects.end() || parent->second->type!="MeshEntity") return false;
        try {
            const auto& clips=view.modelFor(*parent->second).actions();
            const auto& raw=value.properties.at("Value");
            if (raw.size()<2) return false;
            auto name=raw.substr(1,raw.size()-2);
            auto clip=clips.find(name);
            if (clip==clips.end()) return false;
            if (first) {
                current=QString::fromStdString(name);
                ticks=clip->second.second;
                for (const auto& entry:clips) choices<<QString::fromStdString(entry.first);
                first=false;
            } else {
                if (ticks!=clip->second.second) ticks=0;
                for (int i=choices.size()-1;i>=0;--i)
                    if (!clips.contains(choices[i].toStdString())) choices.removeAt(i);
            }
        } catch (const std::exception&) {
            return false;
        }
    }
    if (choices.isEmpty()) return false;
    inspector.choice(group,"Value",mixed?-1:choices.indexOf(current),choices);
    if (!mixed && ticks) inspector.field(group,"Length (ticks)",QString::number(ticks));
    return true;
}
