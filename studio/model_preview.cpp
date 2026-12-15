#include "model_preview.h"
#include <QVector3D>
#include <algorithm>
#include <cmath>

ModelPreview::ModelPreview(ModelLibrary& models,const Frame& scene,QColor background) {
    context.setFormat(QSurfaceFormat::defaultFormat());
    if (!context.create()) throw std::runtime_error("Could not create the model preview context.");
    surface.setFormat(context.format());
    surface.create();
    if (!surface.isValid()) throw std::runtime_error("Could not create the model preview surface.");
    materials=std::make_unique<Materials>(models.directory(),models);
    materials->lighting.options={};
    frame.clear={float(background.red()),float(background.green()),float(background.blue())};
    frame.lightColor=scene.lightColor;
    frame.lightDirection=scene.lightDirection;
    Mesh mesh{};
    mesh.visible=true;
    mesh.scale=1;
    mesh.ambient=scene.ambient;
    mesh.axes={Vec{4096,0,0},Vec{0,4096,0},Vec{0,0,4096}};
    frame.meshes.push_back(mesh);
}

ModelPreview::~ModelPreview() {
    context.makeCurrent(&surface);
    materials.reset();
    buffer.reset();
    context.doneCurrent();
}

// Use one bounding sphere for the whole clip so the camera stays still.
void ModelPreview::fit(const Model& model,const std::string& clip) {
    auto first=model.pose(clip,0),end=first+model.duration(clip);
    QVector3D lo,hi;
    bool empty=true;
    for (auto i=first;i<end;++i) for (auto p:model.vertices(i)) {
        QVector3D v(p.x,p.y,p.z);
        if (empty) {lo=hi=v;empty=false;}
        for (int k=0;k<3;++k) {
            lo[k]=std::min(lo[k],v[k]);
            hi[k]=std::max(hi[k],v[k]);
        }
    }
    if (empty) throw std::runtime_error("Model contains no vertices.");
    auto center=(lo+hi)*.5f;
    frame.camera.position={center.x(),center.y(),center.z()};
    float radius=0;
    for (auto i=first;i<end;++i) for (auto p:model.vertices(i))
        radius=std::max(radius,(QVector3D(p.x,p.y,p.z)-center).length());
    frame.camera.distance=std::max(16+radius,radius*std::hypot(256.f,120.f)/120.f);
}

QPixmap ModelPreview::draw(QString path,QString clip,int tick,int size,float yaw,float pitch) {
    if (!context.makeCurrent(&surface)) throw std::runtime_error("Preview context unavailable.");
    struct Release {QOpenGLContext& gl; ~Release(){gl.doneCurrent();}} release{context};
    if (!buffer || buffer->width()!=size)
        buffer=std::make_unique<QOpenGLFramebufferObject>(size,size,QOpenGLFramebufferObject::Depth);
    if (!buffer->bind()) throw std::runtime_error("Could not bind the model preview buffer.");
    auto& mesh=frame.meshes.front();
    mesh.model=path.toStdString();
    mesh.animation=clip.toStdString();
    if (path!=current || clip!=action) {
        fit(materials->model(mesh.model),mesh.animation);
        current=path;
        action=clip;
    }
    mesh.time=tick;
    mesh.imageTick=tick;
    frame.camera.yaw=yaw;
    frame.camera.pitch=pitch;
    renderWorld(*materials,{},frame,size,size);
    return QPixmap::fromImage(buffer->toImage());
}
