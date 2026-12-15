#include "studio.h"
#include "grid_editor.h"
#include "inspector.h"
#include "viewport.h"
#include "TreeWidget.h"
#include <QStatusBar>
#include <QDockWidget>
#include <algorithm>
#include <cmath>
#include <set>

void Studio::selectCollision() {
    if (!viewport->hasSelection() || viewport->tool!=Tool::Face) {
        statusBar()->showMessage("Select faces in wireframe first.");
        return;
    }
    std::set<int> faces;
    for (auto& element:viewport->selection.elements) faces.insert(element.face);
    QList<QTreeWidgetItem*> matches;
    for (QTreeWidgetItemIterator it(explorer);*it;++it) {
        auto& obj=doc.objects.at((*it)->data(0,Qt::UserRole).toInt());
        if (obj.type=="GridSquare" && obj.properties.contains("Surface") &&
            faces.contains(std::stoi(obj.properties.at("Surface")))) matches.append(*it);
    }
    if (matches.empty()) {
        statusBar()->showMessage("No linked collision layers. Use Insert > Grid Square on one face.");
        return;
    }
    QSignalBlocker block(explorer);
    explorer->clearSelection();
    explorer->setCurrentItem(matches.front());
    for (auto item:matches) {
        for (auto p=item->parent();p;p=p->parent()) p->setExpanded(true);
        item->setSelected(true);
    }
    explorer->scrollToItem(matches.front());
    block.unblock();
    selectionChanged();
    gridDock->show();
    gridDock->raise();
    statusBar()->showMessage(tr("%1 linked collision layers").arg(matches.size()));
}

void Viewport::selectSurfaces(const Document& doc,const std::vector<int>& indices) {
    if (gridEditor) gridEditor->sync(indices);
    outlines.clear();
    std::set<int> stacks,animations;
    auto outline=[&](const Object& obj){
        auto& fields=obj.properties;
        auto& line=outlines.emplace_back();
        if (fields.contains("Surface")) {
            const auto& face=geometry.faces.at(std::stoul(fields.at("Surface")));
            for (int i=0;i<face.count;++i)
                line.push_back(geometry.vertices.at(face.corners[face.count==4?quadLoop[i]:i].vertex));
        } else {
            for (int i:quadLoop) line.push_back(geometry.vertices.at(std::stoul(fields.at("Vertex"+std::to_string(i)))));
        }
        for (auto& p:line) p.y+=std::stof(fields.at("HeightOffset"));
    };
    for (int index:indices) {
        auto& obj=doc.objects.at(index);
        if (indices.size()>1 && obj.type=="FormSquare" && routes.contains(obj.id))
            visibleSegments.emplace_back(obj.id,obj.type);
        if (obj.type=="GridStack") stacks.insert(obj.id);
        if (obj.type=="UVAnimation") animations.insert(obj.id);
        if (obj.type=="GridSquare") outline(obj);
    }
    if (!animations.empty()) for (auto& face:geometry.faces) if (animations.contains(face.scroll)) {
        auto& line=outlines.emplace_back();
        for (int k=0;k<face.count;++k)
            line.push_back(geometry.vertices.at(face.corners[face.count==4?quadLoop[k]:k].vertex));
    }
    if (!stacks.empty()) for (auto& obj:doc.objects)
        if (obj.type=="GridSquare" && stacks.contains(obj.parent)) outline(obj);
    update();
}
