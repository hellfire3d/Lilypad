#include "decimal.h"
#include "studio.h"
#include "content_paths.h"
#include "viewport.h"
#include "inspector.h"
#include "value_objects.h"
#include <QCoreApplication>
#include <QFileDialog>
#include <QMessageBox>
#include <QStatusBar>
#include <algorithm>

namespace {
bool control(const std::string& type) {
    return type=="Frame" || type=="TextLabel" || type=="TextButton" ||
           type=="ImageLabel" || type=="ImageButton";
}
}

void Studio::insertObject(const std::string& requested) {
    bool spatial=requested=="SpatialSound";
    std::string type=spatial?"Sound":requested;
    properties->commitEdit();
    leaveCamera();
    int next=1,workspace=0,root=0,screen=0;
    std::string position="0 0 0";
    for (const auto& node:doc.objects) {
        next=std::max(next,node.id+1);
        if (node.type=="Workspace") workspace=node.id;
        if (node.type=="StarterGui") root=node.id;
        if (node.type=="ScreenGui" && !screen) screen=node.id;
        if (node.type=="Camera" && node.parent==workspace) position=node.properties.at("Position");
    }
    if (type=="CameraZone") {insertZone(workspace,next); return;}
    if (type=="Path" || type.ends_with("Segment")) {insertPath(type,workspace,next); return;}
    Object obj;
    obj.type=obj.name=type;
    obj.parent=workspace;
    auto& fields=obj.properties;
    if (type=="MeshEntity" || type=="SpriteBillboard" || type=="ImageLabel" || type=="ImageButton" || type=="Sound") {
        bool mesh=type=="MeshEntity",sound=type=="Sound";
        auto folder=mesh?"/models":sound?"/sounds":"/vram";
        QDir dir(projectDirectory(file)+folder);
        if (file.isEmpty() || !dir.exists()) {
            QMessageBox::information(this,"Insert",tr("Save the scene beside a %1 directory first.").arg(folder+1));
            return;
        }
        auto chosen=mesh?viewport->chooseModel():QFileDialog::getOpenFileName(this,sound?"Sound":"Image",dir.path(),
                             sound?"16-bit WAV (*.wav)":"Materials (*.png *.anim)");
        if (chosen.isEmpty()) return;
        auto relative=mesh?chosen:dir.relativeFilePath(chosen);
        if (relative.startsWith("../") || QDir::isAbsolutePath(relative)) {
            QMessageBox::warning(this,"Insert","Choose a file inside the scene's asset directory.");
            return;
        }
        fields[mesh?"Model":sound?"File":"Image"]='"'+relative.toStdString()+'"';
    }
    const auto original=doc.objects.size();
    if (auto initial=values::initial(type); initial || type=="Folder" || type=="SoundGroup") {
        if (initial) fields["Value"]=initial;
        if (type=="SoundGroup") {
            fields["FirstVoice"]="0";
            fields["LastVoice"]="23";
            if (selected>=0 && doc.objects.at(selected).type=="Folder") obj.parent=doc.objects.at(selected).id;
        } else if (selected>=0) obj.parent=doc.objects.at(selected).id;
        auto taken=[&](const Object& node) {
            return (node.parent==obj.parent && node.name==obj.name) ||
                   (node.id==obj.parent && node.properties.contains(obj.name));
        };
        for (int n=2;std::any_of(doc.objects.begin(),doc.objects.end(),taken);++n)
            obj.name=type+std::to_string(n);
    } else if (type=="Camera" || type=="CameraRegion") {
        try {
            if (!prepareCameraChild(obj)) return;
            validateCamera(obj);
        } catch (const std::exception& ex) {
            statusBar()->showMessage(QString::fromUtf8(ex.what()));
            return;
        }
    } else if (type=="Sound") {
        if (selected>=0 && doc.objects.at(selected).type=="SoundGroup")
            fields["SoundGroup"]="@"+std::to_string(doc.objects.at(selected).id);
        fields["Looped"]="false";
        fields["LoopStart"]="0";
        fields["Enabled"]="true";
        fields["Volume"]="1";
        fields["Pitch"]="0";
        fields["PitchMod"]="0";
        if (spatial) {
            fields["Position"]=position;
            fields["MinRadius"]="256";
            fields["MaxRadius"]="768";
            fields["Looped"]="true";
        }
        if (selected>=0) {
            const auto& parent=doc.objects[selected];
            if (parent.type=="Script" || parent.type=="MeshEntity" ||
                parent.type=="SpriteBillboard" || parent.type=="Folder") obj.parent=parent.id;
        }
    } else if (type=="WaterMotion") {
        auto geometry=std::find_if(doc.objects.begin(),doc.objects.end(),
            [](const Object& o){return o.type=="LevelGeometry";});
        if (geometry==doc.objects.end()) {
            statusBar()->showMessage("This scene has no Level Geometry.");
            return;
        }
        obj.parent=geometry->id;
        obj.type="Script";
        auto existing=std::find_if(doc.objects.begin(),doc.objects.end(),[&](const Object& item) {
            return item.parent==obj.parent && item.type=="Script" && item.name==obj.name;
        });
        if (existing!=doc.objects.end()) {
            rebuildTree(int(existing-doc.objects.begin()));
            statusBar()->showMessage("WaterMotion is already attached to Level Geometry.");
            return;
        }
        try {
            auto examples=fs::path(QCoreApplication::applicationDirPath().toStdWString())/"examples";
            obj.script=readFile(examples/"WaterMotion.lua");
        } catch (const std::exception& ex) {
            statusBar()->showMessage(QString::fromUtf8(ex.what()));
            return;
        }
        fields={{"Enabled","true"},{"AutoHeight","true"},{"SurfaceHeight","1000"},
                {"Tolerance","50"},{"StepTicks","2"},{"Phase","0"},{"Strength","1"}};
        const auto& mesh=viewport->mesh();
        for (const auto& face:mesh.faces) {
            if (face.kind=="FT4" && (face.flags&2)) {
                fields["SurfaceHeight"]=decimal::number(mesh.vertices.at(face.corners[0].vertex).y);
                break;
            }
        }
    } else if (type=="UVAnimation") {
        for (const auto& node:doc.objects) if (node.type=="LevelGeometry") obj.parent=node.id;
        fields={{"DeltaU","0"},{"DeltaV","0"},{"OffsetU","0"},{"OffsetV","0"},
                {"Tick","0"},{"Duration","1"},{"Enabled","true"},{"ImageTick","0"},{"ImageStep","1"}};
    } else if (type=="CollisionPoint" || entities::isVolume(type) || type=="FormSquare") {
        if (!prepareContact(obj)) return;
    } else if (type=="ScreenGui" || control(type)) {
        if (!root) {
            root=next++;
            doc.objects.push_back({root,0,"StarterGui","StarterGui",{},{}});
        }
        obj.parent=root;
        if (control(type)) {
            if (!screen) {
                screen=next++;
                doc.objects.push_back({screen,root,"ScreenGui","ScreenGui",{{"Enabled","true"}},{}});
            }
            obj.parent=screen;
            if (selected>=0) {
                const auto& parent=doc.objects[selected];
                if (parent.type=="ScreenGui" || control(parent.type)) obj.parent=parent.id;
            }
            bool text=type=="TextLabel" || type=="TextButton";
            fields["Visible"]="true";
            fields["Position"]="0 0 0 0";
            fields["Size"]=text?"0 64 0 8":"0 16 0 16";
            fields["AnchorPoint"]="0 0";
            fields["Color"]="255 255 255";
            fields["Opacity"]="1";
            if (type=="ImageLabel" || type=="ImageButton") {
                fields["ImageTick"]="0";
                fields["ImageStep"]="1";
            }
            if (type=="Frame") fields["FillViewport"]="false";
            fields["BlendMode"]="\"Normal\"";
            if (text) {
                fields["Text"]="\"Text\"";
                fields["Image"]=QFileInfo::exists(projectDirectory(file)+"/vram/fixe/img480.png")
                                ?"\"fixe/img480.png\"":"\"\"";
                fields["TextXAlignment"]="\"Left\"";
            }
            if (type=="TextButton" || type=="ImageButton") fields["Key"]="\"Return\"";
        } else fields["Enabled"]="true";
    } else if (type=="Script") {
        fields["Enabled"]="true";
        if (selected>=0) {
            const auto& p=doc.objects[selected];
            if (entities::isVolume(p.type)) {
                obj.parent=p.id;
                obj.script="script.Parent.Touched:connect(function(player, point, contact)\n    \nend)";
            } else if (p.type=="MeshEntity" || p.type=="SpriteBillboard" || p.type=="Folder" || p.type=="UVAnimation" ||
                p.type=="LevelGeometry" || p.type=="CameraZone" ||
                (p.type=="Camera" && p.properties.count("Heading"))) obj.parent=p.id;
        }
    } else {
        fields["Position"]=position;
        if (selected>=0 && doc.objects[selected].type=="Folder")
            obj.parent=doc.objects[selected].id;
        fields["Scale"]="1";
        fields["Visible"]="true";
        if (type=="MeshEntity") {
            fields["Yaw"]="0";
            fields["Pitch"]="0";
            fields["Roll"]="0";
            fields["Animation"]="\"\"";
            fields["InterpolateAnimation"]="false";
            fields["Tint"]="128 128 128";
            fields["OverrideAmbient"]="false";
            fields["Ambient"]="128 128 128";
            fields["ResetOnDeath"]="false";
            fields["ResetOnCheckpoint"]="false";
            fields["Playing"]="true";
            fields["Looped"]="true";
            fields["Collision"]="\"None\"";
            fields["BoundsOrigin"]="0 0 0";
            fields["BoundsSize"]="0 0 0";
        } else {
            fields["Tint"]="128 128 128";
            fields["ImageStep"]="1";
            fields["ImageTick"]="0";
            fields["Glow"]="\"\"";
            fields["GlowScale"]="1";
            fields["Kind"]="\"\"";
            fields["Tongueable"]="false";
        }
    }
    obj.id=next;
    std::vector<Object> settings;
    if (type=="WaterMotion") {
        for (auto& [key,value]:fields) {
            if (key=="Enabled") continue;
            Object child;
            child.parent=obj.id;
            child.id=++next;
            child.type=key=="AutoHeight"?"BoolValue":(key=="Strength" || key=="SurfaceHeight")?"NumberValue":"IntValue";
            child.name=key;
            child.properties["Value"]=value;
            settings.push_back(std::move(child));
        }
        fields={{"Enabled","true"}};
    }
    doc.objects.push_back(std::move(obj));
    doc.objects.insert(doc.objects.end(),settings.begin(),settings.end());
    try { viewport->refresh(doc); }
    catch (const std::exception& ex) {
        doc.objects.resize(original);
        statusBar()->showMessage(QString::fromUtf8(ex.what()));
        return;
    }
    rememberInsertion(original);
    rebuildTree(int(original));
    if (type=="Script") editScript(int(doc.objects.size()-1));
}
