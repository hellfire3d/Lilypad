#pragma once
#include <functional>

class TreeWidget;
TreeWidget* createExplorerTree(std::function<bool(int target,bool preview)>);
