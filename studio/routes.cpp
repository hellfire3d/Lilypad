#include "decimal.h"
#include "viewport.h"
#include <QVector3D>
#include <algorithm>
#include <charconv>
#include <cmath>

void Viewport::setRoute(Object& obj,int index,const std::string& path) const {
    auto& fields=obj.properties;
    if (path=="@0") {
        if (!fields.contains("Path")) return;
        auto mesh=std::find_if(editFrame.meshes.begin(),editFrame.meshes.end(),
                               [index](const Mesh& m){return m.editorIndex==index;});
        auto number=[](float v){return decimal::number(v);};
        auto p=mesh!=editFrame.meshes.end()?mesh->position:routes.at(obj.id).at(0);
        fields["Position"]=number(p.x)+" "+number(p.y)+" "+number(p.z);
        if (mesh!=editFrame.meshes.end() && (!fields.contains("AlignToPath") || fields.at("AlignToPath")!="false")) {
            // Keep the actual bank and slope when detaching a runner.
            // Reconstructing Euler angles here also reapplies any old basis.
            for (int i=0;i<3;++i) {
                const auto& v=mesh->axes[i];
                fields[std::string("Basis")+"XYZ"[i]]=number(v.x)+" "+number(v.y)+" "+number(v.z);
            }
            fields["Yaw"]=fields["Pitch"]=fields["Roll"]="0";
        }
        for (auto key:{"Path","Segment","Distance","PathOffset","Speed","AlignToPath",
                       "Repeat","OneShot","Backwards","RunnerActive","ProjectOnLand","LocalAlign"}) fields.erase(key);
        return;
    }
    if (fields.contains("Path") && fields.at("Path")==path) return;
    fields.erase("Position");
    fields["Path"]=path;
    fields["Segment"]=fields["Distance"]="0";
    fields.try_emplace("Speed","0");
    fields.try_emplace("PathOffset","0 0 0");
    for (auto key:{"AlignToPath","RunnerActive"}) fields.try_emplace(key,"true");
    for (auto key:{"Backwards","OneShot","Repeat","ProjectOnLand","LocalAlign"}) fields.try_emplace(key,"false");
}

void Viewport::selectRoute(const Document& doc,int index) {
    visibleSegments.clear();
    routeOffset={};
    if (index<0) {update();return;}
    // A rider's script can point to one of several identical moving platforms.
    // Show its carrier and path as guides, never as movable selection handles.
    const Object* subject=&doc.objects.at(index);
    if (subject->type=="Script") for (const auto& child:doc.objects) {
        if (child.parent!=subject->id || child.type!="ObjectValue" || child.name!="Log") continue;
        const auto& link=child.properties.at("Value");
        if (link.starts_with("@")) {
            int id=0;
            std::from_chars(link.data()+1,link.data()+link.size(),id);
            for (const auto& obj:doc.objects)
                if (obj.id==id && obj.type=="MeshEntity") {subject=&obj;break;}
        }
    }
    const auto& selected=*subject;
    int path=0;
    if (selected.type=="Path") path=selected.id;
    else if ((selected.type=="MeshEntity" || selected.type=="SpriteBillboard") && selected.properties.count("Path")) {
        routeOffset=entities::field(selected,"PathOffset");
        const auto& link=selected.properties.at("Path");
        if (!link.empty() && link.front()=='@')
            std::from_chars(link.data()+1,link.data()+link.size(),path);
    }
    for (const auto& obj:doc.objects)
        if (((obj.id==selected.id && obj.type!="SpriteBillboard") || (path && obj.parent==path) ||
            (selected.type=="MeshEntity" && obj.parent==selected.id && obj.type!="FormSquare")) && routes.count(obj.id))
            visibleSegments.emplace_back(obj.id,obj.type);
    update();
}

void Viewport::drawRoute() {
    if (!hasSelection() && !outlines.empty()) {
        auto color=palette().color(QPalette::Highlight);
        glColor3f(color.redF(),color.greenF(),color.blueF());
        glLineWidth(3);
        for (auto& line:outlines) {
            glBegin(GL_LINE_LOOP);
            for (auto p:line) glVertex3f(p.x,p.y,p.z);
            glEnd();
        }
        glLineWidth(1);
    }
    // MapDebugDisplayPath uses PSX BGR colours.
    for (const auto& [id,kind]:visibleSegments) {
        if (entityDrag.active() && entities::isVolume(objects.begin()->second.type)) continue;
        glPushMatrix();
        if (kind.ends_with("Segment")) {
            auto offset=routeOffset;
            if (entityDrag.active() && !objects.begin()->second.type.ends_with("Segment")) {
                auto shift=[&](const auto& items) {
                    for (const auto& item:items) if (objects.contains(item.editorIndex)) {
                        QVector3D p(item.position.x,item.position.y,item.position.z);
                        offset+=entityDrag.transform().map(p)-p;
                    }
                };
                shift(editFrame.meshes);
                shift(editFrame.sprites);
            }
            glTranslatef(offset.x(),offset.y(),offset.z());
        } else if (entityDrag.active()) glMultMatrixf(entityDrag.transform().constData());
        GLenum primitive=GL_LINE_STRIP;
        if (entities::isVolume(kind)) {glColor3ub(128,0,128);primitive=GL_LINES;}
        else if (kind=="CollisionPoint") {glColor3ub(240,240,240);primitive=GL_POINTS;}
        else if (kind=="FormSquare") {
            auto color=palette().color(QPalette::Highlight);
            glColor3f(color.redF(),color.greenF(),color.blueF());
            glLineWidth(3);
            primitive=GL_LINES;
        }
        else if (kind=="MeshEntity") {glColor3ub(128,0,0);primitive=GL_LINES;}
        else if (kind=="SplineSegment") glColor3ub(128,0,0);
        else if (kind=="ArcSegment") glColor3ub(128,128,0);
        else glColor3ub(0,128,0);
        glBegin(primitive);
        for (auto p:routeLine(id)) glVertex3f(p.x,p.y,p.z);
        glEnd();
        if (kind=="FormSquare") glLineWidth(1);
        glPopMatrix();
    }
}

entities::Bounds Viewport::focusBounds(int targetIndex) const {
    QVector3D lo,hi;
    bool first=true;
    auto include=[&](const auto& points) {
        for (auto p:points) {
            QVector3D v(p.x,p.y,p.z);
            if (first) {lo=hi=v;first=false;}
            for (int i=0;i<3;++i) {
                lo[i]=std::min(lo[i],v[i]);
                hi[i]=std::max(hi[i],v[i]);
            }
        }
    };
    auto selected=[&](int i){return targetIndex<0?objects.contains(i):i==targetIndex;};
    if (targetIndex<0 && wireframe && !selection.ids.empty()) {
        entities::Bounds result;
        for (auto id:selection.ids) {
            auto p=geometry.vertices.at(id);
            result.include({p.x,p.y,p.z});
        }
        return result;
    }
    for (const auto& [index,point]:points) if (selected(index)) {
        for (auto v:point.positions) include(std::array{Vec{v.x(),v.y(),v.z()}});
    }
    for (const auto& m:frame.meshes) if (selected(m.editorIndex) && !m.model.empty()) {
        const auto& model=models->get(m.model);
        auto matrix=entities::matrix(m);
        std::vector<Vec> points;
        for (auto v:model.vertices(model.pose(m.animation,m.time))) {
            auto p=matrix.map(QVector3D(v.x,v.y,v.z));
            points.push_back({p.x(),p.y(),p.z()});
        }
        include(points);
    }
    for (const auto& s:frame.sprites) if (selected(s.editorIndex))
        include(std::array{s.position});
    for (const auto& [index,obj]:objects) if (speakers.contains(index)) {
        auto p=entities::field(obj,"Position");
        float r=entities::field(obj,"MaxRadius").x();
        include(std::array{Vec{p.x()-r,p.y(),p.z()},Vec{p.x()+r,p.y(),p.z()}});
    }
    if (targetIndex>=0 && first) return {};
    if (!zoneParts.empty()) {
        auto area=zoneBounds(false);
        if (area.valid) {lo=area.lo;hi=area.hi;first=false;}
    }
    if (first) for (const auto& [id,kind]:visibleSegments) include(routes.at(id));
    for (auto& p:pathPoints.handles) {
        auto v=p.position;
        include(std::array{Vec{v.x(),v.y(),v.z()}});
    }
    for (auto& line:outlines) include(line);
    if (first) return {};
    return {lo,hi,{},true};
}

void Viewport::focusRoute(int targetIndex) {
    if (simulation || cameraChanged) return;
    auto area=focusBounds(targetIndex);
    if (!area.valid) return;
    navigation.cancel();
    auto lo=area.lo,hi=area.hi;
    auto center=(lo+hi)*.5f;
    auto& c=frame.camera;
    c.view.reset();
    c.position={center.x(),center.y(),center.z()};
    // Fit the bounding sphere inside the narrower viewport angle.
    float slope=c.verticalSlope*std::min(1.f,float(width())/std::max(1,height()));
    float radius=(hi-lo).length()*.5f;
    if (!objects.empty() || targetIndex>=0) radius+=3.5f*handles::stud;
    if (slope>0) c.distance=std::max(100.f,radius*std::sqrt(1+1/(slope*slope)));
    update();
}
