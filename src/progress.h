#pragma once
#include "document.h"
#include <optional>

// Lua chooses the keys and when to commit. Only the host chooses the file.
class Progress {
public:
    using Values = std::map<std::string,double>;
    Progress(const fs::path& project,const fs::path& directory);
    const Values& values() const { return data; }
    // No value for rejected input, false for session-only changes.
    std::optional<bool> update(const Values& changes);
    static constexpr size_t capacity=4096;
private:
    fs::path file;
    Values data;
    bool writable=false;
};
