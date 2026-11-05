#pragma once

#include <QGraphicsScene>
#include <memory>
#include <vector>

#include "MidiFile.h"
#include "PianoItems.h"
#include "Settings.h"

class PianoScene : public QGraphicsScene {
    Q_OBJECT
public:
    enum class Mode { Playback, Live };

    static constexpr int kFirstNote = 21;  // A0
    static constexpr int kLastNote = 108;  // C8
    static constexpr int kWhiteKeys = 52;
    static constexpr double kWhiteWidth = 20;
    static constexpr double kBlackWidth = 12;
    static constexpr double kSceneWidth = kWhiteKeys * kWhiteWidth;

    static bool isBlack(int note);
    // Horizontal span (x, width) of a key in scene units.
    static QPair<double, double> keySpan(int note);

    explicit PianoScene(QObject *parent = nullptr);

    void setSettings(const Settings &s);
    void setSong(const MidiSong *song);  // not owned
    void setMode(Mode m);
    void setLayoutHeight(double height);

    void setPlaybackTime(double t);

    void setLiveTime(double t);
    void liveNoteOn(int note, double t);
    void liveNoteOff(int note, double t);
    void clearLive();

    // Highlights a key pressed by the user (mouse or MIDI device) independently of the song.
    void setUserKey(int note, bool held);

    // Number of note bars currently visible (for tests and diagnostics).
    int visibleNoteCount() const;
    double keyboardHeight() const { return m_keyH; }
    double keyboardEdge() const;
    KeyboardItem *keyboard() const { return m_keyboard; }

signals:
    void keyEvent(bool pressed, int note);

protected:
    void drawBackground(QPainter *p, const QRectF &rect) override;

private:
    friend class PianoKeyItem;
    struct LiveNote {
        int note;
        double start;
        double end;  // < 0 while held
    };

    void relayout();
    void refresh();
    QColor handColor(int note) const { return note < 60 ? m_settings.leftHand : m_settings.rightHand; }
    NoteItem *acquire(size_t index);
    bool place(NoteItem *item, int note, double near, double far, const QColor &color);

    Settings m_settings;
    const MidiSong *m_song = nullptr;
    Mode m_mode = Mode::Playback;
    double m_height = 600;
    double m_keyH = 120;
    double m_time = 0;
    double m_liveTime = 0;
    KeyboardItem *m_keyboard;
    std::vector<NoteItem *> m_pool;
    std::vector<LiveNote> m_live;
    bool m_userHeld[128] = {};
};
