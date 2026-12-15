#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace fs = std::filesystem;

struct Object {
    // File-local links for loading, parenting and saving. Never instance properties.
    int id = 0, parent = 0;
    std::string type, name;
    std::map<std::string, std::string> properties;
    std::string script;
};

struct Document {
    std::vector<Object> objects;
    std::string geometry, world;
    static Document read(const fs::path&);
    std::string serialize() const;
};

std::string readFile(const fs::path& path);
