#include "scripting_api.h"
#include "script_help.h"
#include "value_objects.h"
#include <QRegularExpression>

namespace api {
namespace {
QString text(const std::string& s) { return QString::fromStdString(s); }
void method(Members& m,QString signature,QString description={}) {
    m[signature.section('(',0,0)]={Function,signature,description};
}
void event(Members& m,QString name,QString args) {
    m[name]={Event,name+":connect(function("+args+") ... end)",
             "Returns a connection. Call connection:disconnect() to stop listening."};
}
void field(Members& m,QString name,QString type,QString description={}) {
    m[name]={Property,type+" "+name,description};
}
QString fieldType(const std::string& v) {
    if (v.starts_with('"')) return "string";
    if (v.starts_with('@')) return "Instance";
    if (v=="true" || v=="false") return "boolean";
    switch (text(v).simplified().count(' ')) {
    case 1: return "Vector2";
    case 2: return "Vector3";
    case 3: return "UDim2";
    default: return "number";
    }
}
void inspect(Members& m,Classes& tables,const Document& doc,const QString& owner,
             const std::map<std::string,Scene::Member>& fields) {
    for (auto& [key,member]:fields) {
        auto name=text(key);
        if (!member.fields.empty()) {
            auto group=owner+"."+name;
            Members nested;
            inspect(nested,tables,doc,group,member.fields);
            tables.insert(group,nested);
            field(m,name,"table","Double-click to browse "+group+".");
            m[name].group=group;
        } else if (member.type=="function" && (member.script || !m.contains(name))) {
            QStringList parameters;
            for (const auto& parameter:member.parameters) parameters<<text(parameter);
            auto signature=name+"("+parameters.join(", ")+")";
            m[name]={Function,signature,"Function on this instance in the current Lua session."};
            if (!member.script) continue;
            for (int i=0;i<int(doc.objects.size());++i) {
                const auto& script=doc.objects[i];
                if (script.id!=member.script || script.type!="Script") continue;
                auto& item=m[name];
                item.source=i;
                item.line=member.line;
                item.description=scriptHelp(text(script.script).split('\n'),member.line)+
                    "Defined in "+text(script.name)+" on line "+QString::number(member.line)+
                    ". Double-click to jump to the definition. Call with "+
                    (member.method?"a colon (:)":"a dot (.)")+".";
                break;
            }
        } else if (!m.contains(name)) {
            if (member.type=="signal") event(m,name,"...");
            else field(m,name,text(member.type),"Present on this instance in the current Lua session.");
        }
    }
}
void motion(Members& m) {
    for (auto s:{"Teleport(position)","BeginPathPose()","ResetMotion()","WorldVector(vector)",
                 "LocalVector(vector)","SetAxes(x, y, z)","FaceSurface(forward, up)"}) method(m,s);
    event(m,"Landed","player, square");
    event(m,"Reset","reason");
}
void builtins(Classes& classes) {
    auto& root=classes["game"];
    for (auto s:{"CreateSignal()","SaveProgress(changes)","LoadLevel(file, values)","DrawQuad(quad)",
                 "IsKeyDown(name)","WorldToScreen(position)","GetColliders()",
                 "Contact(item, point, actor)","FormAt(point, carrier, forbidden, acceptsGoal, actor)",
                 "StackAt(x, z)","GridInfoAt(x, z)","HeightAt(point)","GroundAt(x, z, y, up)",
                 "RotateY(vector, yaw)","ContactAt(point)","PointOn(item, x, z)","Bezier(a, b, c, d, up)"})
        method(root,s);
    for (auto e:{"Tick","PostSimulation","SoundUpdate"}) event(root,e,"tick");
    event(root,"KeyPressed","name");
    event(root,"Loaded","");
    event(root,"Landed","player, support, goal, square");
    event(root,"Jumped","player, high, points");
    event(root,"Respawned","player, reason");
    event(root,"PickupEaten","item, mouth");
    event(root,"Died","player, reason, cause");
    root["Died"].description+=" In the Frogger rules, a deadly form square passes its MeshEntity as cause. Other deaths may pass a string or nil.";
    auto& mesh=classes["MeshEntity"];
    motion(mesh);
    method(mesh,"Play(action, looped, tick)","Start a named model animation. The initial tick defaults to zero.");
    method(mesh,"GetAnimations()","Returns a sorted array of clip names on the current model. Pass a name to Play or GetAnimationLength.");
    method(mesh,"GetPartNames()","Returns a sorted array of named model parts for GetPartFrame and GetVertexPosition.");
    field(mesh,"Animation","string","Current clip name. Call Play to switch clips and reset playback.");
    field(mesh,"AnimationTick","number","Current pose index, starting at zero. Looped animations can advance past the clip length.");
    field(mesh,"AnimationPeriod","number","Simulation ticks per pose. Use 2 for half speed. Whole numbers from 0 to 65535 are accepted. Both 0 and 1 advance every tick.");
    field(mesh,"AnimationPhase","number","Elapsed ticks on this pose. Play and ResetMotion reset the counter to zero.");
    field(mesh,"Playing","boolean","Set to false to pause on the current pose. Set to true to resume.");
    field(mesh,"Looped","boolean","When false, playback stops on the final pose and fires AnimationEnded.");
    method(mesh,"GetAnimationLength(action)","Returns the pose count before applying AnimationPeriod. Omit action for the current clip.");
    method(mesh,"GetAnimationDuration(action)","Returns the full clip length in simulation ticks at the current AnimationPeriod.");
    method(mesh,"GetFaces(action, tick)");
    method(mesh,"GetPartFrame(part)");
    method(mesh,"GetVertexPosition(part, vertex)");
    method(mesh,"FormSquareAt(point)");
    field(mesh,"InterpolateAnimation","boolean","Blend poses between ticks when Rendering → Model Interpolation is Per Mesh. Does not change collision timing.");
    field(mesh,"DoubleSided","boolean","Draw both sides of this mesh in Play. Studio always shows both sides while editing.");
    field(mesh,"ReceiveShadows","boolean","Receive directional shadows on this mesh. Defaults to true.");
    field(mesh,"UseMapGroups","boolean","LiveEntities registers this mesh at level load. A TrackMesh script takes precedence.");
    for (auto key:{"BasisX","BasisY","BasisZ"})
        field(mesh,key,"Vector3","Optional column of the initial orientation matrix. 4096 represents one unit. Pitch, yaw and roll rotate within this basis.");
    field(mesh,"ImageTick","number","Current position in this mesh's .anim materials. Independent of the model pose.");
    field(mesh,"ImageStep","number","Material ticks per simulation step. Set to 0 to pause, 0.5 for half speed or -1 to reverse.");
    event(mesh,"AnimationEnded","action");
    event(mesh,"Touched","player, point, box, contact, square");
    auto& sprite=classes["SpriteBillboard"];
    field(sprite,"Position","Vector3","World position of the center of this camera-facing image.");
    field(sprite,"Visible","boolean","Set false to hide the sprite without destroying it.");
    field(sprite,"Scale","number","Image size multiplier. Defaults to 1.");
    field(sprite,"DepthOffset","number","Optional ordering-table offset for particles. Leave unset for pickup projection.");
    field(sprite,"Image","string","PNG or .anim path relative to vram.");
    field(sprite,"ImageTint","Vector3","Image color multiplier. 128 128 128 preserves the texture.");
    field(sprite,"ImageTick","number","Current position in the .anim timeline. Set this to seek.");
    field(sprite,"ImageStep","number","Ticks advanced before Tick. Set to 0 for manual animation, 0.5 for half speed or -1 to reverse.");
    field(sprite,"Glow","string","Optional PNG or .anim behind the image. Shares the image clock.");
    field(sprite,"Tint","Vector3","Glow color multiplier. ImageTint controls the foreground.");
    field(sprite,"GlowScale","number","Glow size multiplier. Zero hides the glow. Imported pickups animate this in PickupGlow.");
    field(sprite,"WorldSize","boolean","Use the 3D sprite dimensions for the foreground instead of pickup particle scaling.");
    for (auto key:{"BlendMode","GlowBlendMode"})
        field(sprite,key,"string","Opaque, Average, Add, Subtract or QuarterAdd. Imported mixed textures retain their opaque texels.");
    for (auto c:{"CollisionBox","CollisionCylinder","CollisionSphere"}) event(classes[c],"Touched","player, point, contact");
    auto& uv=classes["UVAnimation"];
    field(uv,"ImageTick","number","Position in the linked .anim files, in ticks. Set this to seek.");
    field(uv,"ImageStep","number","Ticks per simulation step. Use 0 to hold an image, 0.5 for half speed or -1 for reverse.");
    field(uv,"Enabled","boolean","Advances both the image and UV scroll when enabled.");
    field(uv,"Duration","number","Scroll cycle in ticks. Image timing comes from the material's .anim file.");
    field(uv,"Tick","number","Current tick within the scroll cycle.");
    for (auto axis:{"U","V"}) {
        field(uv,QString("Delta")+axis,"number","Signed texel step per simulation tick.");
        field(uv,QString("Offset")+axis,"number","Current offset in texels from the authored UVs.");
    }
    auto& sound=classes["Sound"];
    method(sound,"Play(offset, left, right, bend)","Play with optional semitone offset and channel gains. A loop restarts from the beginning.");
    method(sound,"Stop()","Release this sound's voices and remove it from the moving sound list.");
    method(sound,"PlayAt(listener, position, pitch)","Play a spatial cue. Returns true within MaxRadius.");
    method(sound,"Follow(listener, position, pitch)","Call each SoundUpdate to track the listener. Returns true within MaxRadius. A loop keeps its priority when it leaves hearing range.");
    method(sound,"SetPitchBend(semitones)","Change the pitch of an active loop without restarting it.");
    field(sound,"SoundGroup","SoundGroup","Optional voice allocation. Unassigned sounds use channels 0 through 23.");
    auto& voices=classes["SoundGroup"];
    field(voices,"FirstVoice","number","First channel to try. The effect pool spans 0 through 23. Channel 24 is available separately for music.");
    field(voices,"LastVoice","number","Last channel to try, inclusive. A full effect group cannot take a voice outside its range. Channel 24 alone replaces the current music stream.");
    for (auto s:{"GetLayerVertices(layer, kind)","GetVertex(index)","GetFace(index)","SetVertexOffset(index, offset)"})
        method(classes["LevelGeometry"],s,"Available during play. Geometry indices start at zero.");
    field(classes["ScreenGui"],"ReferenceSize","Vector2","0, 0 uses pixels. A positive reference size scales offsets and glyphs uniformly to fit the viewport.");
    for (auto c:{"ScreenGui","Frame","TextButton","ImageButton","TextLabel","ImageLabel"}) {
        auto& control=classes[c];
        field(control,"AbsolutePosition","Vector2","Top left in viewport pixels. Read-only.");
        field(control,"AbsoluteSize","Vector2","Width and height in viewport pixels. Read-only.");
        field(control,"PixelScale","number","Viewport pixels per offset unit. Read-only.");
        if (QString(c)=="ScreenGui") continue;
        method(control,"Clone(parent)","Copy this control and its children into a ScreenGui or another control.");
        field(control,"BlendMode","string","Normal, Average, Add, Subtract or QuarterAdd. Mixed textures keep their solid pixels.");
        field(control,"Opacity","number","0 hides this control and 1 applies its full blend. Children keep their own opacity.");
        field(control,"Color","Vector3","RGB from 0 to 255. White leaves the source image unchanged.");
        field(control,"Position","UDim2","Locate AnchorPoint using a fraction of each parent axis plus an offset.");
        field(control,"Size","UDim2","Width and height as a fraction of the parent plus offsets.");
        field(control,"AnchorPoint","Vector2","Point on this control placed at Position. Use 0.5, 0.5 for the center.");
        field(control,"Visible","boolean","Set false to hide this control and all its children.");
    }
    for (auto c:{"ImageLabel","ImageButton"}) {
        field(classes[c],"Image","string","PNG or .anim path relative to vram.");
        field(classes[c],"ImageTick","number","Current tick in the image animation. Assign to seek.");
        field(classes[c],"ImageStep","number","Ticks before each game.Tick. Use 0 to hold, 0.5 for half speed or -1 to reverse. Without ImageStep, a missing or negative ImageTick follows scene time.");
    }
    field(classes["Frame"],"FillViewport","boolean","Extend this frame over the full viewport including widescreen margins.");
    for (auto c:{"TextLabel","TextButton"})
        field(classes[c],"TextXAlignment","string","Left, Center or Right within the control.");
    for (auto c:{"TextButton","ImageButton"}) event(classes[c],"Activated","");
    for (auto t:values::types) {
        auto& m=classes[t.name];
        auto type=QString(t.name).chopped(5);
        if (type=="FileName") type="String";
        QString example=t.initial;
        if (type=="Vector3") example="Vector3.new(1, 2, 3)";
        if (type=="Object") example="workspace.Camera";
        field(m,"Value",type,"Read or assign the stored value. Example: script.Setting.Value = "+example);
        event(m,"Changed","value");
        m["Changed"].description="Fires with the new value only when Value changes.";
    }
}

// Index explicit declarations in the level without running scripts in edit mode.
// Dynamic additions are discovered separately from the running Lua tables.
void declarations(Classes& classes,Members& focused,const Document& doc,const Object* focus) {
    static const QRegularExpression playerBinding(R"(^local\s+player(?:\s*,\s*\w+)*\s*=\s*game\.Players\.Player1\s*(?:,|--|$))");
    static const QRegularExpression func(R"(^function\s+(game|script|player):(\w+)(\([^)]*\)))");
    static const QRegularExpression signal(R"(^(game|script|player)\.(\w+)\s*=\s*game:CreateSignal\(\))");
    for (int index=0;index<int(doc.objects.size());++index) {
        const auto& obj=doc.objects[index];
        if (obj.type!="Script") continue;
        bool player=false;
        int number=0;
        const auto lines=text(obj.script).split('\n');
        for (const auto& line:lines) {
            ++number;
            if (line.startsWith("local ")) player|=playerBinding.match(line).hasMatch();
            if (!line.contains(':')) continue;
            auto match=func.match(line);
            bool callable=match.hasMatch();
            if (!callable) match=signal.match(line);
            if (!match.hasMatch()) continue;
            auto owner=match.captured(1),name=match.captured(2);
            if (owner=="player" && !player) continue;
            if (owner=="script" && &obj!=focus) continue;
            auto add=[&](Members& m) {
                if (callable) method(m,name+match.captured(3));
                else event(m,name,"...");
                auto& entry=m[name];
                entry.source=index;
                entry.line=number;
                entry.description=scriptHelp(lines,number)+"Declared by "+text(obj.name)+" on line "+QString::number(number)+
                    (obj.properties.contains("Enabled") && obj.properties.at("Enabled")=="false"?
                     " (disabled).":".")+" Double-click to jump to the declaration.";
            };
            if (owner=="script") add(focused);
            else if (owner=="game") add(classes["game"]);
            else {
                add(classes["Player"]);
                if (focus && focus->type=="Player" && focus->name=="Player1") add(focused);
            }
        }
    }
}
}

Classes catalog(const Document& doc,const Scene* scene,int selected) {
    Classes classes;
    builtins(classes);
    Members common;
    method(common,"FindFirstChild(name)","Returns the first matching child or nil.");
    method(common,"GetChildren()","Returns the direct children in tree order.");
    method(common,"GetDescendants()","Returns all descendants in depth-first order.");
    method(common,"Destroy()","Detaches this instance and its descendants.");
    field(common,"Name","string");
    field(common,"Parent","Instance");
    field(common,"ClassName","string");
    const auto* focus=selected>=0 && selected<int(doc.objects.size())?&doc.objects[selected]:nullptr;
    Members focused=focus?classes[text(focus->type)]:Members{};
    auto cameraHelp=[](Members& m){
        field(m,"ViewportSize","Vector2","Workspace.Camera viewport dimensions in pixels.");
        method(m,"WorldToViewportPoint(position)","Returns pixel X and Y, depth and a separate on-screen boolean. Returns nil outside the camera depth range.");
        method(m,"LookAt(eye, target)","Workspace.Camera only. Aim from eye toward target in world coordinates. Returns the right, down and forward axes with 4096 units per axis. Changing Position translates the shot. Setting a different Yaw, Pitch or Distance restores orbit control.");
    };
    cameraHelp(classes["Camera"]);
    if (focus && focus->type=="Camera" && !focus->properties.contains("Heading")) cameraHelp(focused);
    if (focus && focus->type=="Camera" && focus->properties.contains("Heading")) {
        field(focused,"Heading","number","Quarter turns from north. Zones select a shot by heading. Spawn shots can share a heading.");
        field(focused,"Position","Vector3","Eye offset before rotation. In an absolute Y zone, Y is a world height.");
        field(focused,"Pitch","number","Degrees from horizontal. Positive angles look down.");
        field(focused,"Yaw","number","Degrees about Y before heading rotation. Zero faces positive Z.");
        field(focused,"Distance","number","Distance from eye to target in map units. Zero marks an unused shot.");
    }
    for (auto type:{"LineSegment","ArcSegment","SplineSegment","MeshEntity","SpriteBillboard"})
        describePath(classes[type],type);
    for (const auto& o:doc.objects) {
        auto& m=classes[text(o.type)];
        if (o.type=="Script") {field(m,"Enabled","boolean"); continue;}
        for (auto& [k,v]:o.properties) {
            if (k=="SourceId" || k=="Id" || m.contains(text(k))) continue;
            field(m,text(k),fieldType(v),"Authored property in this level. Optional fields can vary by instance.");
        }
    }
    declarations(classes,focused,doc,focus);
    Classes tables;
    if (scene) inspect(classes["game"],tables,doc,"game",scene->members(0));
    if (focus) {
        const auto& o=*focus;
        auto& m=focused;
        if (o.type=="Script") field(m,"Enabled","boolean");
        if (o.type=="SpriteBillboard" && o.properties.contains("Path")) motion(m);
        describePath(m,text(o.type),&o);
        auto link=[&](const QString& name,int target) {
            if (target<=0) return;
            auto& member=m[name];
            member.target=target;
            member.description=(member.description+" Double-click to select the saved object in Explorer.").trimmed();
        };
        if (o.parent>0) {
            m["Parent"]=common["Parent"];
            link("Parent",o.parent);
        }
        for (auto& [k,v]:o.properties) {
            if (k=="SourceId" || k=="Id" || (o.type=="Script" && k!="Enabled")) continue;
            auto name=text(k);
            if (!m.contains(name)) field(m,name,fieldType(v));
            m[name].description="Saved on "+text(o.name)+" in Properties. "+m[name].description;
            if (v.starts_with('@')) link(name,text(v).mid(1).toInt());
        }
        for (const auto& child:doc.objects) if (child.parent==o.id && !m.contains(text(child.name)) &&
                                               !common.contains(text(child.name))) {
            auto suffix=values::initial(child.type)?".Value":"";
            auto owner=o.type=="Script"?QString("script"):QString("object");
            auto name=text(child.name);
            static const QRegularExpression identifier(
                "^(?!(and|break|do|else|elseif|end|false|for|function|if|in|local|nil|not|or|repeat|return|then|true|until|while)$)"
                "[a-zA-Z_][a-zA-Z_0-9]*$");
            auto quoted=QString(name).replace("\\","\\\\").replace("\"","\\\"");
            auto access=identifier.match(name).hasMatch()?owner+"."+name:owner+"[\""+quoted+"\"]";
            auto summary="Read this child with "+access+suffix+".";
            if (values::initial(child.type) && child.properties.contains("Value") &&
                !child.properties.at("Value").starts_with('@'))
                summary+=" The saved value is "+text(child.properties.at("Value"))+".";
            field(m,name,text(child.type),summary);
            link(name,child.id);
        }
        if (scene) inspect(m,tables,doc,text(o.name),scene->members(o.id));
        classes[text(o.type)+" — "+text(o.name)]=m;
    }
    for (auto it=classes.begin();it!=classes.end();++it) {
        for (auto i=common.begin();i!=common.end();++i)
            if (!it->contains(i.key()) && (it.key()!="game" || (i.key()!="ClassName" && i.key()!="Parent")))
                it->insert(i.key(),i.value());
    }
    classes.insert(tables);
    method(classes["Vector2"],"new(x, y)","Create a 2D vector. Vector2.zero and Vector2.one are also available.");
    method(classes["UDim"],"new(scale, offset)","Fraction of the parent axis plus an integer offset.");
    method(classes["UDim2"],"new(xScale, xOffset, yScale, yOffset)","Also accepts two UDim values or no arguments.");
    method(classes["UDim2"],"fromScale(x, y)","Use parent fractions only.");
    method(classes["UDim2"],"fromOffset(x, y)","Use offsets only.");
    for (auto k:{"Scale","Offset"}) field(classes["UDim"],k,"number");
    for (auto k:{"X","Y","Width","Height"}) field(classes["UDim2"],k,"UDim");
    for (auto k:{"X","Y"}) field(classes["Vector2"],k,"number");
    for (auto t:{"Vector2","UDim2"}) method(classes[t],"Lerp(goal, alpha)","Interpolate toward goal using a fraction from 0 to 1.");
    method(classes["Instance"],"new(className, parent)",
           "Create a SpriteBillboard with Instance.new(\"SpriteBillboard\"). Parent is optional. "
           "Set Parent to workspace or a descendant to display it. Call Destroy() to remove it.");
    for (auto s:{"new(x, y, z)","lengthInt(vector)","normal4096(vector)","cross4096(a, b)","rotationAxes(angle)"})
        method(classes["Vector3"],s,"Call with a dot, for example Vector3.new(0, 0, 0).");
    method(classes["Signal"],"connect(callback)","Returns a connection. Call connection:disconnect() to stop listening.");
    method(classes["Signal"],"fire(...)","Pass arguments to the connected callbacks.");
    return classes;
}
}
