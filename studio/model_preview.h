#pragma once
#include "renderer.h"
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QPixmap>

// Independent GL state and textures keep previews out of the level viewport.
class ModelPreview {
    QOpenGLContext context;
    QOffscreenSurface surface;
    std::unique_ptr<Materials> materials;
    std::unique_ptr<QOpenGLFramebufferObject> buffer;
    Frame frame{};
    QString current,action;
    void fit(const Model&,const std::string&);
public:
    ModelPreview(ModelLibrary&,const Frame&,QColor background);
    ~ModelPreview();
    QPixmap draw(QString path,QString clip,int tick,int size,float yaw,float pitch);
};
