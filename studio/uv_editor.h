#pragma once
#include "scene.h"
#include <set>

class QWidget;
bool editUVs(QWidget*,const fs::path&,Geometry&,const std::set<int>&);
