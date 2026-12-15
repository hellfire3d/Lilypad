#include "studio.h"
#include "content_paths.h"
#include "viewport.h"
#include "material_browser.h"
#include <QDockWidget>
#include <QFileInfo>
#include <QDir>
#include <QStatusBar>
#include <set>

namespace {
using Edge=std::pair<size_t,size_t>;
std::vector<Edge> edges(const Face& face) {
    auto index=[&](int i){return face.corners[face.count==4?quadLoop[i]:i].vertex;};
    std::vector<Edge> result;
    for (int i=0;i<face.count;i++) {
        auto a=index(i),b=index((i+1)%face.count);
        result.emplace_back(std::min(a,b),std::max(a,b));
    }
    return result;
}
std::set<int> connected(const Geometry& mesh,std::set<int> result) {
    std::map<Edge,std::vector<int>> incidence;
    for (int i=0;i<int(mesh.faces.size());i++)
        for (auto e:edges(mesh.faces[i])) incidence[e].push_back(i);
    std::vector<int> stack(result.begin(),result.end());
    while (!stack.empty()) {
        auto i=stack.back();
        stack.pop_back();
        for (auto e:edges(mesh.faces[i]))
            for (int next:incidence[e])
                if (result.insert(next).second) stack.push_back(next);
    }
    return result;
}
QVector3D center(const Geometry& mesh,const Face& face) {
    QVector3D p;
    for (int i=0;i<face.count;i++) {
        auto v=mesh.vertices[face.corners[i].vertex];
        p+=QVector3D(v.x,v.y,v.z);
    }
    return p/face.count;
}
}
void Studio::assignMaterial() {
    if (file.isEmpty() || !QDir(projectDirectory(file)+"/vram").exists()) {
        statusBar()->showMessage("Save the level in a project with a vram folder first.");
        return;
    }
    materialDock->show();
    materialDock->raise();
    const auto& selected=viewport->selection.elements;
    if (viewport->tool==Tool::Face && !selected.empty()) {
        const auto& faces=viewport->mesh().faces;
        const auto& material=faces.at(selected.front().face).material;
        if (material!="-" && std::all_of(selected.begin(),selected.end(),[&](const Element& item){
            return faces.at(item.face).material==material;
        })) {
            auto path=QString::fromStdString(material);
            statusBar()->showMessage(browser->reveal(path)
                ?tr("Selected %1. Right-click to inspect or edit.").arg(path)
                :tr("Material missing from the browser: %1").arg(path));
            return;
        }
    }
    statusBar()->showMessage("Select faces, then click a material to apply it.");
}

void Studio::paintMaterial(QString path,int mode,double radius) {
    auto& sel=viewport->selection;
    if (!viewport->hasSelection() || viewport->tool!=Tool::Face || stopAction->isEnabled()) {
        statusBar()->showMessage("Select a face in edit mode first.");
        return;
    }
    auto& mesh=viewport->mesh();
    std::set<int> faces;
    for (auto& e:sel.elements) faces.insert(e.face);
    if (mode==1) faces=connected(mesh,faces);
    else if (mode==2) {
        std::vector<QVector3D> origins;
        for (int index:faces) origins.push_back(center(mesh,mesh.faces[index]));
        for (int i=0;i<int(mesh.faces.size());i++) {
            if (faces.contains(i)) continue;
            auto p=center(mesh,mesh.faces[i]);
            for (auto origin:origins) if ((p-origin).lengthSquared()<=radius*radius) {
                faces.insert(i);
                break;
            }
        }
    }
    for (auto index:faces) {
        auto& face=mesh.faces[index];
        if (face.material=="-") {
            face.kind.insert(1,"T");
            for (int j=0;j<face.count;j++) {
                face.corners[j].u=(j&1)?255:0;
                face.corners[j].v=(j&2)?255:0;
            }
        }
        face.material=path.toStdString();
    }
    commitGeometry();
    inspectGeometry();
    statusBar()->showMessage(tr("Applied %1 to %2 faces").arg(path).arg(faces.size()));
}
