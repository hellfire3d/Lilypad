#pragma once
#include "scene.h"
#include <QElapsedTimer>
#include <QPoint>
#include <set>

class Viewport;
class QMouseEvent;
class QKeyEvent;

class CameraNavigation {
    Viewport& view;
    QElapsedTimer elapsed;
    std::set<int> keys;
    std::optional<Camera> goal;
    std::optional<QPoint> capture;
    bool available() const;
    void wake();
    Camera& target();
public:
    explicit CameraNavigation(Viewport& v):view(v) {}
    bool advance();
    bool key(QKeyEvent*);
    void command(unsigned id);
    void beginOrbit(QMouseEvent*);
    bool orbit(QMouseEvent*);
    void endOrbit();
    void cancel();
};
