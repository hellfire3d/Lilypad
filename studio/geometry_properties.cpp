#include "decimal.h"
#include "studio.h"
#include "viewport.h"
#include "geometry_colors.h"
#include "inspector.h"
#include <QInputDialog>
#include <QStatusBar>
#include <sstream>
#include <cmath>

namespace {
Vec vectorInput(const QString& text) {
    Vec v;
    std::istringstream input(text.toStdString());
    std::string tail;
    if (!(input>>v.x>>v.y>>v.z) || input>>tail ||
        std::max({std::abs(v.x),std::abs(v.y),std::abs(v.z)})>1000000)
        throw std::runtime_error("Enter three coordinates separated by spaces.");
    return v;
}
QString coordinates(Vec v) {
    return QString::fromStdString(decimal::number(v.x)+" "+decimal::number(v.y)+" "+decimal::number(v.z));
}
}

void Studio::inspectGeometry() {
    if (!viewport->hasSelection()) { inspect(selected); return; }
    const auto& sel=viewport->selection;
    const auto& mesh=viewport->mesh();
    const auto& first=sel.elements.front();
    const auto& face=mesh.faces[first.face];
    const bool single=sel.elements.size()==1;
    const auto tool=viewport->tool;
    QString kind=tool==Tool::Vertex?"Vertex":tool==Tool::Edge?"Edge":"Face";
    auto caption=single?tr("Level Geometry"):tr("%1 selected").arg(sel.elements.size());
    properties->begin(kind,caption);
    if (sel.ids.size()>1) properties->field("Transform","Move by","0 0 0",true);
    auto color=GeometryColors(mesh,sel,tool).common(mesh);
    properties->field("Appearance","Color",color?coordinates(*color):QString(),true);
    if (tool==Tool::Face) {
        if (single) {
            properties->field("Appearance","Shading",face.kind.front()=='G'?"Gouraud":"Flat");
            for (int i=0;i<face.count;++i)
                properties->field("Corner Colors","Color "+QString::number(i),coordinates(face.corners[i].color),true);
            properties->field("Geometry","Face",QString::number(first.face));
            properties->field("Geometry","Points",QString::number(face.count),true);
        }
        auto common=[&](auto read) {
            auto value=read(face);
            for (auto& e:sel.elements) if (read(mesh.faces[e.face])!=value) return QString();
            return value;
        };
        properties->field("Geometry","Flags",common([](auto& f){return QString::number(f.flags);}),true);
        auto flag=[&](QString name,int mask) {
            auto value=common([mask](auto& f){return QString(f.flags&mask?"true":"false");});
            if (value.isEmpty()) properties->mixed("Appearance",name,"true");
            else properties->field("Appearance",name,value,true);
        };
        flag("Environment Map",2);
        flag("Draw Behind",4);
        properties->field("Appearance","Material",common([](auto& f){return QString::fromStdString(f.material);}));
        auto animation=common([](auto& f){return "@"+QString::number(f.scroll);});
        properties->reference("Appearance","UV Animation",animation.isEmpty()?"@-1":animation,doc);
        auto blend=common([](auto& f){
            return QString::fromStdString(f.translucent()?f.blend:"Opaque");
        });
        properties->field("Appearance","Blend",blend,true);
    }
    if (single) {
        for (auto id:sel.ids)
            properties->field("Vertices","Vertex "+QString::number(id),coordinates(mesh.vertices[id]),true);
        if (tool==Tool::Face) for (int k=0;k<face.count;k++) {
            const auto& c=face.corners[k];
            properties->field("Texture Coordinates","UV "+QString::number(k),QString::fromStdString(decimal::number(c.u)+" "+decimal::number(c.v)),true);
        }
    } else properties->field("Geometry","Vertices",QString::number(sel.ids.size()));
    properties->finish();
    statusBar()->showMessage(single?kind+" selected":caption);
}
bool Studio::editGeometry(QString name,QString text) {
    auto& sel=viewport->selection;
    auto& mesh=viewport->mesh();
    if (sel.elements.empty()) return false;
    auto& first=sel.elements.front();
    auto& face=mesh.faces[first.face];
    try {
        if (name=="Color" || name.startsWith("Color ")) {
            auto rgb=vectorInput(text);
            for (float c:{rgb.x,rgb.y,rgb.z})
                if (c<0 || c>255 || std::floor(c)!=c) throw std::runtime_error("Use RGB bytes from 0 to 255.");
            int corner=name=="Color"?-1:name.mid(6).toInt();
            if (corner>=0 && (viewport->tool!=Tool::Face || sel.elements.size()!=1 || corner>=face.count))
                return false;
            GeometryColors(mesh,sel,viewport->tool).apply(mesh,rgb,corner);
        } else if (name=="Move by") {
            auto d=vectorInput(text);
            for (auto id:sel.ids) {
                auto& p=mesh.vertices[id];
                p.x+=d.x; p.y+=d.y; p.z+=d.z;
            }
        } else if (name=="Points") {
            int count=text.toInt();
            if (count!=3 && count!=4) throw std::runtime_error("Faces have 3 or 4 points.");
            if (count==4 && face.count==3) {
                auto input=QInputDialog::getText(this,"Fourth point","Existing vertex ID and UV (id u v)");
                std::istringstream in(input.toStdString());
                size_t index;
                int u,v;
                std::string extra;
                if (!(in>>index>>u>>v) || in>>extra || index>=mesh.vertices.size() ||
                    std::find(sel.ids.begin(),sel.ids.end(),index)!=sel.ids.end() ||
                    u<0 || u>255 || v<0 || v>255)
                    throw std::runtime_error("Supply another vertex ID and two UV bytes.");
                face.corners[3]={index,face.corners[2].color,float(u),float(v)};
            }
            face.count=count;
            face.kind.back()=char('0'+count);
            first.ids.clear();
            for (int j=0;j<count;j++) first.ids.push_back(face.corners[count==4?quadLoop[j]:j].vertex);
            sel.rebuild();
        } else if (name=="UV Animation") {
            bool ok=false;
            int id=text.mid(1).toInt(&ok);
            if (!ok || (id && std::none_of(doc.objects.begin(),doc.objects.end(),
                [id](auto& obj){return obj.type=="UVAnimation" && obj.id==id;}))) return false;
            for (auto& e:sel.elements) mesh.faces[e.face].scroll=id;
        } else if (name=="Blend") {
            if (!Face::validBlend(text.toStdString())) return false;
            for (auto& e:sel.elements) {
                auto& target=mesh.faces[e.face];
                target.blend=text=="Opaque"?"Average":text.toStdString();
                target.flags=text=="Opaque"?target.flags&~1:target.flags|1;
            }
        } else if (name=="Environment Map" || name=="Draw Behind") {
            const int mask=name=="Environment Map"?2:4;
            for (auto& e:sel.elements) {
                auto& flags=mesh.faces[e.face].flags;
                flags=text=="true"?flags|mask:flags&~mask;
            }
        } else if (name=="Flags") {
            bool ok=false;
            auto value=text.toUShort(&ok);
            if (!ok) throw std::runtime_error("Expected an unsigned 16-bit flag value.");
            for (auto& e:sel.elements) mesh.faces[e.face].flags=value;
        } else if (name.startsWith("Vertex ")) {
            mesh.vertices.at(name.mid(7).toUInt())=vectorInput(text);
        } else if (name.startsWith("UV ")) {
            std::istringstream in(text.toStdString());
            int u,v;
            std::string extra;
            if (!(in>>u>>v) || in>>extra || u<0 || v<0 || u>255 || v>255)
                throw std::runtime_error("U and V must be integers between 0 and 255.");
            auto& c=face.corners.at(name.mid(3).toInt());
            c.u=u; c.v=v;
        }
        commitGeometry();
    } catch (const std::exception& ex) {
        statusBar()->showMessage(QString::fromUtf8(ex.what()));
        return false;
    }
    if (name=="Points" || name=="Move by" || name=="Blend" || name=="Flags" ||
        name=="Environment Map" || name=="Draw Behind" || name.startsWith("Color")) {
        QTimer::singleShot(0,this,[this]{
            if (viewport->hasSelection()) inspectGeometry();
        });
    }
    return true;
}

void Studio::extrude() {
    auto& sel=viewport->selection;
    if (!viewport->hasSelection() || viewport->tool==Tool::Vertex || stopAction->isEnabled()) {
        statusBar()->showMessage("Select an edge or a face in edit mode first.");
        return;
    }
    auto input=QInputDialog::getText(this,"Extrude","Offset X Y Z");
    if (input.isEmpty()) return;
    Vec d;
    try {d=vectorInput(input);}
    catch (const std::exception& ex) {statusBar()->showMessage(ex.what()); return;}
    if (!d.x && !d.y && !d.z) return;
    extrudeGeometry(viewport->mesh(),sel,d);
    commitGeometry();
    inspectGeometry();
}
