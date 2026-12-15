#pragma once
#include <memory>

// Owned by one GL context. No shader or depth allocation when disabled.
class AmbientOcclusion {
    struct Pass;
    std::unique_ptr<Pass> pass;
    bool failed=false;
public:
    AmbientOcclusion();
    ~AmbientOcclusion();
    void apply(int width,int height,int strength);
};
