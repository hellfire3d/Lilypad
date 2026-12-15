#include "entity_tools.h"
#include <charconv>
#include <set>

namespace entities {
// One editable displacement can appear at several destinations. Follow
// references iteratively so broken links and cycles leave no false handle.
std::vector<QVector3D> worldOffsets(const Document& doc,const Object& offset) {
    const Object* node=&offset;
    std::set<int> visited;
    QVector3D displacement;
    while (node && visited.insert(node->id).second) {
        if (node->type=="Folder") {
            std::vector<QVector3D> points;
            for (auto& child:doc.objects)
                if (child.parent==node->id && child.properties.contains("Position"))
                    points.push_back(field(child,"Position")+displacement);
            return points;
        }
        if (node->properties.contains("Position")) return {field(*node,"Position")+displacement};
        if (node->type=="Vector3Value") displacement+=field(*node,"Value");
        else if (node->type!="ObjectValue") break;
        auto it=node->properties.find(node->type=="ObjectValue"?"Value":"PointOrigin");
        if (it==node->properties.end() || !it->second.starts_with('@')) break;
        auto& link=it->second;
        int id;
        auto end=link.data()+link.size();
        auto parsed=std::from_chars(link.data()+1,end,id);
        if (parsed.ec!=std::errc{} || parsed.ptr!=end || id<=0) break;
        node=nullptr;
        for (auto& obj:doc.objects) if (obj.id==id) {node=&obj;break;}
    }
    return {};
}
}
