#pragma once
#include "document.h"

struct TextureSequence {
    struct Frame { int end; fs::path path; };
    std::vector<Frame> frames;
    int duration=0;
    size_t index(double tick) const;
    static TextureSequence read(const fs::path& root,const fs::path& file);
};
