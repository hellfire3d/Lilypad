#pragma once
#include "document.h"
#include <QString>

class Inspector;
class Viewport;
bool actionChoices(Inspector&,Viewport&,const Document&,const std::vector<int>&,QString,bool mixed);
