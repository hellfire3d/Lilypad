#include "document.h"
#include "decimal.h"
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <set>

std::string readFile(const fs::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) throw std::runtime_error("Cannot open " + path.generic_string());
    return {std::istreambuf_iterator<char>(stream), {}};
}

static std::string trim(const std::string& s) {
    const auto first = s.find_first_not_of(" \t\r");
    return first == s.npos ? "" : s.substr(first, s.find_last_not_of(" \t\r") - first + 1);
}

Document Document::read(const fs::path& path) {
    std::istringstream input(readFile(path));
    std::string line;
    if (!std::getline(input, line) || trim(line) != "version_format lilypad 1")
        throw std::runtime_error("Expected a Lilypad v1 scene.");
    Document doc;
    std::set<int> ids{0};
    while (std::getline(input, line)) {
        line = trim(line);
        if (line.empty()) continue;
        if (line=="[world]") {
            while (std::getline(input,line) && trim(line)!="[geometry]")
                doc.world+=trim(line)+"\n";
            if (!input) throw std::runtime_error("Missing geometry after world data");
            doc.geometry.assign(std::istreambuf_iterator<char>(input), {});
            return doc;
        }
        if (line == "[geometry]") {
            doc.geometry.assign(std::istreambuf_iterator<char>(input), {});
            return doc;
        }
        if (line.rfind("object ",0) == 0) {
            Object obj;
            std::istringstream row(line.substr(7));
            if (!(row >> obj.id >> obj.parent >> obj.type) || !ids.count(obj.parent) ||
                obj.id < 1 || !ids.insert(obj.id).second || !std::getline(row, obj.name) ||
                (obj.name = trim(obj.name)).empty())
                throw std::runtime_error("Invalid object declaration: " + line);
            doc.objects.push_back(std::move(obj));
            continue;
        }
        if (doc.objects.empty()) throw std::runtime_error("Missing object declaration.");
        auto& obj = doc.objects.back();
        if (line == "source <<LUA" && obj.type == "Script") {
            obj.properties.try_emplace("Enabled","true");
            while (std::getline(input,line)) {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line == "LUA") break;
                obj.script += line + "\n";
            }
            if (line != "LUA") throw std::runtime_error("Unterminated script: " + obj.name);
        } else {
            auto sep = line.find('=');
            if (sep == line.npos || sep == 0 || !obj.properties.emplace(trim(line.substr(0,sep)),decimal::property(trim(line.substr(sep+1)))).second)
                throw std::runtime_error("Invalid property: " + line);
        }
    }
    throw std::runtime_error("Missing [geometry] section.");
}

std::string Document::serialize() const {
    std::ostringstream out;
    out << "version_format lilypad 1\n";
    for (const auto& obj : objects) {
        out << "object " << obj.id << ' ' << obj.parent << ' ' << obj.type << ' ' << obj.name << '\n';
        for (const auto& [key,value] : obj.properties)
            out << key << " = " << decimal::property(value) << '\n';
        if (obj.type == "Script") {
            if (("\n" + obj.script + "\n").find("\nLUA\n") != std::string::npos)
                throw std::runtime_error("A line containing only LUA is reserved for the script terminator.");
            out << "source <<LUA\n" << obj.script;
            if (!obj.script.empty() && obj.script.back() != '\n') out << '\n';
            out << "LUA\n";
        }
    }
    if (!world.empty()) out<<"[world]\n"<<world;
    out << "[geometry]\n" << geometry;
    return out.str();
}
