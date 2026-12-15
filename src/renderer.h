#pragma once
#include "materials.h"
#include "scene.h"
void renderGui(Materials&,const Frame&,int width,int height);
using PickColor=void(*)(int index);
void renderModels(Materials&,const Frame&,PickColor,bool translucent,bool behind=false,bool shadow=false);
Vec spriteHalfSize(Image,float distance,float scale,bool worldSize,std::optional<float> depthOffset);
enum class SpritePass { Particles, Pickups };
void renderSprites(Materials&,const Frame&,const float* modelView,PickColor,SpritePass);
void renderRibbons(Materials&,const Frame&,const float* modelView);
void renderQuads(Materials&,const Frame&,const float* modelView,QuadLayer);

void renderWorld(Materials&,const Geometry&,const Frame&,int width,int height,
                 bool wireframe=false,PickColor pick=nullptr);
void render(Materials&,const Geometry&,const Frame&,int width,int height);
