#pragma once

struct RenderOptions {
    int occlusion=0;
    int facets=0;
    int shadows=0;
    int detail=0;
    int modelInterpolation=0; // 0 follows the level, 1 forces off, 2 forces on

    bool smoothModels(bool mesh) const {
        return modelInterpolation==0?mesh:modelInterpolation==2;
    }

    static RenderOptions load();
};
