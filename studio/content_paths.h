#pragma once
#include "content_root.h"
#include <QDir>
#include <QFileInfo>

inline QString projectDirectory(const QString& scene) {
    auto path=QFileInfo(scene).absoluteFilePath().toStdWString();
    return QDir::fromNativeSeparators(QString::fromStdWString(contentRoot(path).wstring()));
}
