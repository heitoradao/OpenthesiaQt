#pragma once

#include <QGraphicsView>

#include "PianoScene.h"

// Scales the scene to the window width and gives the scene the matching height.
class PianoView : public QGraphicsView {
    Q_OBJECT
public:
    explicit PianoView(PianoScene *scene, QWidget *parent = nullptr);

protected:
    void resizeEvent(QResizeEvent *e) override;

private:
    void updateLayout();
    PianoScene *m_scene;
};
