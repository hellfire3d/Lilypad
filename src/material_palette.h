#pragma once
#include "scene.h"

// Four representative colours retain markings on otherwise flat surfaces.
using MaterialPalette=std::array<Vec,4>;
MaterialPalette materialPalette(const unsigned char* pixels,size_t count);
