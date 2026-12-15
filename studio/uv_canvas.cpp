#include "uv_canvas.h"
#include "texture_editor.h"
#include <QMouseEvent>
#include <QPainter>
#include <QStyle>

UVCanvas::UVCanvas(QWidget* parent):QWidget(parent) {
    int unit=style()->pixelMetric(QStyle::PM_SmallIconSize);
    setMinimumSize(16*unit,16*unit);
    setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
    setCursor(Qt::CrossCursor);
}

void UVCanvas::setImage(QImage frame) {
    image=std::move(frame);
    update();
}

QPoint UVCanvas::point(int index) const {
    const auto& c=face->corners[index];
    return texture.topLeft()+QPoint(qRound(c.u*(texture.width()-1)/255),
                                    qRound(c.v*(texture.height()-1)/255));
}

void UVCanvas::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(),palette().dark());
    if (!face || image.isNull()) {
        texture={};
        p.setPen(palette().brightText().color());
        p.drawText(rect(),Qt::AlignCenter,tr("Texture unavailable"));
        return;
    }
    int side=fontMetrics().height()+4;
    auto pix=texturePreview(image,size()-QSize(2*side,2*side),palette());
    texture=pix.rect();
    texture.moveCenter(rect().center());
    p.drawPixmap(texture.topLeft(),pix);
    QPolygon outline;
    for (int i=0;i<face->count;i++) outline<<point(face->count==4?quadLoop[i]:i);
    for (int width:{3,1}) {
        QPen pen(width==3?Qt::black:Qt::white,width);
        p.setPen(pen);
        p.drawPolygon(outline);
    }
    if (face->count==4) {
        p.setPen(QPen(Qt::black,1));
        p.drawLine(point(1),point(2));
        p.setPen(QPen(Qt::white,1,Qt::DashLine));
        p.drawLine(point(1),point(2));
    }
    for (int n=1;n<=face->count;n++) {
        int i=(current+n)%face->count;
        QRect handle(0,0,side,side);
        handle.moveCenter(point(i));
        p.setPen(palette().windowText().color());
        p.setBrush(i==current?palette().highlight():palette().base());
        p.drawRect(handle);
        p.setPen(i==current?palette().highlightedText().color():palette().text().color());
        p.drawText(handle,Qt::AlignCenter,QString::number(i));
    }
}

void UVCanvas::mousePressEvent(QMouseEvent* event) {
    if (!face || texture.isEmpty() || event->button()!=Qt::LeftButton) return;
    int radius=(fontMetrics().height()+4)/2;
    for (int n=0;n<face->count;n++) {
        int i=(current+n)%face->count;
        auto delta=event->pos()-point(i);
        if (qAbs(delta.x())>radius || qAbs(delta.y())>radius) continue;
        current=i;
        dragging=true;
        offset=delta;
        changed();
        return;
    }
}

void UVCanvas::mouseMoveEvent(QMouseEvent* event) {
    if (!dragging || !(event->buttons()&Qt::LeftButton)) return;
    auto pos=event->pos()-offset-texture.topLeft();
    auto& c=face->corners[current];
    auto byte=[](int x,int size){return qBound(0,qRound(x*255.0/(size-1)),255);};
    if (texture.width()>1) c.u=byte(pos.x(),texture.width());
    if (texture.height()>1) c.v=byte(pos.y(),texture.height());
    changed();
}

void UVCanvas::mouseReleaseEvent(QMouseEvent*) {
    dragging=false;
}
