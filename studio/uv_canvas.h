#pragma once
#include "scene.h"
#include <QWidget>
#include <functional>

class UVCanvas final : public QWidget {
    QImage image;
    QRect texture;
    bool dragging=false;
    QPoint offset;
    QPoint point(int index) const;
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
public:
    Face* face=nullptr;
    int current=0;
    std::function<void()> changed;
    explicit UVCanvas(QWidget* parent=nullptr);
    void setImage(QImage frame);
};
