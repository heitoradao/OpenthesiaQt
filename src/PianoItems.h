#pragma once

#include <QBrush>
#include <QColor>
#include <QGraphicsItem>
#include <QGraphicsRectItem>

// Rounded bar representing one note (playback or live). Geometry is driven by PianoScene.
class NoteItem : public QGraphicsItem {
public:
    explicit NoteItem(QGraphicsItem *parent = nullptr);

    void setNote(const QRectF &rect, const QColor &color, double radius);
    QRectF boundingRect() const override { return QRectF(0, 0, m_w, m_h); }
    void paint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *) override;

private:
    double m_w = 0, m_h = 0, m_radius = 0;
    QColor m_color;
};

// One piano key; lights up with the colour of the note that is currently sounding.
class PianoKeyItem : public QGraphicsItem {
public:
    PianoKeyItem(int note, double width, QGraphicsItem *parent = nullptr);

    int note() const { return m_note; }
    bool isBlack() const { return m_black; }
    void setSize(double height) {
        prepareGeometryChange();
        m_h = height;
    }
    void setPressedColor(const QColor &c);

    QRectF boundingRect() const override { return QRectF(0, 0, m_w, m_h); }
    void paint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *) override;

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *e) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *e) override;

private:
    int m_note;
    bool m_black;
    double m_w, m_h = 0;
    QColor m_pressed;  // invalid = released
};

// Container for the keys plus the accent strip along the edge where notes arrive.
class KeyboardItem : public QGraphicsItem {
public:
    KeyboardItem();

    void layoutKeys(double width, double keyHeight, bool flipped);
    PianoKeyItem *key(int note) const { return m_keys[note]; }

    QRectF boundingRect() const override { return QRectF(0, 0, m_width, m_height); }
    void paint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *) override;

private:
    PianoKeyItem *m_keys[128] = {};
    QGraphicsRectItem *m_strip;
    double m_width = 0, m_height = 0;
};
