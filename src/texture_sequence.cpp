#include "texture_sequence.h"
#include <charconv>
#include <cmath>
#include <sstream>
#include <stdexcept>

namespace {
fs::path resolve(const fs::path& root,const fs::path& file) {
    auto path=fs::weakly_canonical(root/file);
    auto rel=path.lexically_relative(root);
    if (file.has_root_path() || rel.empty() || *rel.begin()=="..")
        throw std::runtime_error("Materials must be inside vram");
    return path;
}
}

TextureSequence TextureSequence::read(const fs::path& root,const fs::path& file) {
    TextureSequence result;
    auto append=[&](const fs::path& name,int ticks) {
        auto path=resolve(root,name);
        if (path.extension()!=".png") throw std::runtime_error("Expected a PNG frame");
        result.duration+=ticks;
        result.frames.push_back({result.duration,std::move(path)});
    };
    if (file.extension()!=".anim") {
        append(file,1);
        return result;
    }
    std::istringstream rows(readFile(resolve(root,file)));
    std::string row;
    while (std::getline(rows,row)) {
        if (!row.empty() && row.back()=='\r') row.pop_back();
        if (row.empty()) continue;
        auto comma=row.rfind(',');
        int ticks=0;
        auto end=row.data()+row.size();
        if (comma==row.npos || std::from_chars(row.data()+comma+1,end,ticks).ptr!=end ||
            ticks<1 || ticks>1000000000-result.duration)
            throw std::runtime_error("Expected filename,ticks in "+file.generic_string());
        append(file.parent_path()/fs::u8path(row.substr(0,comma)),ticks);
    }
    if (!result.duration) throw std::runtime_error("Empty animation: "+file.generic_string());
    return result;
}

size_t TextureSequence::index(double tick) const {
    double t=std::fmod(std::floor(tick),duration);
    if (t<0) t+=duration;
    for (size_t i=0;i<frames.size();++i) if (t<frames[i].end) return i;
    return 0;
}
