#include "PianoItems.h"

#include <QGraphicsSceneMouseEvent>
#include <QPainter>
#include <algorithm>

#include "PianoScene.h"

NoteItem::NoteItem(QGraphicsItem *parent) : QGraphicsItem(parent) { setAcceptedMouseButtons(Qt::NoButton); }

void NoteItem::setNote(const QRectF &rect, const QColor &color, double radius) {
    if (rect.size() != QSizeF(m_w, m_h)) prepareGeometryChange();
    m_w = rect.width();
    m_h = rect.height();
    m_color = color;
    m_radius = radius;
    setPos(rect.topLeft());
    update();
}

void NoteItem::paint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *) {
    const double r = std::min({m_radius, m_w / 2, m_h / 2});
    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(QPen(m_color.darker(150), 1));
    p->setBrush(m_color);
    p->drawRoundedRect(boundingRect().adjusted(0.5, 0.5, -0.5, -0.5), r, r);
}

PianoKeyItem::PianoKeyItem(int note, double width, QGraphicsItem *parent)
    : QGraphicsItem(parent), m_note(note), m_black(PianoScene::isBlack(note)), m_w(width) {
    setZValue(m_black ? 1 : 0);  // black keys sit above white ones so they get clicks first
}

void PianoKeyItem::setPressedColor(const QColor &c) {
    if (c == m_pressed && c.isValid() == m_pressed.isValid()) return;
    m_pressed = c;
    update();
}

void PianoKeyItem::paint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *) {
    const QRectF r = boundingRect();
    if (m_black) {
        p->setPen(Qt::NoPen);
        p->setBrush(m_pressed.isValid() ? m_pressed.darker(130) : QColor("#141414"));
        p->drawRoundedRect(r, 2, 2);
    } else {
        p->setPen(QPen(QColor("#6b6b6b"), 0.6));
        p->setBrush(m_pressed.isValid() ? m_pressed.lighter(115) : QColor("#f4f4f4"));
        p->drawRect(r);
    }
}

void PianoKeyItem::mousePressEvent(QGraphicsSceneMouseEvent *e) {
    if (e->button() != Qt::LeftButton) return;
    e->accept();
    if (auto *s = qobject_cast<PianoScene *>(scene())) emit s->keyEvent(true, m_note);
}

void PianoKeyItem::mouseReleaseEvent(QGraphicsSceneMouseEvent *e) {
    if (e->button() != Qt::LeftButton) return;
    e->accept();
    if (auto *s = qobject_cast<PianoScene *>(scene())) emit s->keyEvent(false, m_note);
}

KeyboardItem::KeyboardItem() {
    setZValue(10);  // above all note bars so notes disappear behind the keys
    m_strip = new QGraphicsRectItem(this);
    m_strip->setPen(Qt::NoPen);
    m_strip->setBrush(QColor("#c0392b"));
    m_strip->setZValue(5);
    for (int n = PianoScene::kFirstNote; n <= PianoScene::kLastNote; ++n) {
        const auto span = PianoScene::keySpan(n);
        m_keys[n] = new PianoKeyItem(n, span.second, this);
        m_keys[n]->setPos(span.first, 0);
    }
}

void KeyboardItem::layoutKeys(double width, double keyHeight, bool flipped) {
    prepareGeometryChange();
    m_width = width;
    m_height = keyHeight;
    for (int n = PianoScene::kFirstNote; n <= PianoScene::kLastNote; ++n) {
        PianoKeyItem *k = m_keys[n];
        const double h = k->isBlack() ? keyHeight * 0.62 : keyHeight;
        k->setSize(h);
        k->setPos(k->x(), (k->isBlack() && flipped) ? keyHeight - h : 0);
    }
    m_strip->setRect(0, flipped ? keyHeight - 3 : 0, width, 3);
    update();
}

void KeyboardItem::paint(QPainter *, const QStyleOptionGraphicsItem *, QWidget *) {}
