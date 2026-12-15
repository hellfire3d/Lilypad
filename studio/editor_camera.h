#pragma once
#include "entity_tools.h"

// OpenRBX's fixed Studio camera uses studs and a 60 degree vertical field.
namespace editor_camera {
constexpr float slope=0.57735026919f; // tan(30 degrees)
constexpr float farPlane=5000.f*handles::stud;
void orbit(Camera&,float horizontal,float vertical);
void zoom(Camera&,int direction);
void fly(Camera&,Camera* goal,int forward,int right,float seconds);
void command(Camera&,unsigned id);
void frame(Camera&,const entities::Bounds&,float aspect,bool lookOnly);
bool advance(Camera& current,const Camera& goal,float seconds);
}
