#pragma once

#include <QElapsedTimer>
#include <QMainWindow>
#include <QTimer>

#include "MidiFile.h"
#include "MidiInput.h"
#include "MidiRecorder.h"
#include "PianoScene.h"
#include "PianoView.h"
#include "Settings.h"
#include "SynthEngine.h"
#include "Transport.h"

class QAction;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QSlider;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    bool openMidi(const QString &path);

    // Exposed for tests.
    PianoScene *scene() { return m_scene; }
    Transport *transport() { return &m_transport; }
    SynthEngine *synth() { return &m_synth; }
    bool liveMode() const { return m_live->isChecked(); }
    void userNote(bool on, int note, int velocity);

private slots:
    void onFrame();
    void onOpen();
    void onModeChanged();
    void onSeekSlider(int value);
    void onPositionChanged(double t);
    void onSeeked(double t);
    void onRecordToggled(bool on);
    void onSettings();
    void onInputChosen(int index);
    void refreshInputs();

private:
    void buildUi();
    void applySettings(const Settings &s);
    void resyncScheduler(double position);
    void dispatch(const ChannelEvent &e);
    void saveRecording();
    void updateTimeLabel();

    Settings m_settings;
    MidiSong m_song;
    bool m_hasSong = false;
    size_t m_eventIndex = 0;

    SynthEngine m_synth;
    Transport m_transport;
    MidiInput m_input;
    MidiRecorder m_recorder;
    QTimer m_frame;
    QElapsedTimer m_liveClock;

    PianoScene *m_scene;
    PianoView *m_view;
    QAction *m_playPause, *m_stop, *m_playback, *m_live, *m_record;
    QSlider *m_seek;
    QLabel *m_timeLabel;
    QDoubleSpinBox *m_speed;
    QComboBox *m_inputs;
    bool m_seekDragging = false;
};
