#pragma once
#include "document.h"
#include <QImage>

class MaskFile {
    fs::path path;
    std::string original;
public:
    QImage image;
    std::string bits;
    explicit MaskFile(const fs::path&);
    void save() const;
};
