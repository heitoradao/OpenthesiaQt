#include "PianoScene.h"

#include <QPainter>
#include <algorithm>

bool PianoScene::isBlack(int note) {
    switch (note % 12) {
        case 1: case 3: case 6: case 8: case 10: return true;
        default: return false;
    }
}

QPair<double, double> PianoScene::keySpan(int note) {
    int whitesBefore = 0;
    for (int n = kFirstNote; n < note; ++n)
        if (!isBlack(n)) ++whitesBefore;
    if (isBlack(note)) return {whitesBefore * kWhiteWidth - kBlackWidth / 2, kBlackWidth};
    return {whitesBefore * kWhiteWidth, kWhiteWidth};
}

PianoScene::PianoScene(QObject *parent) : QGraphicsScene(parent) {
    m_keyboard = new KeyboardItem;
    addItem(m_keyboard);
    relayout();
}

void PianoScene::setSettings(const Settings &s) {
    m_settings = s;
    relayout();
}

void PianoScene::setSong(const MidiSong *song) {
    m_song = song;
    refresh();
}

void PianoScene::setMode(Mode m) {
    m_mode = m;
    clearLive();
}

void PianoScene::setLayoutHeight(double height) {
    m_height = std::max(height, 200.0);
    relayout();
}

void PianoScene::relayout() {
    m_keyH = std::clamp(m_height * 0.22, 60.0, 220.0);
    setSceneRect(0, 0, kSceneWidth, m_height);
    m_keyboard->layoutKeys(kSceneWidth, m_keyH, m_settings.upDirection);
    m_keyboard->setPos(0, m_settings.upDirection ? 0 : m_height - m_keyH);
    setBackgroundBrush(m_settings.background);
    refresh();
}

double PianoScene::keyboardEdge() const { return m_settings.upDirection ? m_keyH : m_height - m_keyH; }

void PianoScene::setPlaybackTime(double t) {
    m_time = t;
    if (m_mode == Mode::Playback) refresh();
}

void PianoScene::setLiveTime(double t) {
    m_liveTime = t;
    if (m_mode == Mode::Live) refresh();
}

void PianoScene::liveNoteOn(int note, double t) {
    m_live.push_back({note, t, -1});
}

void PianoScene::liveNoteOff(int note, double t) {
    for (auto it = m_live.rbegin(); it != m_live.rend(); ++it) {
        if (it->note == note && it->end < 0) {
            it->end = t;
            return;
        }
    }
}

void PianoScene::clearLive() {
    m_live.clear();
    refresh();
}

void PianoScene::setUserKey(int note, bool held) {
    if (note < 0 || note > 127) return;
    m_userHeld[note] = held;
    refresh();
}

int PianoScene::visibleNoteCount() const {
    int n = 0;
    for (const NoteItem *i : m_pool)
        if (i->isVisible()) ++n;
    return n;
}

NoteItem *PianoScene::acquire(size_t index) {
    while (m_pool.size() <= index) {
        auto *item = new NoteItem;
        item->setZValue(1);
        item->setVisible(false);
        addItem(item);
        m_pool.push_back(item);
    }
    return m_pool[index];
}

// near/far are distances (scene units) from the keyboard edge, in the direction notes travel from.
bool PianoScene::place(NoteItem *item, int note, double near, double far, const QColor &color) {
    const double avail = m_height - m_keyH;
    near = std::max(near, 0.0);
    far = std::min(far, avail);
    if (far - near < 1.0) return false;
    const auto span = keySpan(note);
    const double edge = keyboardEdge();
    const double y = m_settings.upDirection ? edge + near : edge - far;
    item->setNote(QRectF(span.first + 0.5, y, span.second - 1.0, far - near), color, m_settings.noteRoundness);
    return true;
}

void PianoScene::refresh() {
    QColor pressed[128];
    const double pps = m_settings.pixelsPerSecond;
    const double avail = m_height - m_keyH;
    size_t used = 0;

    if (m_mode == Mode::Playback && m_song) {
        const auto &notes = m_song->notes;
        const double window = avail / pps;
        auto it = std::lower_bound(notes.begin(), notes.end(), m_time - m_song->maxNoteDuration,
                                   [](const NoteEvent &n, double v) { return n.start < v; });
        for (; it != notes.end() && it->start <= m_time + window; ++it) {
            if (it->end() < m_time) continue;
            const QColor c = handColor(it->note);
            if (it->start <= m_time && m_time < it->end()) pressed[it->note] = c;
            NoteItem *item = acquire(used);
            if (place(item, it->note, (it->start - m_time) * pps, (it->end() - m_time) * pps, c)) ++used;
        }
    } else if (m_mode == Mode::Live) {
        const double now = m_liveTime;
        m_live.erase(std::remove_if(m_live.begin(), m_live.end(),
                                    [&](const LiveNote &n) { return n.end >= 0 && (now - n.end) * pps > avail; }),
                     m_live.end());
        for (const LiveNote &n : m_live) {
            const QColor c = handColor(n.note);
            if (n.end < 0) pressed[n.note] = c;
            const double near = n.end < 0 ? 0 : (now - n.end) * pps;
            NoteItem *item = acquire(used);
            if (place(item, n.note, near, (now - n.start) * pps, c)) ++used;
        }
    }

    for (size_t i = 0; i < m_pool.size(); ++i) m_pool[i]->setVisible(i < used);

    for (int n = kFirstNote; n <= kLastNote; ++n) {
        QColor c = pressed[n];
        if (m_userHeld[n] && !c.isValid()) c = handColor(n);
        m_keyboard->key(n)->setPressedColor(c);
    }
}

void PianoScene::drawBackground(QPainter *p, const QRectF &rect) {
    p->fillRect(rect, m_settings.background);
    QColor line = m_settings.background.lightness() > 128 ? QColor(0, 0, 0, 30) : QColor(255, 255, 255, 18);
    p->setPen(QPen(line, 0));
    for (int n = kFirstNote; n <= kLastNote; ++n) {
        if (n % 12 != 0 && n % 12 != 5) continue;  // lines before every C and F
        const double x = keySpan(n).first;
        p->drawLine(QPointF(x, 0), QPointF(x, m_height));
    }
}
