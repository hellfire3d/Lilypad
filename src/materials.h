#pragma once
#include "model.h"
#include "ambient_occlusion.h"
#include "world_lighting.h"
#include "material_palette.h"
#include "texture_sequence.h"
#include <unordered_map>

struct Image {
    unsigned int handle=0;
    int width=0,height=0;
    bool hitX=false,hitY=false;
    // Optional disjoint coverage for a semi-transparent PSX primitive.
    // Opaque primitives and selection use the complete RGBA image.
    unsigned solid=0,blended=0;
    const MaterialPalette* palette=nullptr;
    Image portion(bool translucent) const {
        Image result=*this;
        if (solid) result.handle=translucent?blended:solid;
        return result;
    }
};
class Materials {
    struct Sequence {
        TextureSequence timing;
        std::vector<Image> images;
    };
    fs::path root;
    std::unordered_map<std::string,Image> images;
    std::unordered_map<unsigned,MaterialPalette> palettes;
    std::unordered_map<std::string,Sequence> sequences;
    ModelLibrary& models;
    Image load(const fs::path&);
public:
    AmbientOcclusion occlusion;
    WorldLighting lighting;
    Materials(const fs::path& dir,ModelLibrary& library):root(fs::weakly_canonical(dir/"vram")),models(library){}
    Materials(const Materials&)=delete;
    ~Materials();
    enum class Usage { Image, MapFace };
    Image lookup(const std::string&, double, Usage usage=Usage::Image);
    const Model& model(const std::string& name) {return models.get(name);}
};
