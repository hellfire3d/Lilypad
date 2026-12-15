#include "decimal.h"
#include "studio.h"
#include "viewport.h"
#include "inspector.h"
#include <QStatusBar>
#include <algorithm>
#include <cmath>

namespace {
std::string unquote(const std::string& s) {
    return s.size()>=2 && s.front()=='"' && s.back()=='"'?s.substr(1,s.size()-2):s;
}
std::string vectorText(QVector3D v) {
    return decimal::number(v.x())+" "+decimal::number(v.y())+" "+decimal::number(v.z());
}
}

const Model& Viewport::modelFor(const Object& mesh) {
    return models->get(unquote(mesh.properties.at("Model")));
}

namespace {
// Older imports omit fields whose values match the runtime defaults.
const std::map<std::string,std::string> animationDefaults{
    {"Animation","\"\""},{"AnimationTick","0"},{"AnimationPeriod","1"},{"Playing","true"},
    {"Looped","true"},{"InterpolateAnimation","false"},
    {"ImageTick","0"},{"ImageStep","1"}
};
}

bool Studio::animationField(const std::string& key) {
    return animationDefaults.contains(key);
}

void Studio::inspectAnimation(const Object& mesh) {
    auto same=[&](auto read) {
        return std::all_of(selection.begin(),selection.end(),[&](int i){return read(doc.objects[i])==read(mesh);});
    };
    auto path=[](const Object& obj){
        auto field=obj.properties.find("Model");
        return field==obj.properties.end()?std::string{}:unquote(field->second);
    };
    properties->modelField(same(path)?QString::fromStdString(path(mesh)):QString());
    for (const auto& [key,fallback]:animationDefaults) {
        auto read=[&](const Object& obj){return obj.properties.contains(key)?obj.properties.at(key):fallback;};
        bool mixed=!same(read);
        if (key=="Animation") {
            if (!mixed) {
                try {
                    auto poses=[&](const Object& o){return viewport->modelFor(o).duration(unquote(read(o)));};
                    if (same(poses)) properties->field("Animation","Poses",QString::number(poses(mesh)));
                    auto period=[](const Object& o) {
                        auto it=o.properties.find("AnimationPeriod");
                        return it==o.properties.end()?1:std::max(1,int(std::stod(it->second)));
                    };
                    auto duration=[&](const Object& o){return poses(o)*period(o);};
                    if (same(duration))
                        properties->field("Animation","Length (ticks)",QString::number(duration(mesh)));
                } catch (const std::exception&) {
                    // Keep the action editable when a referenced model or clip is missing.
                }
            }
            if (modelChoices(mesh,key,"Animation",mixed)) continue;
        }
        auto label=QString::fromStdString(key),value=QString::fromStdString(read(mesh));
        if (mixed) properties->mixed("Animation",label,value);
        else properties->field("Animation",label,value,true);
    }
}

void Studio::changeModel(Object& obj,const std::string& value) {
    if (obj.properties["Model"]==value) return;
    obj.properties["Model"]=value;
    const auto& model=viewport->modelFor(obj);
    // Refuse incompatible contact bindings before rebuilding the scene.
    // Changing or dropping a named collision point can break a script.
    for (const auto& child:doc.objects) {
        if (child.parent!=obj.id || (child.type!="CollisionPoint" && !entities::isVolume(child.type))) continue;
        auto binding=child.properties.find("Part");
        auto part=binding==child.properties.end()?std::string{}:unquote(binding->second);
        if (!part.empty() && !model.namedParts().contains(part))
            throw std::runtime_error(child.name+" needs part "+part+". Rebind it before changing the model.");
        if (child.type=="CollisionPoint") {
            try { model.attachment(part,std::stoul(child.properties.at("Vertex")),0); }
            catch (const std::exception&) {
                throw std::runtime_error(child.name+" uses a vertex missing from this model. Rebind it first.");
            }
        }
    }
    auto clip=obj.properties.find("Animation");
    if (clip!=obj.properties.end() && !model.actions().contains(unquote(clip->second)))
        clip->second="\"\"";
    obj.properties.erase("AnimationTick");
}

bool Studio::modelChoices(const Object& obj,const std::string& key,QString category,bool mixed) {
    QStringList labels;
    try {
        if (obj.type=="CollisionCylinder" && key=="Axis") {
            labels={"X","Y","Z"};
        } else if (obj.type=="MeshEntity" && key=="Collision") {
            labels={"None","Platform","Hazard","Checkpoint","Trigger"};
        } else if (obj.type=="MeshEntity" && key=="Animation") {
            labels.append("(Default)");
            std::set<std::string> seen;
            for (int index:selection) {
                const auto& selectedMesh=doc.objects.at(index);
                if (!seen.insert(selectedMesh.properties.at("Model")).second) continue;
                const auto& clips=viewport->modelFor(selectedMesh).actions();
                if (seen.size()==1) {
                    for (const auto& [name,clip]:clips) labels.append(QString::fromStdString(name));
                } else {
                    for (int i=labels.size()-1;i>0;--i)
                        if (!clips.contains(labels[i].toStdString())) labels.removeAt(i);
                }
            }
        } else if ((obj.type=="CollisionPoint" || obj.type=="MeshPart" || entities::isVolume(obj.type)) && key=="Part") {
            auto owner=std::find_if(doc.objects.begin(),doc.objects.end(),
                                    [&](const Object& o){return o.id==obj.parent;});
            if (owner==doc.objects.end()) return false;
            if (owner->type=="ModelParts") {
                int meshId=owner->parent;
                owner=std::find_if(doc.objects.begin(),doc.objects.end(),
                                   [&](const Object& o){return o.id==meshId;});
                if (owner==doc.objects.end()) return false;
            }
            if (obj.type!="MeshPart") labels.append("(Default)");
            for (auto& entry:viewport->modelFor(*owner).namedParts())
                labels.append(QString::fromStdString(entry.first));
        } else return false;
    } catch (const std::exception&) {
        // Keep the editable string when a model file is missing.
        return false;
    }
    auto current=obj.properties.contains(key)?QString::fromStdString(unquote(obj.properties.at(key))):QString();
    int index=labels.indexOf(current.isEmpty()?QString("(Default)"):current);
    if (index<0 && !mixed && key!="Animation") return false;
    properties->choice(category,QString::fromStdString(key),mixed?-1:index,labels);
    return true;
}

bool Studio::prepareContact(Object& child) {
    if (selection.size()!=1 || doc.objects[selected].type!="MeshEntity") {
        statusBar()->showMessage("Select one MeshEntity in Explorer first.");
        return false;
    }
    const auto& owner=doc.objects[selected];
    child.parent=owner.id;
    if (child.type=="FormSquare") {
        auto size=entities::field(owner,"BoundsSize");
        if (!owner.properties.contains("Collision") || owner.properties.at("Collision")!="\"Platform\"" ||
            size.x()<256 || size.z()<256 || size.x()>65536 || size.z()>65536) {
            statusBar()->showMessage("Select a platform with at least one full tile of collision bounds.");
            return false;
        }
        std::set<std::pair<int,int>> occupied;
        for (const auto& part:doc.objects)
            if (part.parent==owner.id && part.type=="FormSquare")
                occupied.emplace(int(entities::field(part,"X").x()),int(entities::field(part,"Z").x()));
        for (int z=0;z<int(size.z()/256);++z) for (int x=0;x<int(size.x()/256);++x) {
            if (occupied.contains({x,z})) continue;
            child.properties={{"X",std::to_string(x)},{"Z",std::to_string(z)},{"HeightOffset","0"},{"Flags","3"}};
            child.name="Tile "+std::to_string(x)+", "+std::to_string(z);
            return true;
        }
        statusBar()->showMessage("Every tile already has a FormSquare. Expand the platform to edit its tiles.");
        return false;
    }
    child.properties["Enabled"]="true";
    if (entities::isVolume(child.type)) {
        child.properties["Part"]="\"\"";
        child.properties["Reaction"]="\"Inherit\"";
    }
    try {
        const auto& model=viewport->modelFor(owner);
        if (child.type=="CollisionPoint") {
            child.properties["Part"]="\"\"";
            child.properties["Vertex"]="0";
        } else {
            auto action=owner.properties.find("Animation");
            auto pose=model.pose(action==owner.properties.end()?"":unquote(action->second),0);
            const auto& vertices=model.vertices(pose);
            auto first=vertices.front();
            QVector3D lo(first.x,first.y,first.z),hi=lo;
            for (auto v:vertices) {
                QVector3D p(v.x,v.y,v.z);
                for (int i=0;i<3;++i) {
                    lo[i]=std::min(lo[i],p[i]);
                    hi[i]=std::max(hi[i],p[i]);
                }
            }
            auto half=(hi-lo)*.5f;
            for (int i=0;i<3;++i) half[i]=std::max(1.f,std::ceil(half[i]));
            auto center=(lo+hi)*.5f;
            child.properties["Offset"]=vectorText(center);
            if (child.type!="CollisionSphere") child.properties["Orientation"]="0 0 0";
            if (child.type=="CollisionBox") child.properties["HalfSize"]=vectorText(half);
            else {
                bool cylinder=child.type=="CollisionCylinder";
                float radius2=0;
                for (auto v:vertices) {
                    auto d=QVector3D(v.x,v.y,v.z)-center;
                    if (cylinder) d.setY(0);
                    radius2=std::max(radius2,d.lengthSquared());
                }
                // Both tests are strict, including the cylinder's end caps.
                child.properties["RadiusSquared"]=decimal::number(std::floor(radius2)+1);
                if (cylinder) {
                    child.properties["Axis"]="\"Y\"";
                    child.properties["HalfLength"]=std::to_string(int((hi.y()-lo.y())*.5f)+1);
                }
            }
            if (!owner.properties.contains("Collision") || owner.properties.at("Collision")=="\"None\"")
                statusBar()->showMessage("Set Collision on the parent MeshEntity to activate this volume.");
        }
    } catch (const std::exception& error) {
        statusBar()->showMessage(QString::fromUtf8(error.what()));
        return false;
    }
    return true;
}
