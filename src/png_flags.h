#pragma once
#include <string_view>

// Lilypad's optional UV and blend chunks precede the first IDAT.
// The view points into the input so Studio can replace a chunk in place
// without decoding and re-encoding the PNG's other data.
inline std::string_view pngChunk(std::string_view png,std::string_view key) {
    if (png.substr(0,8)!="\x89PNG\r\n\x1a\n") return {};
    png.remove_prefix(8);
    while (png.size()>=12) {
        auto type=png.substr(4,4);
        size_t size=0;
        for (unsigned char byte:png.substr(0,4)) size=size*256+byte;
        if (size>png.size()-12) break;
        if (type==key) return png.substr(8,size);
        if (type=="IDAT") break;
        png.remove_prefix(size+12);
    }
    return {};
}

inline bool blendPixel(std::string_view mask,size_t i) {
    return mask.empty() || (static_cast<unsigned char>(mask[i/8]) & (1u<<(i%8)));
}
