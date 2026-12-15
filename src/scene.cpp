#include "scene.h"
#include "level_session.h"
#include "model.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
extern "C" {
#include <lua.h>
#include <lualib.h>
#include <lauxlib.h>
}

namespace {
void check(lua_State* L, int error) {
    if (error) {
        if (lua_istable(L,-1)) {
            auto field=[L](const char* key) {
                lua_pushstring(L,key);
                lua_rawget(L,-2);
                int value=int(lua_tointeger(L,-1));
                lua_pop(L,1);
                return value;
            };
            int id=field("script"), line=field("line");
            lua_pushliteral(L,"message");
            lua_rawget(L,-2);
            if (id>0 && line>0 && lua_isstring(L,-1))
                throw ScriptError(id,line,lua_tostring(L,-1));
        }
        const char* message = lua_tostring(L,-1);
        throw std::runtime_error(message ? message : "Lua error");
    }
}
void load(lua_State* L, const fs::path& path) {
    auto text = readFile(path);
    check(L,luaL_loadbuffer(L,text.data(),text.size(),path.filename().string().c_str()));
}
void push(lua_State* L, const std::string& s) { lua_pushlstring(L,s.data(),s.size()); }
void pushProperties(lua_State* L,const Object& obj) {
    lua_newtable(L);
    for (const auto& [key,value]:obj.properties) {
        push(L,value);
        lua_setfield(L,-2,key.c_str());
    }
}
void get(lua_State* L, const char* name) {
    if (!lua_istable(L,-1)) throw std::runtime_error(std::string("Missing parent of ") + name);
    lua_getfield(L,-1,name);
}
double preciseNumber(lua_State* L,const char* name) {
    get(L,name);
    if (!lua_isnumber(L,-1)) throw std::runtime_error(std::string("Expected number for ") + name);
    double result = lua_tonumber(L,-1);
    lua_pop(L,1);
    return result;
}
float number(lua_State* L,const char* name) {
    return float(preciseNumber(L,name));
}
std::string text(lua_State* L,const char* name) {
    get(L,name);
    std::string s = lua_isstring(L,-1) ? lua_tostring(L,-1) : "";
    lua_pop(L,1);
    return s;
}
void readPartOverrides(lua_State* L,Mesh& mesh) {
    get(L,"_parts");
    if (lua_istable(L,-1)) {
        int count=int(lua_objlen(L,-1));
        for (int i=1;i<=count;++i) {
            lua_rawgeti(L,-1,i);
            get(L,"Visible");
            bool hidden=lua_isboolean(L,-1) && !lua_toboolean(L,-1);
            lua_pop(L,1);
            get(L,"Scale");
            float scale=hidden?0.f:lua_isnumber(L,-1)?float(lua_tonumber(L,-1)):1.f;
            lua_pop(L,1);
            if (scale!=1) mesh.parts.push_back({text(L,"Part"),scale});
            lua_pop(L,1);
        }
    }
    lua_pop(L,1);
}
Vec vectorField(lua_State* L,const char* name) {
    get(L,name);
    Vec v{number(L,"X"),number(L,"Y"),number(L,"Z")};
    lua_pop(L,1);
    return v;
}

void readQuads(lua_State* L,Frame& f) {
    get(L,"quads");
    int count=int(lua_objlen(L,-1));
    f.quads.reserve(count);
    for (int i=1;i<=count;++i) {
        lua_rawgeti(L,-1,i);
        auto& q=f.quads.emplace_back();
        for (int j=0;j<4;++j) {
            lua_rawgeti(L,-1,j+1);
            q.corners[j]={number(L,"X"),number(L,"Y"),number(L,"Z")};
            lua_pop(L,1);
        }
        q.color=vectorField(L,"Color");
        get(L,"ScreenOrigin");
        if (lua_istable(L,-1)) {
            q.screenOffsets=true;
            q.screenOrigin={number(L,"X"),number(L,"Y"),number(L,"Z")};
        }
        lua_pop(L,1);
        get(L,"UV");
        if (lua_istable(L,-1)) {
            q.customUV=true;
            int n=int(lua_objlen(L,-1));
            if (n!=3 && n!=4) throw std::runtime_error("UV requires three or four coordinates");
            for (int j=0;j<4;++j) {
                lua_rawgeti(L,-1,std::min(n,j+1));
                q.uv[j]={number(L,"X"),number(L,"Y"),0};
                lua_pop(L,1);
            }
        }
        lua_pop(L,1);
        q.endColor=vectorField(L,"EndColor");
        q.image=text(L,"Image");
        q.blend=text(L,"Blend");
        q.v0=number(L,"V0");
        q.v1=number(L,"V1");
        q.depthOffset=number(L,"DepthOffset");
        q.imageTick=int(number(L,"ImageTick"));
        q.section=int(number(L,"Section"));
        get(L,"Ground");
        if (lua_toboolean(L,-1)) q.layer=QuadLayer::Ground;
        lua_pop(L,1);
        get(L,"Foreground");
        if (lua_toboolean(L,-1)) q.layer=QuadLayer::Foreground;
        lua_pop(L,1);
        get(L,"Owner");
        q.owner=lua_topointer(L,-1);
        lua_pop(L,2);
    }
    lua_pop(L,1);
}
}

Scene::Scene(const fs::path& runtime,const Document& doc,bool play,const Geometry& geometry,ModelLibrary& models,GuiViewport size,LevelSession* session)
    : editing(!play),viewport(size),session(session),state(luaL_newstate(),lua_close) {
    auto L = state.get();
    if (!L) throw std::bad_alloc();
    luaL_openlibs(L);
    if (!lua_checkstack(L,40)) throw std::bad_alloc();
    load(L,runtime/"init.lua");
    const int init=lua_gettop(L);
    load(L,runtime/"objects.lua");
    load(L,runtime/"values.lua");
    load(L,runtime/"dimensions.lua");
    check(L,lua_pcall(L,0,1,0));
    check(L,lua_pcall(L,2,3,0));
    lua_newtable(L);
    int i=0;
    for (const auto& obj: doc.objects) {
        lua_newtable(L);
        lua_pushinteger(L,obj.id); lua_setfield(L,-2,"id");
        lua_pushinteger(L,obj.parent); lua_setfield(L,-2,"parent");
        push(L,obj.name); lua_setfield(L,-2,"name");
        push(L,obj.type); lua_setfield(L,-2,"type");
        push(L,obj.script); lua_setfield(L,-2,"source");
        pushProperties(L,obj);
        lua_setfield(L,-2,"properties");
        lua_rawseti(L,-2,++i);
    }
    lua_pushboolean(L,play);
    push(L,doc.world);
    load(L,runtime/"paths.lua");
    load(L,runtime/"world.lua");
    load(L,runtime/"gui.lua");
    load(L,runtime/"gui_layout.lua");
    lua_pushinteger(L,std::max(1,size.width));
    lua_pushinteger(L,std::max(1,size.height));
    load(L,runtime/"rotation.lua");
    load(L,runtime/"grid.lua");
    lua_createtable(L,int(geometry.vertices.size()),0);
    int vertex=0;
    for (auto p:geometry.vertices) {
        lua_createtable(L,3,0);
        lua_pushnumber(L,p.x); lua_rawseti(L,-2,1);
        lua_pushnumber(L,p.y); lua_rawseti(L,-2,2);
        lua_pushnumber(L,p.z); lua_rawseti(L,-2,3);
        lua_rawseti(L,-2,vertex++);
    }
    lua_createtable(L,int(geometry.faces.size()),0);
    int index=0;
    for (auto& face:geometry.faces) {
        lua_createtable(L,face.count,3);
        push(L,face.kind); lua_setfield(L,-2,"Kind");
        lua_pushinteger(L,face.flags); lua_setfield(L,-2,"Flags");
        push(L,face.material); lua_setfield(L,-2,"Material");
        for (int j=0;j<face.count;++j) {
            lua_pushinteger(L,face.corners[j].vertex);
            lua_rawseti(L,-2,j+1);
        }
        lua_rawseti(L,-2,index++);
    }
    load(L,runtime/"geometry.lua");
    models.pushQueries(L);
    load(L,runtime/"animation.lua");
    load(L,runtime/"collision.lua");
    load(L,runtime/"primitives.lua");
    load(L,runtime/"uv.lua");
    load(L,runtime/"sound.lua");
    load(L,runtime/"camera.lua");
    lua_pushlightuserdata(L,&sounds);
    lua_pushcclosure(L,[](lua_State* vm) {
        auto& queue=*static_cast<std::vector<SoundEvent>*>(lua_touserdata(vm,lua_upvalueindex(1)));
        auto command=SoundEvent::Command(luaL_checkint(vm,6));
        auto first=luaL_optinteger(vm,7,0);
        if (first<0) return luaL_error(vm,"LoopStart must be a nonnegative sample index");
        int low=luaL_optint(vm,8,0),high=luaL_optint(vm,9,23);
        if (low<0 || high<low || high>24) return luaL_error(vm,"Invalid voice range");
        // A burst in one group must not consume another group's play budget.
        if (command==SoundEvent::Play && int(queue.size())>high-low &&
            std::count_if(queue.begin(),queue.end(),[=](const SoundEvent& e){
                return e.command==SoundEvent::Play && e.firstVoice==low && e.lastVoice==high;
            })>high-low) return 0;
        queue.push_back({luaL_checkstring(vm,1),float(luaL_checknumber(vm,2)),
                         float(luaL_checknumber(vm,3)),float(luaL_checknumber(vm,4)),
                         lua_topointer(vm,5),command,size_t(first),low,high});
        return 0;
    },1);
    if (session) session->bind(L);
    check(L,lua_pcall(L,lua_gettop(L)-init,1,0));
}

bool Scene::leaving() const {
    return session && !session->next.empty();
}

void Scene::finish() {
    if (leaving()) session->capture(state.get());
}

void Scene::discardSounds() {
    sounds.erase(std::remove_if(sounds.begin(),sounds.end(),[](const SoundEvent& event) {
        return event.command==SoundEvent::Play;
    }),sounds.end());
}

std::vector<SoundEvent> Scene::takeSounds() {
    auto L=state.get();
    get(L,"syncSounds");
    check(L,lua_pcall(L,0,0,0));
    std::vector<SoundEvent> result;
    result.swap(sounds);
    return result;
}

void Scene::step() {
    auto L=state.get();
    get(L,"step");
    check(L,lua_pcall(L,0,0,0));
}
void Scene::key(const char* name,bool down) {
    auto L=state.get();
    get(L,"key");
    lua_pushstring(L,name);
    lua_pushboolean(L,down);
    check(L,lua_pcall(L,2,0,0));
}
void Scene::click(float x,float y) {
    auto L=state.get();
    get(L,"click");
    lua_pushnumber(L,x);
    lua_pushnumber(L,y);
    check(L,lua_pcall(L,2,0,0));
}
static void readRiders(lua_State* L,Frame& frame) {
    for (auto& mesh:frame.meshes) {
        lua_rawgeti(L,-1,mesh.editorIndex+1);
        if (lua_istable(L,-1)) {
            mesh.position=vectorField(L,"Position");
            mesh.axes={vectorField(L,"AxisX"),vectorField(L,"AxisY"),vectorField(L,"AxisZ")};
        }
        lua_pop(L,1);
    }
    for (auto& sprite:frame.sprites) {
        lua_rawgeti(L,-1,sprite.editorIndex+1);
        if (lua_istable(L,-1)) {
            sprite.position=vectorField(L,"Position");
            get(L,"AlignToPath");
            bool align=lua_toboolean(L,-1);
            lua_pop(L,1);
            sprite.tangent=align?vectorField(L,"PathTangent"):Vec{};
        }
        lua_pop(L,1);
    }
}

std::map<int,std::vector<Vec>> Scene::routes(std::map<int,VolumeFrame>* volumes,
                                            const std::map<int,Object>* segments,Frame* riders) {
    auto L=state.get();
    struct RestoreStack {
        lua_State* L;
        int top;
        ~RestoreStack() {lua_settop(L,top);}
    } restore{L,lua_gettop(L)};
    get(L,"routes");
    if (segments) {
        lua_newtable(L);
        for (const auto& [index,obj]:*segments) {
            pushProperties(L,obj);
            lua_rawseti(L,-2,obj.id);
        }
    }
    check(L,lua_pcall(L,segments?1:0,segments && riders?2:1,0));
    if (segments && riders) {
        readRiders(L,*riders);
        lua_pop(L,1);
    }
    if (volumes) volumes->clear();
    std::map<int,std::vector<Vec>> result;
    lua_pushnil(L);
    while (lua_next(L,-2)) {
        int id=int(lua_tointeger(L,-2));
        auto& line=result[id];
        if (volumes) {
            get(L,"Center");
            bool volume=lua_istable(L,-1);
            lua_pop(L,1);
            if (volume) (*volumes)[id]={vectorField(L,"Center"),
                {vectorField(L,"AxisX"),vectorField(L,"AxisY"),vectorField(L,"AxisZ")},
                {vectorField(L,"ParentX"),vectorField(L,"ParentY"),vectorField(L,"ParentZ")},number(L,"Scale")};
        }
        int count=int(lua_objlen(L,-1));
        for(int i=1;i<=count;++i) {
            lua_rawgeti(L,-1,i);
            line.push_back({number(L,"X"),number(L,"Y"),number(L,"Z")});
            lua_pop(L,1);
        }
        lua_pop(L,1);
    }
    lua_pop(L,1);
    return result;
}

static void readUVOffsets(lua_State* L,Frame& f) {
    f.uvOffsets.clear();
    lua_pushnil(L);
    while (lua_next(L,-2)) {
        auto& state=f.uvOffsets[int(lua_tointeger(L,-2))];
        state.u=int(number(L,"OffsetU"));
        state.v=int(number(L,"OffsetV"));
        state.imageTick=preciseNumber(L,"ImageTick");
        lua_pop(L,1);
    }
    lua_pop(L,1);
}

void Scene::previewTextures(Frame& f,int tick) {
    auto L=state.get();
    get(L,"previewUV");
    lua_pushinteger(L,tick);
    check(L,lua_pcall(L,1,1,0));
    readUVOffsets(L,f);
    f.tick=tick;
}

static void readGui(lua_State* L,Frame& f,bool editing) {
    auto point=[L](const char* key){
        get(L,key);
        Vec p{number(L,"X"),number(L,"Y"),0};
        lua_pop(L,1);
        return p;
    };
    int guiCount=int(lua_objlen(L,-1));
    f.gui.clear();
    f.gui.reserve(guiCount);
    for (int i=1;i<=guiCount;++i) {
        lua_rawgeti(L,-1,i);
        auto alignment=text(L,"TextXAlignment");
        float anchor=alignment=="Right"?1.f:alignment=="Center"?.5f:0.f;
        if (alignment.empty()) {
            // Older levels use a Right checkbox on text controls.
            get(L,"Right");
            if (lua_toboolean(L,-1)) anchor=1;
            lua_pop(L,1);
        }
        auto color=vectorField(L,"Color");
        get(L,"EndColor");
        bool gradient=lua_istable(L,-1);
        lua_pop(L,1);
        f.gui.push_back({text(L,"ClassName"),text(L,"Text"),text(L,"Image"),text(L,"BlendMode"),
                         point("AbsolutePosition"),point("AbsoluteSize"),color,
                         gradient?vectorField(L,"EndColor"):color,number(L,"Opacity"),anchor});
        f.gui.back().pixelScale=number(L,"PixelScale");
        // Without an individual clock legacy GUI scripts use -1 for scene time.
        get(L,"ImageStep");
        bool independent=!lua_isnil(L,-1);
        if (independent && (!lua_isnumber(L,-1) || !std::isfinite(lua_tonumber(L,-1))))
            throw std::runtime_error("Expected finite GUI ImageStep");
        if (editing && independent) f.gui.back().imageStep=lua_tonumber(L,-1);
        lua_pop(L,1);
        get(L,"ImageTick");
        double position=lua_isnumber(L,-1)?lua_tonumber(L,-1):-1;
        if (!std::isfinite(position)) throw std::runtime_error("Expected finite GUI ImageTick");
        if (independent || position>=0) f.gui.back().imageTick=position;
        else f.gui.back().imageStep=1;
        lua_pop(L,1);
        lua_pop(L,1);
    }
    lua_pop(L,1);
}

bool Scene::resizeGui(GuiViewport size,Frame& output) {
    if (size==viewport || size.width<=0 || size.height<=0) return false;
    auto L=state.get();
    get(L,"resizeGui");
    lua_pushinteger(L,size.width);
    lua_pushinteger(L,size.height);
    check(L,lua_pcall(L,2,1,0));
    readGui(L,output,editing);
    viewport=size;
    return true;
}

Frame Scene::snapshot() {
    auto L=state.get();
    get(L,"snapshot");
    check(L,lua_pcall(L,0,1,0));
    Frame f;
    f.cullFaces=!editing;
    f.tick=int(number(L,"tick"));
    readQuads(L,f);
    get(L,"vertexOffsets");
    lua_pushnil(L);
    while (lua_next(L,-2)) {
        auto index=size_t(lua_tointeger(L,-2));
        if (index>=f.vertexOffsets.size()) f.vertexOffsets.resize(index+1);
        f.vertexOffsets[index]={number(L,"X"),number(L,"Y"),number(L,"Z")};
        lua_pop(L,1);
    }
    lua_pop(L,1);
    get(L,"uvOffsets");
    readUVOffsets(L,f);
    f.cameraCut=int(number(L,"cameraCut"));
    f.inner=int(number(L,"inner"));
    f.outer=int(number(L,"outer"));
    f.target=vectorField(L,"target");
    get(L,"darkness"); f.darkness=lua_toboolean(L,-1); lua_pop(L,1);
    get(L,"camera");
    f.camera={vectorField(L,"Position"),number(L,"Distance"),number(L,"Pitch"),number(L,"Yaw")};
    lua_pop(L,1);
    get(L,"view");
    if (lua_istable(L,-1)) f.camera.view=CameraView{
        {vectorField(L,"AxisX"),vectorField(L,"AxisY"),vectorField(L,"AxisZ")},
        vectorField(L,"Eye"),vectorField(L,"Translation")};
    lua_pop(L,1);
    get(L,"lighting");
    f.clear=vectorField(L,"ClearColor");
    f.ambient=vectorField(L,"Ambient");
    f.lightColor=vectorField(L,"LightColor");
    f.lightDirection=vectorField(L,"LightDirection");
    f.brightness=number(L,"Brightness");
    lua_pop(L,1);
    get(L,"meshes");
    int meshCount=int(lua_objlen(L,-1));
    f.meshes.reserve(meshCount);
    for (int i=1;i<=meshCount;++i) {
        lua_rawgeti(L,-1,i);
        get(L,"Visible");
        bool visible=lua_toboolean(L,-1);
        lua_pop(L,1);
        get(L,"Parent");
        visible=visible && lua_istable(L,-1);
        lua_pop(L,1);
        if (!editing) {
            get(L,"DisplayMesh");
            if (lua_isboolean(L,-1)) visible=visible && lua_toboolean(L,-1);
            lua_pop(L,1);
        }
        get(L,"InterpolateAnimation");
        bool interpolate=lua_toboolean(L,-1);
        lua_pop(L,1);
        f.meshes.push_back({vectorField(L,"Position"),number(L,"Scale"),
                            text(L,"Model"),text(L,"Animation"),int(number(L,"AnimationTick")),
                            int(number(L,"Cut")),visible,interpolate});
        f.meshes.back().axes={vectorField(L,"AxisX"),vectorField(L,"AxisY"),vectorField(L,"AxisZ")};
        readPartOverrides(L,f.meshes.back());
        get(L,"DrawBehind");
        f.meshes.back().drawBehind=lua_toboolean(L,-1);
        lua_pop(L,1);
        auto& mesh=f.meshes.back();
        const auto period=number(L,"AnimationPeriod");
        if (period>1) {
            mesh.poseProgress=std::clamp(number(L,"AnimationPhase")/period,0.f,1.f);
            get(L,"Looped");
            mesh.looped=lua_toboolean(L,-1);
            lua_pop(L,1);
        }
        get(L,"DoubleSided");
        mesh.doubleSided=lua_toboolean(L,-1);
        lua_pop(L,1);
        get(L,"ReceiveShadows");
        mesh.receiveShadows=!lua_isboolean(L,-1) || lua_toboolean(L,-1);
        lua_pop(L,1);
        mesh.imageTick=preciseNumber(L,"ImageTick");
        if (editing) mesh.imageStep=preciseNumber(L,"ImageStep");
        mesh.tint=vectorField(L,"Tint");
        get(L,"LightScale");
        if (lua_isnumber(L,-1)) {
            float k=float(lua_tonumber(L,-1))/128.f;
            mesh.tint={mesh.tint.x*k,mesh.tint.y*k,mesh.tint.z*k};
        }
        lua_pop(L,1);
        get(L,"OverrideAmbient");
        bool custom=lua_toboolean(L,-1);
        lua_pop(L,1);
        mesh.ambient=custom?vectorField(L,"Ambient"):f.ambient;
        if (editing) f.meshes.back().editorIndex=int(number(L,"_editorIndex"))-1;
        lua_pop(L,1);
    }
    lua_pop(L,1);
    get(L,"gui");
    readGui(L,f,editing);
    get(L,"ribbons");
    for (int i=1;i<=int(lua_objlen(L,-1));i++) {
        lua_rawgeti(L,-1,i);
        Ribbon ribbon{{},vectorField(L,"Color"),vectorField(L,"TipColor"),text(L,"Image"),
                      number(L,"Pulse"),number(L,"TipSize"),number(L,"DepthOffset")};
        get(L,"Points");
        for (int j=1;j<=int(lua_objlen(L,-1));j++) {
            lua_rawgeti(L,-1,j);
            ribbon.points.push_back({vectorField(L,"Center"),vectorField(L,"Left"),vectorField(L,"Right")});
            lua_pop(L,1);
        }
        f.ribbons.push_back(std::move(ribbon));
        lua_pop(L,2);
    }
    lua_pop(L,1);
    get(L,"sprites");
    int count=int(lua_objlen(L,-1));
    f.sprites.reserve(count);
    for (int i=1;i<=count;i++) {
        lua_rawgeti(L,-1,i);
        f.sprites.push_back({vectorField(L,"Position"),vectorField(L,"Tint"),
                             number(L,"Scale"),text(L,"Image"),text(L,"Glow"),lua_topointer(L,-1)});
        lua_getfield(L,-1,"WorldSize");
        f.sprites.back().worldSize=lua_toboolean(L,-1);
        lua_pop(L,1);
        auto& sprite=f.sprites.back();
        get(L,"DepthOffset");
        if (!lua_isnil(L,-1)) {
            if (!lua_isnumber(L,-1)) throw std::runtime_error("SpriteBillboard DepthOffset must be a number");
            sprite.depthOffset=float(lua_tonumber(L,-1));
        }
        lua_pop(L,1);
        sprite.imageTick=preciseNumber(L,"ImageTick");
        if (editing) sprite.imageStep=preciseNumber(L,"ImageStep");
        sprite.imageTint=vectorField(L,"ImageTint");
        sprite.glowScale=number(L,"GlowScale");
        sprite.blend=text(L,"BlendMode");
        sprite.glowBlend=text(L,"GlowBlendMode");
        if (!Face::validBlend(sprite.blend) || !Face::validBlend(sprite.glowBlend))
            throw std::runtime_error("Invalid billboard blend mode on "+text(L,"Name"));
        sprite.cut=int(number(L,"Cut"));
        get(L,"AlignToPath");
        bool align=lua_toboolean(L,-1);
        lua_pop(L,1);
        get(L,"PathTangent");
        if (align && lua_istable(L,-1))
            sprite.tangent={number(L,"X"),number(L,"Y"),number(L,"Z")};
        lua_pop(L,1);
        if (editing) f.sprites.back().editorIndex=int(number(L,"_editorIndex"))-1;
        lua_pop(L,1);
    }
    lua_pop(L,2);
    return f;
}
