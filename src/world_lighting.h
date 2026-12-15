#pragma once
#include "render_options.h"
#include <functional>
#include <memory>

struct Frame;
struct Image;

class WorldLighting {
    struct Pipeline;
    std::unique_ptr<Pipeline> pipeline;
    bool active=false;
public:
    RenderOptions options=RenderOptions::load();
    WorldLighting();
    ~WorldLighting();
    void prepare(const Frame&,const float* view,const std::function<void()>& casters);
    void begin();
    void surface(const Image&,bool receiveShadows=true);
    void end();
    bool faceted() const {return active && options.facets;}
};
