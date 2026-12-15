#include "model.h"
#include <algorithm>
#include <cstdint>
#include <cmath>
#include <sstream>
#include <stdexcept>

// MR_ANIM_PART_TRANSFORM_PART_SPACE multiplies the rotation by a local
// fixed-point scale before applying vertices. Translation stays unchanged.
Model::Matrix Model::scaled(Matrix matrix,float scale) {
    if (scale==1) return matrix;
    if (!std::isfinite(scale) || scale<0 || scale>32767)
        throw std::runtime_error("Invalid model part scale");
    for (int i=0;i<9;++i) matrix[i]=int(std::floor(matrix[i]*double(scale)));
    return matrix;
}

Vec Model::transform(const Matrix& m,Vec v,bool direction) {
    auto axis=[&](int i) {
        auto dot=int64_t(m[i*3])*int(v.x)+int64_t(m[i*3+1])*int(v.y)+int64_t(m[i*3+2])*int(v.z);
        return float((dot>>12)+(direction?0:m[i+9]));
    };
    return {axis(0),axis(1),axis(2)};
}

namespace {
using Points=std::vector<Vec>;
Points points(std::istringstream& row) {
    Points result;
    Vec v;
    while (row>>v.x) {
        if (!(row>>v.y>>v.z)) throw std::runtime_error("Incomplete model point");
        result.push_back(v);
    }
    if (result.empty() || !row.eof()) throw std::runtime_error("Invalid model vertices");
    return result;
}

// Apply the original signed 12-bit fixed-point rotations once at load time.
Points assemble(const std::vector<Points>& parts,const std::vector<std::array<int,12>>& matrices,bool direction=false) {
    Points pose;
    for (size_t j=0;j<parts.size();++j) {
        const auto& m=matrices.at(j);
        for (auto v:parts[j]) pose.push_back(Model::transform(m,v,direction));
    }
    return pose;
}
}

Model::Model(const fs::path& file) {
    std::istringstream input(readFile(file));
    std::ostringstream geometry;
    std::string line;
    if (!std::getline(input,line) || (line!="fmd 1" && line!="fmd 1\r"))
        throw std::runtime_error("Expected Lilypad FMD v1");
    while (std::getline(input,line)) {
        std::istringstream row(line);
        std::string command,name;
        if (!(row>>command)) continue;
        if (command=="clip") {
            size_t first,length;
            if (!(row>>name>>first>>length) || !length || !clips.emplace(name,std::make_pair(first,length)).second)
                throw std::runtime_error("Invalid animation clip");
        } else if (command=="part") {
            if (!(row>>name) || !partIndices.emplace(name,parts.size()).second)
                throw std::runtime_error("Missing or duplicate FMD part name");
            parts.push_back(points(row));
            vertexParts.insert(vertexParts.end(),parts.back().size(),parts.size()-1);
        } else if (command=="normals") {
            (parts.empty()?normals:partNormals).push_back(points(row));
        } else if (command=="shade") {
            std::array<size_t,4> indices{};
            if (!(row>>indices[0]>>indices[1]>>indices[2])) throw std::runtime_error("Invalid shade record");
            row>>indices[3];
            shades.push_back(indices);
        } else if (command=="pose" || command=="transforms") {
            if (command=="transforms") {
                auto& matrices=transforms.emplace_back(parts.size());
                for (auto& m:matrices) for (auto& n:m)
                    if (!(row>>n)) throw std::runtime_error("Missing part transform");
                if (!partNormals.empty()) normals.push_back(assemble(partNormals,matrices,true));
                poses.push_back(assemble(parts,matrices));
            } else poses.push_back(points(row));
            if (poses.back().empty() || poses.back().size()!=poses.front().size())
                throw std::runtime_error("Mismatched FMD poses");
            if (poses.size()==1)
                for (auto v:poses.front()) geometry<<"vertex "<<v.x<<" "<<v.y<<" "<<v.z<<"\n";
        } else if (command=="polygon") geometry<<line<<"\n";
        else throw std::runtime_error("Unknown FMD record "+command);
    }
    if (poses.empty()) throw std::runtime_error("Missing model poses");
    if (!transforms.empty() && (transforms.size()!=poses.size() ||
        (!partNormals.empty() && partNormals.size()!=parts.size())))
        throw std::runtime_error("Mismatched rigid part frames");
    for (const auto& [key,range]:clips)
        if (range.first>=poses.size() || range.second>poses.size()-range.first)
            throw std::runtime_error("Invalid pose range for "+key);
    faces=parseGeometry(geometry.str()).faces;
    hasTranslucency=std::any_of(faces.begin(),faces.end(),[](const Face& f){return f.translucent();});
    if (shades.empty()) return;
    if (normals.size()!=poses.size() || shades.size()!=faces.size())
        throw std::runtime_error("Mismatched model normals");
    for (const auto& frame:normals)
        if (frame.size()!=normals.front().size()) throw std::runtime_error("Mismatched pose normals");
    for (const auto& indices:shades)
        for (auto n:indices)
            if (n>=normals.front().size()) throw std::runtime_error("Invalid normal index");
}

size_t Model::pose(const std::string& action,int tick) const {
    if (action.empty()) return 0;
    auto it=clips.find(action);
    if (it==clips.end()) throw std::runtime_error("Unknown model animation "+action);
    auto [first,count]=it->second;
    return first+size_t(std::max(0,tick))%count;
}

size_t Model::duration(const std::string& action) const {
    if (action.empty()) return 1;
    auto it=clips.find(action);
    if (it==clips.end()) throw std::runtime_error("Unknown model animation "+action);
    return it->second.second;
}

const Model::Matrix& Model::partFrame(const std::string& name,size_t frame) const {
    auto it=partIndices.find(name);
    if (it==partIndices.end()) throw std::runtime_error("Unknown FMD part "+name);
    return transforms.at(frame).at(it->second);
}

Model::Attachment Model::attachment(const std::string& name,size_t vertex,size_t frame) const {
    if (name.empty())
        return {poses.at(frame).at(vertex),{4096,0,0,0,4096,0,0,0,4096,0,0,0}};
    const auto& matrix=partFrame(name,frame);
    return {parts.at(partIndices.at(name)).at(vertex),matrix};
}
