#include "studio.h"
#include "viewport.h"
#include "inspector.h"
#include "icons.h"
#include <QMenu>
#include <QPainter>
#include <QStatusBar>
#include <algorithm>
#include <cmath>
#include <sstream>

namespace {
bool vectorValue(const std::string& value) {
    std::istringstream input(value);
    float x,y,z;
    char extra;
    return (input>>x>>y>>z) && !(input>>extra) &&
           std::isfinite(x) && std::isfinite(y) && std::isfinite(z);
}

// Documents store parents before children. Carry the owning mesh through
// script and folder nodes without treating them as additional transforms.
std::map<int,const Mesh*> parents(const Document& doc,const Frame& frame) {
    std::map<int,const Mesh*> result;
    for (const auto& mesh:frame.meshes) {
        if (mesh.editorIndex<0 || mesh.editorIndex>=int(doc.objects.size())) continue;
        const auto& obj=doc.objects[mesh.editorIndex];
        if (obj.type=="MeshEntity" && mesh.scale>0) result.emplace(obj.id,&mesh);
    }
    for (const auto& obj:doc.objects) {
        if (obj.type!="Script" && obj.type!="Folder") continue;
        auto parent=result.find(obj.parent);
        if (parent!=result.end()) result.emplace(obj.id,parent->second);
    }
    return result;
}
}

std::vector<std::string> Viewport::localFields(const Document& doc,const std::vector<int>& indices) const {
    if (indices.empty()) return {};
    const auto& type=doc.objects.at(indices.front()).type;
    if (type!="Script" && type!="Vector3Value") return {};
    auto meshes=parents(doc,editFrame);
    bool world=doc.objects.at(indices.front()).properties.contains("PointOrigin");
    for (int i:indices) {
        const auto& obj=doc.objects.at(i);
        if (obj.type!=type || obj.properties.contains("PointOrigin")!=world) return {};
        if (world ? entities::worldOffsets(doc,obj).empty() : !meshes.contains(obj.parent)) return {};
    }
    std::vector<std::string> fields;
    for (auto& [key,value]:doc.objects.at(indices.front()).properties) {
        if (type=="Vector3Value" && key!="Value") continue;
        if (key.ends_with("Color") || key.ends_with("Ambient") || key=="Tint") continue;
        if (std::all_of(indices.begin(),indices.end(),[&](int i){
            const auto& props=doc.objects[i].properties;
            return props.contains(key) && vectorValue(props.at(key));
        })) fields.push_back(key);
    }
    return fields;
}

void Studio::localPointMenu(QMenu& menu) {
    auto fields=viewport->localFields(doc,selection);
    auto move=[this](const std::string& key,const std::set<int>& children) {
        properties->commitEdit();
        moveAction->trigger();
        if (!children.empty()) viewport->picked(children,Qt::NoModifier);
        viewport->beginLocalPoints(doc,selection,key);
        bool world=doc.objects.at(selection.front()).properties.contains("PointOrigin");
        statusBar()->showMessage(world ? tr("Move a shared world offset. All its markers move together. Esc exits.") :
            tr("Move in model coordinates. Shift adds, Ctrl toggles, Esc exits."),8000);
    };
    auto label=tr("Move Local Point");
    auto worldLabel=tr("Move World Offset");
    if (doc.objects.at(selection.front()).type=="Vector3Value") {
        if (doc.objects.at(selection.front()).properties.contains("PointOrigin")) label=worldLabel;
        if (!fields.empty()) menu.addAction(silk("vector"),label,this,[move]{move("Value",{});});
        return;
    }

    // Keep the same shortcut on a script after its vector becomes a child.
    // Only offer names with a single matching point on each selected script.
    std::set<int> owners;
    for (int i:selection) owners.insert(doc.objects.at(i).id);
    std::map<std::string,std::map<int,int>> candidates;
    for (int i=0;i<int(doc.objects.size());++i) {
        const auto& obj=doc.objects[i];
        if (obj.type!="Vector3Value" || !owners.contains(obj.parent)) continue;
        auto& group=candidates[obj.name];
        if (!group.emplace(obj.parent,i).second) group[obj.parent]=-1;
    }
    QMenu *localMenu=nullptr,*worldMenu=nullptr;
    auto add=[&](QString name,const std::string& key,std::set<int> children) {
        bool world=!children.empty() && doc.objects[*children.begin()].properties.contains("PointOrigin");
        auto& sub=world?worldMenu:localMenu;
        if (!sub) sub=menu.addMenu(silk("vector"),world?worldLabel:label);
        sub->addAction(name,this,[move,key,children]{move(key,children);});
    };
    for (const auto& key:fields) add(QString::fromStdString(key),key,{});
    for (const auto& [name,group]:candidates) {
        if (group.size()!=owners.size()) continue;
        std::set<int> indices;
        for (auto [owner,i]:group) indices.insert(i);
        if (indices.contains(-1) || viewport->localFields(doc,{indices.begin(),indices.end()}).empty()) continue;
        add(QString::fromStdString(name),"Value",indices);
    }
}

void Viewport::beginLocalPoints(const Document& doc,const std::vector<int>& indices,const std::string& key) {
    clearSelection();
    pointField=key;
    selectObjects(doc,indices);
    if (points.empty()) return;
    focusRoute();
    setFocus();
}

void Viewport::endLocalPoints() {
    if (pathPoints.active()) {
        clearSelection();
        pathPoints={};
        bounds={};
        return;
    }
    if (pointField.empty()) return;
    cancelBox();
    if (entityDrag.active()) finishDrag(true);
    points.clear();
    pointField.clear();
    objects.clear();
    bounds={};
    update();
}

bool Viewport::selectLocalPoints(const Document& doc,const std::vector<int>& indices) {
    points.clear();
    if (indices.empty()) {pointField.clear();return false;}
    const auto& type=doc.objects.at(indices.front()).type;
    auto meshes=parents(doc,editFrame);
    bool linked=doc.objects.at(indices.front()).properties.contains("PointOrigin");
    // A fly and a guard can both have "Offset" at the very same slots.
    // Offer matching points on copies of the same controller only.
    std::map<int,std::string> owners;
    if (linked) for (auto& o:doc.objects) if (o.type=="Script") owners.emplace(o.id,o.name);
    std::set<std::pair<std::string,std::string>> names;
    auto identity=[&](const Object& obj) {
        return std::pair{obj.name,owners.contains(obj.parent)?owners.at(obj.parent):std::string{}};
    };
    for (int i:indices) names.insert(identity(doc.objects.at(i)));
    for (int i=0;i<int(doc.objects.size());++i) {
        const auto& obj=doc.objects[i];
        if (obj.type!=type || (type!="Script" && type!="Vector3Value") ||
            obj.properties.contains("PointOrigin")!=linked || !names.contains(identity(obj))) continue;
        auto field=obj.properties.find(pointField);
        if (field==obj.properties.end() || !vectorValue(field->second)) continue;
        if (linked) {
            auto positions=entities::worldOffsets(doc,obj);
            if (!positions.empty()) points.emplace(i,LocalPoint{std::move(positions),QMatrix4x4()});
            continue;
        }
        if (!meshes.contains(obj.parent)) continue;
        auto world=entities::matrix(*meshes.at(obj.parent));
        bool ok;
        auto inverse=world.inverted(&ok);
        if (ok) points.emplace(i,LocalPoint{{world.map(entities::field(obj,pointField.c_str()))},inverse});
    }
    if (!std::all_of(indices.begin(),indices.end(),[&](int i){return points.contains(i);})) {
        points.clear();
        pointField.clear();
        return false;
    }
    zoneParts.clear();
    for (int i:indices) objects.emplace(i,doc.objects[i]);
    return true;
}

QRect Viewport::pointRect(int index,QVector3D position) const {
    return markerRect(index,position,silk("vector").actualSize({16,16}));
}

void Viewport::paintLocalPoints() {
    QPainter painter(this);
    auto icon=silk("vector");
    for (const auto& [i,point]:points) for (auto position:point.positions) {
        auto r=pointRect(i,position);
        if (!r.intersects(rect())) continue;
        bool selected=objects.contains(i);
        painter.fillRect(r,selected?palette().highlight():palette().base());
        painter.setPen(selected?palette().highlightedText().color():palette().mid().color());
        painter.drawRect(r.adjusted(0,0,-1,-1));
        icon.paint(&painter,r);
    }
}

std::set<int> Viewport::pointHits(QPoint p,QRect box) const {
    std::set<int> hits;
    for (const auto& [i,point]:points) for (auto position:point.positions) {
        auto r=pointRect(i,position);
        if (!box.isEmpty()) {
            if (box.intersects(r)) hits.insert(i);
        } else if (r.contains(p)) {
            if (!objects.contains(i)) return {i};
            hits={i};
        }
    }
    return hits;
}

static std::string movedPoint(const Object& obj,const std::string& field,const QMatrix4x4& inverse,QVector3D delta) {
    if (delta.isNull()) return obj.properties.at(field);
    return entities::text(entities::field(obj,field.c_str())+inverse.mapVector(delta));
}

entities::Objects Viewport::pointEdits() const {
    auto delta=entityDrag.transform().map(QVector3D());
    if (delta.isNull()) return {};
    auto edits=objects;
    for (auto& [i,obj]:edits)
        obj.properties[pointField]=movedPoint(obj,pointField,points.at(i).inverse,delta);
    return edits;
}

void Viewport::previewPoint(bool cancel) {
    if (objects.size()!=1 || !previewCoordinate) return;
    const auto& [i,obj]=*objects.begin();
    auto delta=cancel?QVector3D():entityDrag.transform().map(QVector3D());
    auto value=movedPoint(obj,pointField,points.at(i).inverse,delta);
    previewCoordinate(QString::fromStdString(pointField),QString::fromStdString(value));
}
