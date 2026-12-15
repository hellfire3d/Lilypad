#include "scene.h"
#include <string_view>
extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lfunc.h>
}

namespace {
using Member=Scene::Member;
using Fields=std::map<std::string,Member>;

// Lua 5.1's public debug API only exposes locals on active stack frames.
// Our pinned 5.1.5 lapi.c returns the Closure for a function. Read its
// prototype while the function is rooted on the stack, without calling it.
void describeFunction(lua_State* L,Member& out,int origins) {
    static_assert(LUA_VERSION_NUM==501);
    if (lua_iscfunction(L,-1)) {
        out.parameters.emplace_back("...");
        return;
    }
    const auto* proto=static_cast<const Closure*>(lua_topointer(L,-1))->l.p;
    out.line=proto->linedefined;
    for (int i=1;i<=proto->numparams;++i) {
        const char* name=luaF_getlocalname(proto,i,0);
        if (i==1 && name && std::string_view(name)=="self") out.method=true;
        else out.parameters.emplace_back(name?name:"?");
    }
    if (proto->is_vararg & VARARG_ISVARARG) out.parameters.emplace_back("...");
    if (lua_istable(L,origins)) {
        lua_getfenv(L,-1);
        lua_rawget(L,origins);
        out.script=int(lua_tointeger(L,-1));
        lua_pop(L,1);
    }
}

std::string tableType(lua_State* L) {
    lua_pushliteral(L,"ClassName");
    lua_rawget(L,-2);
    std::string type=lua_type(L,-1)==LUA_TSTRING?lua_tostring(L,-1):"table";
    lua_pop(L,1);
    if (type!="table") return type;
    if (lua_getmetatable(L,-1)) {
        lua_pushliteral(L,"name");
        lua_rawget(L,-2);
        if (lua_type(L,-1)==LUA_TSTRING) type=lua_tostring(L,-1);
        lua_pop(L,2);
        if (type!="table") return type;
    }
    auto has=[L](const char* key,int expected){
        lua_pushstring(L,key);
        lua_rawget(L,-2);
        bool matches=lua_type(L,-1)==expected;
        lua_pop(L,1);
        return matches;
    };
    if (has("connect",LUA_TFUNCTION) && has("fire",LUA_TFUNCTION)) return "signal";
    if (has("X",LUA_TNUMBER) && has("Y",LUA_TNUMBER) && has("Z",LUA_TNUMBER)) return "Vector3";
    return type;
}

// One level of named fields exposes controllers such as player.Motion
// without chasing object references or cycles in user-owned tables.
void readFields(lua_State* L,int origins,Fields& fields,bool expand) {
    lua_pushnil(L);
    while (lua_next(L,-2)) {
        if (lua_type(L,-2)==LUA_TSTRING && *lua_tostring(L,-2)!='_') {
            auto& member=fields[lua_tostring(L,-2)];
            member.type=luaL_typename(L,-1);
            if (lua_isfunction(L,-1)) describeFunction(L,member,origins);
            if (lua_istable(L,-1)) {
                member.type=tableType(L);
                if (expand && member.type=="table") readFields(L,origins,member.fields,false);
            }
        }
        lua_pop(L,1);
    }
}
}

std::map<std::string,Scene::Member> Scene::members(int id) const {
    auto L=state.get();
    const int top=lua_gettop(L);
    struct Restore {
        lua_State* state;
        int top;
        ~Restore() { lua_settop(state,top); }
    } restore{L,top};
    Fields fields;
    lua_getfield(L,top,"origins");
    lua_getfield(L,top,"lookup");
    lua_rawgeti(L,-1,id);
    if (lua_istable(L,-1)) readFields(L,top+1,fields,true);
    return fields;
}
