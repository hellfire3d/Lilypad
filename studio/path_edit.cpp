#include "studio.h"
#include "viewport.h"
#include <QAction>
#include <QStatusBar>
#include <cmath>

namespace {
std::string coordinates(QVector3D p) {
    return std::to_string(qRound(p.x()))+" "+std::to_string(qRound(p.y()))+" "+std::to_string(qRound(p.z()));
}

Object segment(int id,int path,int ordinal,const std::string& type,Vec anchor) {
    Object obj{id,path,type,std::to_string(ordinal)+" - "+type.substr(0,type.size()-7)};
    auto& p=obj.properties;
    QVector3D start(qRound(anchor.x),qRound(anchor.y),qRound(anchor.z));
    constexpr int tile=int(handles::stud);
    const QVector3D along(tile,0,0),across(0,0,tile);
    p["Start"]=coordinates(start);
    if (type=="ArcSegment") {
        // PATH.C represents one full turn by radius * 0x6487 / 4096.
        p["Center"]=coordinates(start+across);
        p["Normal"]="0 -4096 0";
        p["Pitch"]="0";
        p["Radius"]=std::to_string(tile);
        p["Length"]=std::to_string((tile*0x6487)>>14);
    } else {
        p["Length"]=std::to_string(4*tile);
        p["End"]=coordinates(start+4*along);
        if (type=="SplineSegment") {
            p["Control1"]=coordinates(start+along+across);
            p["Control2"]=coordinates(start+3*along+across);
        }
    }
    return obj;
}
}

void Studio::insertPath(const std::string& type,int workspace,int next) {
    if (stopAction->isEnabled()) endPlay();
    int path=0,folder=0,ordinal=1;
    if (selected>=0) {
        const auto& target=doc.objects.at(selected);
        if (target.type=="Folder" && target.parent==workspace) folder=target.id;
        if (type!="Path") {
            if (target.type=="Path") path=target.id;
            else if (target.type.ends_with("Segment")) path=target.parent;
        }
    }
    auto start=viewport->camera().position;
    std::set<std::string> names;
    for (const auto& node:doc.objects) {
        if (!folder && node.parent==workspace && node.type=="Folder" && node.name=="Paths") folder=node.id;
        if (node.type=="Path") names.insert(node.name);
        if (path && node.parent==path && node.type.ends_with("Segment")) {
            start=viewport->routeEnd(node.id);
            ++ordinal;
        }
    }
    auto size=doc.objects.size();
    if (!path) {
        if (!folder) {
            folder=next++;
            doc.objects.push_back({folder,workspace,"Folder","Paths"});
        }
        int n=1;
        while (names.contains("Path "+std::to_string(n))) ++n;
        path=next++;
        doc.objects.push_back({path,folder,"Path","Path "+std::to_string(n)});
    }
    doc.objects.push_back(segment(next,path,ordinal,type=="Path"?"LineSegment":type,start));
    try {viewport->refresh(doc);}
    catch (const std::exception& e) {
        doc.objects.resize(size);
        statusBar()->showMessage(QString::fromUtf8(e.what()));
        return;
    }
    rememberInsertion(size);
    rebuildTree(int(doc.objects.size()-1));
    viewport->focusRoute();
}

bool Viewport::selectSegments(const Document& doc,const std::vector<int>& indices) {
    if (indices.empty()) return false;
    std::set<int> parents;
    for (int i:indices) {
        const auto& node=doc.objects.at(i);
        if (node.type=="Path") parents.insert(node.id);
        else if (!node.type.ends_with("Segment")) return false;
    }
    visibleSegments.clear();
    for (int i:indices) if (doc.objects[i].type.ends_with("Segment"))
        objects.emplace(i,doc.objects[i]);
    if (!parents.empty()) for (size_t i=0;i<doc.objects.size();++i) {
        const auto& node=doc.objects[i];
        if (parents.contains(node.parent) && node.type.ends_with("Segment")) objects.emplace(int(i),node);
    }
    for (auto& [i,node]:objects) visibleSegments.emplace_back(node.id,node.type);
    return true;
}
