#include "model.h"
#include <stdexcept>
extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

const Model& ModelLibrary::get(const std::string& name) {
    auto found=models.find(name);
    if (found!=models.end()) return found->second;
    auto file=fs::u8path(name);
    auto path=fs::weakly_canonical(root/file);
    auto rel=path.lexically_relative(root);
    if (file.has_root_path() || file.extension()!=".fmd" || rel.empty() || *rel.begin()=="..")
        throw std::runtime_error("Choose an FMD inside models");
    return models.try_emplace(name,path).first->second;
}

namespace {
// Return a detached copy. Scripts may freely edit it without affecting the
// shared model cache, including geometry used by other instances.
void pushFaces(lua_State* L,const Model& model,size_t pose) {
    const auto& points=model.vertices(pose);
    lua_createtable(L,int(model.faces.size()),0);
    int index=0;
    for (const auto& face:model.faces) {
        lua_createtable(L,face.count,2);
        lua_pushstring(L,face.translucent()?face.blend.c_str():"Opaque");
        lua_setfield(L,-2,"Blend");
        if (!face.material.empty() && face.material!="-") {
            lua_pushstring(L,face.material.c_str());
            lua_setfield(L,-2,"Image");
        }
        for (int j=0;j<face.count;++j) {
            const auto& c=face.corners[j];
            const auto& p=points.at(c.vertex);
            lua_createtable(L,8,0);
            int k=0;
            for (float value:{p.x,p.y,p.z,c.color.x,c.color.y,c.color.z,c.u/255,c.v/255}) {
                lua_pushnumber(L,value);
                lua_rawseti(L,-2,++k);
            }
            lua_rawseti(L,-2,j+1);
        }
        lua_rawseti(L,-2,++index);
    }
}

template<class Map>
void pushNames(lua_State* L,const Map& entries) {
    lua_createtable(L,int(entries.size()),0);
    int i=0;
    for (const auto& entry:entries) {
        lua_pushlstring(L,entry.first.data(),entry.first.size());
        lua_rawseti(L,-2,++i);
    }
}

int query(lua_State* L) {
    auto& library=*static_cast<ModelLibrary*>(lua_touserdata(L,lua_upvalueindex(1)));
    auto file=luaL_checkstring(L,1);
    bool describe=lua_gettop(L)==1;
    auto clip=describe?"":luaL_checkstring(L,2);
    bool faces=lua_gettop(L)==3;
    bool frame=lua_gettop(L)==4;
    bool vertex=lua_gettop(L)>4;
    int tick=lua_gettop(L)>=3?luaL_checkint(L,3):0;
    auto part=frame || vertex?luaL_checkstring(L,4):"";
    int index=vertex?luaL_checkint(L,5):0;
    float scale=vertex?float(luaL_optnumber(L,6,1)):1;
    try {
        const auto& model=library.get(file);
        if (describe) {
            pushNames(L,model.actions());
            pushNames(L,model.namedParts());
            return 2;
        }
        if (faces) {
            pushFaces(L,model,model.pose(clip,tick));
            return 1;
        }
        if (frame) {
            for (auto n:model.partFrame(part,model.pose(clip,tick))) lua_pushinteger(L,n);
            return 12;
        }
        if (!vertex) {
            lua_pushinteger(L,model.duration(clip));
            return 1;
        }
        auto point=model.attachment(part,index,model.pose(clip,tick));
        if (scale!=1) point.transform=Model::scaled(point.transform,scale);
        lua_pushnumber(L,point.vertex.x);
        lua_pushnumber(L,point.vertex.y);
        lua_pushnumber(L,point.vertex.z);
        for (auto n:point.transform) lua_pushinteger(L,n);
        return 15;
    } catch (const std::exception& ex) {
        lua_pushstring(L,ex.what());
    }
    return lua_error(L);
}
}

void ModelLibrary::pushQueries(lua_State* L) {
    lua_pushlightuserdata(L,this);
    lua_pushcclosure(L,query,1);
}
