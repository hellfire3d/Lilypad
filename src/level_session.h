#pragma once
#include "document.h"
#include "progress.h"

struct lua_State;

// The standalone host owns this across scenes. Studio runs one document in isolation.
class LevelSession {
    fs::path root;
    Progress::Values values,shared;
    Progress progress;
    static int request(lua_State*);
    static int save(lua_State*);
public:
    explicit LevelSession(const fs::path& folder,const fs::path& saves={})
        :root(fs::canonical(folder)),progress(root,saves) {}
    fs::path next;
    void bind(lua_State*);
    void capture(lua_State*);
};
