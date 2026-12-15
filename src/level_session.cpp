#include "level_session.h"
#include <cmath>
#include <stdexcept>
extern "C" {
#include <lua.h>
}

namespace {
void pushValues(lua_State* L,const Progress::Values& values) {
    lua_newtable(L);
    for (const auto& entry:values) {
        lua_pushnumber(L,entry.second);
        lua_setfield(L,-2,entry.first.c_str());
    }
}

bool readNumbers(lua_State* L,int index,size_t limit,Progress::Values& values) {
    if (!lua_istable(L,index)) return false;
    lua_pushnil(L);
    while (lua_next(L,index)) {
        if (values.size()>=limit || lua_type(L,-2)!=LUA_TSTRING ||
            lua_type(L,-1)!=LUA_TNUMBER) return false;
        size_t n;
        auto key=lua_tolstring(L,-2,&n);
        auto value=lua_tonumber(L,-1);
        if (!n || n>128 || !std::isfinite(value)) return false;
        std::string field(key,n);
        if (field.find('\0')!=std::string::npos) return false;
        values.emplace(std::move(field),value);
        lua_pop(L,1);
    }
    return true;
}
}

void LevelSession::bind(lua_State* L) {
    pushValues(L,values);
    lua_pushlightuserdata(L,this);
    lua_pushcclosure(L,request,1);
    pushValues(L,progress.values());
    lua_pushlightuserdata(L,this);
    lua_pushcclosure(L,save,1);
    pushValues(L,shared);
}

// A request may arrive before PostSimulation. Keep the final tick's writes.
void LevelSession::capture(lua_State* L) {
    const int top=lua_gettop(L);
    lua_getfield(L,top,"session");
    Progress::Values snapshot;
    const bool valid=readNumbers(L,top+1,128,snapshot);
    lua_settop(L,top);
    if (!valid) throw std::runtime_error("game.Session expects up to 128 named finite numbers");
    shared=std::move(snapshot);
}

int LevelSession::save(lua_State* L) {
    auto& session=*static_cast<LevelSession*>(lua_touserdata(L,lua_upvalueindex(1)));
    try {
        Progress::Values changes;
        if (!readNumbers(L,1,Progress::capacity,changes)) return 0;
        auto result=session.progress.update(changes);
        if (!result.has_value()) return 0;
        lua_pushboolean(L,*result);
        return 1;
    } catch (const std::exception&) {
        return 0;
    }
}

int LevelSession::request(lua_State* L) {
    auto& session=*static_cast<LevelSession*>(lua_touserdata(L,lua_upvalueindex(1)));
    if (!session.next.empty() || lua_type(L,1)!=LUA_TSTRING || !lua_istable(L,2)) return 0;
    size_t n;
    auto name=lua_tolstring(L,1,&n);
    if (!n || n>255) return 0;
    std::string file(name,n);
    if (file.find_first_of("/\\:")!=std::string::npos || file.find('\0')!=std::string::npos) return 0;
    try {
        auto path=fs::u8path(file);
        if (path.extension()!=".ffs") return 0;
        auto target=fs::canonical(session.root/path);
        if (target.parent_path()!=session.root || target.extension()!=".ffs" || !fs::is_regular_file(target)) return 0;
        Progress::Values values;
        if (!readNumbers(L,2,128,values)) return 0;
        session.values=std::move(values);
        session.next=std::move(target);
    } catch (const std::exception&) {
        return 0;
    }
    lua_pushboolean(L,1);
    return 1;
}
