#include "materials.h"
#include "png_flags.h"
#include <windows.h>
#include <GL/gl.h>
#include <stb_image.h>
#include <stdexcept>
#include <string_view>
#include <memory>

namespace {
unsigned upload(const Image& image,const unsigned char* pixels) {
    unsigned handle;
    glGenTextures(1,&handle);
    glBindTexture(GL_TEXTURE_2D,handle);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F); // GL_CLAMP_TO_EDGE
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,image.width,image.height,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    return handle;
}
}

Materials::~Materials() {
    for (const auto& [name,image]:images) {
        unsigned handles[]={image.handle,image.solid,image.blended};
        glDeleteTextures(3,handles);
    }
}
Image Materials::load(const fs::path& name) {
    if (name.extension()!=".png") throw std::runtime_error("Expected a PNG frame");
    auto& image=images[name.generic_string()];
    if (!image.handle) {
        auto bytes=readFile(name);
        auto* pixels=stbi_load_from_memory(reinterpret_cast<const unsigned char*>(bytes.data()),
                                          int(bytes.size()),&image.width,&image.height,nullptr,4);
        if (!pixels) throw std::runtime_error("Invalid PNG: "+name.generic_string());
        std::unique_ptr<unsigned char,decltype(&stbi_image_free)> storage(pixels,stbi_image_free);
        auto edges=pngChunk(bytes,"lpUV");
        auto hit=edges.size()==1?edges.front():0;
        image.hitX=hit&1;
        image.hitY=hit&2;
        auto mask=pngChunk(bytes,"lpST");
        size_t count=size_t(image.width)*image.height;
        if (!mask.empty() && mask.size()!=(count+7)/8)
            throw std::runtime_error("Incorrect lpST mask size in "+name.generic_string());
        image.handle=upload(image,pixels);
        image.palette=&palettes.emplace(image.handle,materialPalette(pixels,count)).first->second;
        if (!mask.empty()) {
            // Complementary alpha masks let the existing fixed-function
            // depth and blend passes draw each visible texel exactly once.
            std::vector<unsigned char> solid(pixels,pixels+count*4);
            for (size_t i=0;i<count;++i) {
                bool stp=blendPixel(mask,i);
                (stp?solid.data():pixels)[4*i+3]=0;
            }
            image.solid=upload(image,solid.data());
            image.blended=upload(image,pixels);
        }
    }
    return image;
}
Image Materials::lookup(const std::string& name,double tick,Usage usage) {
    if (name.empty() || name=="-") return {};
    auto it=sequences.find(name);
    if (it==sequences.end()) {
        Sequence seq;
        seq.timing=TextureSequence::read(root,fs::u8path(name));
        for (auto& frame:seq.timing.frames) seq.images.push_back(load(frame.path));
        it=sequences.emplace(name,std::move(seq)).first;
    }
    const auto& seq=it->second;
    auto image=seq.images[seq.timing.index(tick)];
    if (usage==Usage::MapFace) {
        // ResolveMapPolys resolves texel offsets once, before MAP_ANIM
        // changes the page and CLUT. Later cels may have different HIT bits.
        const auto& base=seq.images.front();
        image.hitX=base.hitX;
        image.hitY=base.hitY;
    }
    return image;
}
