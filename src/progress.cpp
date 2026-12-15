#include "progress.h"
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>

namespace {
std::string projectName(const fs::path& canonical) {
    std::uint64_t hash=14695981039346656037ULL;
    for (unsigned char c:canonical.generic_u8string()) {
        hash^=c;
        hash*=1099511628211ULL;
    }
    std::ostringstream name;
    name<<std::hex<<hash<<".save";
    return name.str();
}

bool readValues(const fs::path& file,Progress::Values& values) {
    std::error_code error;
    if (!fs::exists(file,error)) return !error;
    if (!fs::is_regular_file(file,error) || fs::file_size(file,error)>2*1024*1024) return false;
    std::ifstream in(file,std::ios::binary);
    in.imbue(std::locale::classic());
    std::string header,key;
    size_t count;
    if (!(in>>header>>count) || header!="LilypadSave1" || count>Progress::capacity) return false;
    for (size_t i=0;i<count;i++) {
        double value;
        if (!(in>>std::quoted(key)>>value) || key.empty() || key.size()>128 ||
            key.find('\0')!=std::string::npos || !std::isfinite(value) ||
            !values.emplace(key,value).second) return false;
    }
    in>>std::ws;
    return in.eof() && !in.bad();
}
}

Progress::Progress(const fs::path& root,const fs::path& directory) {
    if (directory.empty()) return;
    file=directory/projectName(root);
    writable=readValues(file,data);
    if (!writable) {
        data.clear();
        std::cerr<<"Cannot load progress. Leaving "<<file<<" untouched.\n";
    }
}

std::optional<bool> Progress::update(const Values& changes) {
    auto next=data;
    for (const auto& [key,value]:changes) next[key]=value;
    if (next.size()>capacity) return std::nullopt;
    data.swap(next);
    if (!writable) return false;
    // Refuse stale writes if another player or an external edit changed the file.
    Values current;
    if (!readValues(file,current) || current!=next) {
        writable=false;
        std::cerr<<"Progress changed outside this session. Leaving "<<file<<" untouched.\n";
        return false;
    }
    auto temp=file;
    temp+=".tmp";
    std::ofstream out(temp,std::ios::binary|std::ios::trunc);
    out.imbue(std::locale::classic());
    out<<"LilypadSave1 "<<data.size()<<'\n'<<std::setprecision(std::numeric_limits<double>::max_digits10);
    for (const auto& [key,value]:data) out<<std::quoted(key)<<' '<<value<<'\n';
    out.close();
    std::error_code error;
    if (out) fs::rename(temp,file,error);
    if (out && !error) return true;
    std::cerr<<"Could not save progress to "<<file<<'\n';
    return false;
}
