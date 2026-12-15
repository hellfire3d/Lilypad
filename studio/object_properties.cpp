#include "decimal.h"
#include "studio.h"
#include "action_choices.h"
#include "checkpoint_slots.h"
#include "viewport.h"
#include "inspector.h"
#include "TreeWidget.h"
#include <QStatusBar>
#include <QTabWidget>
#include <QTimer>
#include <algorithm>
#include <cmath>


void Studio::inspectProperties() {
    if (selection.empty()) {
        properties->begin("","");
        properties->finish();
        return;
    }
    const auto& obj=doc.objects.at(selected);
    const bool multiple=selection.size()>1;
    auto all=[&](auto predicate) {
        return std::all_of(selection.begin(),selection.end(),[&](int i){return predicate(doc.objects[i]);});
    };
    auto differs=[&](const std::string& key) {
        return !all([&](const Object& o){return o.properties.at(key)==obj.properties.at(key);});
    };
    auto type=all([&](const Object& o){return o.type==obj.type;})?QString::fromStdString(obj.type):tr("Objects");
    properties->begin(type,multiple?tr("%1 selected").arg(selection.size()):QString::fromStdString(obj.name));
    properties->field("Data","ClassName",type);
    if (!multiple) {
        properties->field("Data","Name",QString::fromStdString(obj.name),obj.type!="Workspace" &&
                          obj.type!="Lighting" && (obj.type!="Camera" || obj.properties.contains("Heading")) &&
                          obj.type!="Darkness");
        if (obj.type=="LevelGeometry") properties->field("Geometry","Faces",QString::number(viewport->faceCount()));
    }
    const bool entity=type=="MeshEntity" || type=="SpriteBillboard";
    if (type=="MeshEntity") inspectAnimation(obj);
    if (entity || type=="Vector3Value" || type=="Sound") {
        const char* key=entity?"Path":type=="Sound"?"SoundGroup":"PointOrigin";
        auto read=[key](const Object& o){return o.properties.contains(key)?o.properties.at(key):"@0";};
        auto link=read(obj);
        bool same=all([&](const Object& o){return read(o)==link;});
        properties->reference(entity?"Movement":type=="Sound"?"Sound":"Data",key,same?QString::fromStdString(link):"@-1",doc);
    }
    const bool sameType=type==QString::fromStdString(obj.type);
    if (sameType) inspectVisuals(obj);
    if (!multiple && entities::isVolume(obj.type) && !obj.properties.contains("Part"))
        modelChoices(obj,"Part","Collision",false);
    const bool oriented=all([](const Object& o){return o.type=="CollisionBox" || o.type=="CollisionCylinder";});
    const bool volumes=all([](const Object& o){return entities::isVolume(o.type);});
    if (volumes) {
        const QStringList reactions={"Inherit","Deadly","Bounce","Form"};
        auto reaction=[](const Object& o){
            auto field=o.properties.find("Reaction");
            return field==o.properties.end()?QString("Inherit"):QString::fromStdString(field->second).remove('"');
        };
        auto first=reaction(obj);
        bool same=all([&](const Object& o){return reaction(o)==first;});
        properties->choice("Collision","Reaction",same?reactions.indexOf(first):-1,reactions);
    }
    if (entity || oriented || type=="UVAnimation") {
        auto optionalField=[&](const QString& group,const std::string& key,const std::string& fallback) {
            auto read=[&](const Object& o){return o.properties.contains(key)?o.properties.at(key):fallback;};
            auto value=read(obj);
            auto label=QString::fromStdString(key), text=QString::fromStdString(value);
            if (all([&](const Object& o){return read(o)==value;}))
                properties->field(group,label,text,true);
            else properties->mixed(group,label,text);
        };
        if (type=="UVAnimation") {
            optionalField("Animation","ImageTick","0");
            optionalField("Animation","ImageStep","1");
        } else if (oriented) optionalField("Transform","Orientation","0 0 0");
        else {
            optionalField("Collision","StaticGroup","false");
            if (type=="MeshEntity") {
                optionalField("Appearance","DisplayMesh","true");
                optionalField("Appearance","DoubleSided","false");
                optionalField("Appearance","ReceiveShadows","true");
                optionalField("Behavior","UseMapGroups","false");
            }
            optionalField("Pickup","Tongueable","false");
            if (obj.properties.contains("Path")) optionalField("Pickup","PauseOnGrab","true");
            optionalField("Pickup","Kind","\"\"");
        }
    }
    for (const auto& [name,value]:obj.properties) {
        if (volumes && name=="Reaction") continue;
        if (oriented && name=="Orientation") continue;
        if (entity && name=="Path") continue;
        if (type=="Vector3Value" && name=="PointOrigin") continue;
        if (type=="Sound" && name=="SoundGroup") continue;
        if (entity && name=="PauseOnGrab" && obj.properties.contains("Path")) continue;
        if (sameType && visualField(obj.type,name)) continue;
        if (type=="UVAnimation" && (name=="ImageTick" || name=="ImageStep")) continue;
        if (type=="MeshEntity" && (name=="Model" || name=="DisplayMesh" || name=="DoubleSided" ||
                                   name=="ReceiveShadows" || name=="UseMapGroups" || animationField(name))) continue;
        if (entity && (name=="StaticGroup" || name=="Tongueable" || name=="Kind")) continue;
        if (name=="Id" || name=="SourceId") continue;
        if (name=="Slot" && type=="MeshEntity" && !CheckpointSlots::checkpoint(obj)) continue;
        if (!all([&](const Object& o){return o.properties.count(name);})) continue;
        const bool mixed=differs(name);
        if (type=="Script" && name!="Enabled") continue;
        if (name=="TextXAlignment") {
            const QStringList choices={"Left","Center","Right"};
            auto alignment=QString::fromStdString(value);
            properties->choice("Appearance","TextXAlignment",mixed?-1:choices.indexOf(alignment.mid(1,alignment.size()-2)),choices);
            continue;
        }
        QString category="Data";
        if (name=="Position" || name=="Distance" || name=="Pitch" || name=="Yaw" || name=="Roll") category="Transform";
        if (name=="Tint" || name=="Visible" || name=="Glow" || name=="Image" || name=="Scale" ||
            name=="Ambient" || name=="OverrideAmbient" || name=="ClearColor" || name=="Brightness") category="Appearance";
        if (obj.type=="Darkness" || name=="Enabled" || name=="Kind" || name=="Tongueable" ||
            name=="ResetOnDeath" || name=="ResetOnCheckpoint" || name=="ResetOnRespawn") category="Behavior";
        if (name=="Model" || name=="Animation" || name=="Color" || name=="EndColor" ||
            name=="Opacity" || name=="BlendMode" || name=="Text") category="Appearance";
        if (name=="BoundsOrigin" || name=="BoundsSize" || name=="Collision" || name=="RadiusSquared" ||
            name=="SoftLanding" || name=="DeathAnimation" || name=="Flatten") category="Collision";
        if (name=="AngularStep" || name=="CenterSpeed" || name=="StruggleDistance" ||
            name=="NoEntityAngle" || name=="NoRotationSnapping" || name=="NoCenterX" || name=="NoCenterZ" ||
            name=="Segment" || name=="RunnerActive" || name=="Repeat" || name=="OneShot" || name=="Backwards" ||
            name=="Path" || name=="PathOffset" || name=="Speed" || name=="AlignToPath" ||
            name=="ProjectOnLand" || name=="LocalAlign") category="Movement";
        if (name=="Size" || name=="Scale" || name=="WorldSize") category="Transform";
        if (type=="MeshEntity" && (name=="BasisX" || name=="BasisY" || name=="BasisZ")) category="Transform";
        if (name=="Playing" || name=="Looped" || name=="Animation" || name=="ImageTick" ||
            name=="InterpolateAnimation") category="Animation";
        if (obj.type=="Sound" && name!="Enabled" && name!="Position") category="Sound";
        if (obj.type=="CollisionPoint" || entities::isVolume(obj.type)) category="Collision";
        if (obj.type=="UVAnimation" && name!="Enabled") category="Animation";
        if (obj.type=="ShadowFrame" || name=="HalfWidth" || name=="DepthOffset") category="Appearance";
        if (name=="RestFrame" || name=="TakeoffFrame" || name=="RiseFrame" || name=="PeakFrame")
            category="Animation";
        if (obj.type.ends_with("Segment")) {
            category="Path";
            if (name.starts_with("Threshold") || name.starts_with("Smoothing"))
                category="Interval "+QString::fromStdString(name.substr(name.size()-1));
            if (name=="Cubic" || name=="Quadratic" || name=="Linear" || name=="Constant")
                category="Spline";
        }
        if (name=="Minimum" || name=="Maximum") category="Bounds";
        if (name=="Flags" || name=="Direction" || name=="Heading" || name=="PreviewOrigin" ||
            name=="OpeningCamera" || name=="SweepTicks") category="Camera";
        if (name=="GatherTarget" || name=="ScatterStep") category="Movement";
        if (name=="GatherTicks" || name=="ScatterTicks" || name=="StartTicks" ||
            name=="RespawnTicks" || name=="CountFrom" || name=="InitialDelay") category="Timing";
        if (obj.type=="GridStack" || obj.type=="GridSquare" || obj.type=="FormSquare" || name=="FollowGround") category="Collision";
        if (type=="FileNameValue" && name=="Value") {
            auto path=mixed?QString():QString::fromStdString(value.substr(1,value.size()-2));
            if (obj.name=="NextLevel" || obj.name=="RevisitLevel" || obj.name=="CreditsLevel" || obj.name=="OutroLevel")
                properties->level("Value",path,linkedLevels());
            else properties->fileField("Value",path);
            continue;
        }
        if (type=="StringValue" && name=="Value" && obj.name.ends_with("Action") &&
            actionChoices(*properties,*viewport,doc,selection,category,mixed)) continue;
        if ((name=="Collision" || name=="Axis" || !multiple) && modelChoices(obj,name,category,mixed)) continue;
        if (entity && name=="Segment" && obj.properties.count("Path") && obj.properties.at("Path").starts_with("@")) {
            if (!all([](const Object& o){return o.properties.count("Path");}) || differs("Path")) continue;
            int path=QString::fromStdString(obj.properties.at("Path")).mid(1).toInt();
            QStringList choices;
            for (const auto& child:doc.objects) {
                if (child.parent!=path || !child.type.ends_with("Segment")) continue;
                auto label=QString::fromStdString(child.name);
                auto unique=label;
                for (int i=2;choices.contains(unique);++i) unique=label+tr(" (%1)").arg(i);
                choices.append(unique);
            }
            properties->numericChoice(category,"Segment",mixed?-1:QString::fromStdString(value).toInt(),choices);
        } else if ((type=="CameraZone" && name=="Direction") || (type=="Camera" && name=="Heading")) {
            QStringList choices={tr("North"),tr("East"),tr("South"),tr("West")};
            int first=name=="Direction"?-1:0;
            if (first<0) choices.prepend(tr("Free"));
            int index=mixed?-1:QString::fromStdString(value).toInt()-first;
            properties->numericChoice(category,QString::fromStdString(name),index,choices,first);
        } else if (!value.empty() && value.front()=='@')
            properties->reference(category,QString::fromStdString(name),mixed?"@-1":QString::fromStdString(value),doc);
        else if (mixed) properties->mixed(category,QString::fromStdString(name),QString::fromStdString(value));
        else
            properties->field(category,QString::fromStdString(name),QString::fromStdString(value),true);
    }
    if (type=="GridSquare" || type=="FormSquare" || type=="CameraZone") inspectFlags();
    properties->finish();
}

// Validate the whole change together, including constraints between siblings.
bool Studio::editProperty(QString name,QString text) {
    if (selection.empty()) return false;
    const auto key=name.toStdString();
    const auto value=key=="Name"?text.trimmed().toStdString():decimal::property(text.trimmed().toStdString());
    if (value.empty() || (key=="Name" && selection.size()>1)) return false;
    std::vector<Object> before;
    bool rebind=value!=text.trimmed().toStdString() || (key=="Value" &&
        doc.objects.at(selected).type=="FileNameValue");
    const auto& type=doc.objects[selected].type;
    const auto bit=flagMask(type,name);
    std::optional<CheckpointSlots> checkpointSlots;
    if (key=="Collision" && value=="\"Checkpoint\"") checkpointSlots.emplace(doc);
    try {
        for (auto index:selection) {
            auto& obj=doc.objects.at(index);
            before.push_back(obj);
            if (obj.type=="SoundGroup" && (key=="FirstVoice" || key=="LastVoice")) {
                auto& edge=obj.properties.at(key);
                // The dedicated music channel is a range of one. Allow a
                // transition in either direction with a single property edit.
                if (value=="24" || edge=="24") {
                    obj.properties.at(key=="FirstVoice"?"LastVoice":"FirstVoice")=value;
                    rebind=true;
                }
                edge=value;
                continue;
            }
            if ((obj.type=="Vector3Value" && key=="PointOrigin") || (obj.type=="Sound" && key=="SoundGroup")) {
                if (value=="@0") obj.properties.erase(key);
                else obj.properties[key]=value;
                continue;
            }
            if (bit) {
                auto& flags=obj.properties.at("Flags");
                auto current=std::stoul(flags);
                flags=std::to_string(value=="true"?current|bit:current&~bit);
                continue;
            }
            if (key=="Path" && (obj.type=="MeshEntity" || obj.type=="SpriteBillboard")) {
                viewport->setRoute(obj,index,value);
                rebind=true;
                continue;
            }
            if (obj.type=="MeshEntity" && key=="Model") {
                changeModel(obj,value);
                continue;
            }
            if (obj.type=="MeshEntity" && animationField(key)) {
                if (key=="AnimationPeriod") rebind=true;
                if (key=="Animation" && obj.properties[key]!=value) {
                    obj.properties.erase("AnimationTick");
                    rebind=true;
                }
                obj.properties[key]=value;
                continue;
            }
            bool guiImage=obj.type=="ImageLabel" || obj.type=="ImageButton";
            if ((guiImage || obj.type=="SpriteBillboard") && (key=="ImageTick" || key=="ImageStep")) {
                auto& fields=obj.properties;
                if (!fields.contains("ImageStep")) {
                    bool automatic=!fields.contains("ImageTick") || fields.at("ImageTick").starts_with('-');
                    fields["ImageStep"]=automatic?"1":"0";
                    if (automatic) fields["ImageTick"]="0";
                }
                fields[key]=value;
                continue;
            }
            if ((entities::isVolume(obj.type) && (key=="Orientation" || key=="Part" || key=="Reaction")) ||
                (obj.type=="MeshEntity" && (key=="DisplayMesh" || key=="DoubleSided" ||
                                             key=="ReceiveShadows" || key=="UseMapGroups")) ||
                (obj.type=="UVAnimation" && (key=="ImageTick" || key=="ImageStep")) ||
                visualField(obj.type,key) ||
                ((obj.type=="MeshEntity" || obj.type=="SpriteBillboard") &&
                 (key=="StaticGroup" || key=="Tongueable" || key=="Kind" || key=="PauseOnGrab"))) {
                obj.properties[key]=value;
                continue;
            }
            auto& field=key=="Name"?obj.name:obj.properties.at(key);
            if (key=="Part" && obj.type=="CollisionPoint" && value!=field) {
                obj.properties["Vertex"]="0";
                rebind=true;
            }
            if (checkpointSlots && obj.type=="MeshEntity" && field!=value) {
                checkpointSlots->assign(obj);
                rebind=true;
            }
            if (key=="Collision" && CheckpointSlots::checkpoint(obj)) rebind=true;
            if (obj.type=="StringValue" && obj.name.ends_with("Action") && key=="Value") rebind=true;
            field=value;
            if (obj.type=="MeshEntity" && key=="Collision" && value=="\"Platform\"") {
                for (auto flag:{"NoCenterX","NoCenterZ","NoRotationSnapping","NoEntityAngle","SoftLanding"})
                    obj.properties.try_emplace(flag,"false");
                rebind=true;
            }
        }
        for (int index:selection) {
            const auto& object=doc.objects[index];
            validateCamera(object);
            if (key=="Slot" && CheckpointSlots::checkpoint(object)) CheckpointSlots::validate(doc,object);
            if (object.type=="Vector3Value" && key=="PointOrigin" && value!="@0" &&
                entities::worldOffsets(doc,object).empty())
                throw std::runtime_error("Choose a position, a folder with positioned children, or a reference leading to one.");
        }
        viewport->refresh(doc);
        viewport->selectRoute(doc,selection.size()==1?selected:-1);
        viewport->selectObjects(doc,selection);
        viewport->selectSurfaces(doc,selection);
        if (editingCamera>=0) syncCamera();
    } catch (const std::exception& ex) {
        for (size_t i=0;i<before.size();++i) doc.objects[selection[i]]=std::move(before[i]);
        statusBar()->showMessage(QString::fromUtf8(ex.what()));
        return false;
    }
    if (rebind || bit || key=="Flags" || key=="Model" || selection.size()>1) QTimer::singleShot(0,this,[this]{
        if (!viewport->hasSelection()) inspectProperties();
    });
    if (key=="Name") {
        auto label=QString::fromStdString(value);
        explorer->selectedItems().front()->setText(0,label);
        properties->setSelection(QString::fromStdString(doc.objects[selected].type),label);
        for (int i=0;i<tabs->count();i++)
            if (tabs->widget(i)->property("index").isValid() && tabs->widget(i)->property("index").toInt()==selected)
                tabs->setTabText(i,label);
    }
    rememberProperties(selection,std::move(before));
    if (editingCamera<0) statusBar()->showMessage("Ready");
    return true;
}
