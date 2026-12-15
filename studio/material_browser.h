#pragma once
#include "texture_sequence.h"
#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>
#include <functional>

class QListWidget;
class QListWidgetItem;
class QComboBox;
class QLineEdit;
class QDoubleSpinBox;

class MaterialBrowser final : public QWidget {
    QListWidget* list;
    QComboBox *folder,*mode,*kind;
    QLineEdit* search;
    QDoubleSpinBox* radius;
    QTimer timer;
    QElapsedTimer clock;
    QString directory;
    struct Preview {
        QListWidgetItem* item;
        TextureSequence timing;
        std::vector<QIcon> icons;
        int current=-1;
    };
    std::vector<Preview> animations;
    void filter();
    void animate();
    void reload();
    void editTexture(QListWidgetItem*);
    void showEvent(QShowEvent*) override;
    void hideEvent(QHideEvent*) override;
public:
    MaterialBrowser();
    void setLevel(const QString& file);
    bool reveal(const QString& path);
    std::function<void(QString,int,double)> apply;
    std::function<void()> refreshed;
};
