#pragma once
#include "scene.h"

class Model {
    using Parts=std::vector<std::vector<Vec>>;
    Parts parts,partNormals;
    std::map<std::string,size_t> partIndices;
    std::vector<std::vector<std::array<int,12>>> transforms;
    std::vector<std::vector<Vec>> poses;
    std::vector<std::vector<Vec>> normals;
    std::map<std::string,std::pair<size_t,size_t>> clips;
public:
    struct Sample {std::vector<Vec> vertices,normals;};
    using Matrix=std::array<int,12>;
    static Matrix scaled(Matrix matrix,float scale);
    static Vec transform(const Matrix& matrix,Vec local,bool direction);
    Sample interpolate(size_t from,size_t to,float fraction,const std::vector<float>& scales) const;
    std::vector<Face> faces;
    std::vector<size_t> vertexParts;
    bool hasTranslucency=false;
    std::vector<std::array<size_t,4>> shades;
    explicit Model(const fs::path& file);
    size_t duration(const std::string& action) const;
    const auto& actions() const {return clips;}
    const auto& namedParts() const {return partIndices;}
    struct Attachment {
        Vec vertex;
        std::array<int,12> transform;
    };
    Attachment attachment(const std::string& part,size_t vertex,size_t pose) const;
    const Matrix& partFrame(const std::string& part,size_t pose) const;
    size_t pose(const std::string& action,int tick) const;
    const std::vector<Vec>& vertices(size_t i) const { return poses[i]; }
    const std::vector<Vec>& directions(size_t i) const { return normals[i]; }
};

class ModelLibrary {
    fs::path root;
    std::map<std::string,Model> models;
public:
    explicit ModelLibrary(const fs::path& dir):root(fs::weakly_canonical(dir/"models")) {}
    fs::path directory() const { return root.parent_path(); }
    const Model& get(const std::string& name);
    void pushQueries(lua_State*);
};
