#include "PianoView.h"

#include <QResizeEvent>

PianoView::PianoView(PianoScene *scene, QWidget *parent) : QGraphicsView(scene, parent), m_scene(scene) {
    setRenderHint(QPainter::Antialiasing);
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    setAlignment(Qt::AlignLeft | Qt::AlignTop);
    setMinimumSize(520, 320);
    updateLayout();
}

void PianoView::resizeEvent(QResizeEvent *e) {
    QGraphicsView::resizeEvent(e);
    updateLayout();
}

void PianoView::updateLayout() {
    const double s = std::max(1, viewport()->width()) / PianoScene::kSceneWidth;
    resetTransform();
    scale(s, s);
    m_scene->setLayoutHeight(viewport()->height() / s);
}
