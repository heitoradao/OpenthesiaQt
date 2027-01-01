#include "MainWindow.h"

#include <QAction>
#include <QActionGroup>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QSlider>
#include <QStatusBar>
#include <QToolBar>

#include "SettingsDialog.h"

namespace {
QString formatTime(double s) {
    const int total = int(std::max(0.0, s));
    return QString("%1:%2").arg(total / 60).arg(total % 60, 2, 10, QLatin1Char('0'));
}
}  // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), m_settings(Settings::load()) {
    setWindowTitle("OpenthesiaQt");

    m_scene = new PianoScene(this);
    m_view = new PianoView(m_scene, this);
    setCentralWidget(m_view);
    buildUi();
    applySettings(m_settings);

    QString err;
    const QString font = m_settings.soundFont.isEmpty() ? SynthEngine::findDefaultSoundFont() : m_settings.soundFont;
    if (font.isEmpty())
        statusBar()->showMessage(tr("No SoundFont found: set one in Settings to hear audio"));
    else if (!m_synth.loadSoundFont(font, &err))
        statusBar()->showMessage(err);
    if (!m_synth.startAudio(&err)) statusBar()->showMessage(err);

    connect(m_scene, &PianoScene::keyEvent, this, [this](bool on, int note) { userNote(on, note, 100); });
    connect(&m_input, &MidiInput::noteEvent, this, &MainWindow::userNote);
    connect(&m_transport, &Transport::positionChanged, this, &MainWindow::onPositionChanged);
    connect(&m_transport, &Transport::seeked, this, &MainWindow::onSeeked);
    connect(&m_transport, &Transport::stateChanged, this, [this](bool playing) {
        m_playPause->setText(playing ? tr("⏸ Pause") : tr("▶ Play"));
        if (!playing) m_synth.allNotesOff();
    });

    m_frame.setTimerType(Qt::PreciseTimer);
    m_frame.setInterval(8);
    connect(&m_frame, &QTimer::timeout, this, &MainWindow::onFrame);
    m_frame.start();
    m_liveClock.start();
    refreshInputs();
    resize(1200, 760);
}

MainWindow::~MainWindow() { m_input.close(); }

void MainWindow::buildUi() {
    auto *bar = addToolBar(tr("Main"));
    bar->setMovable(false);

    auto *open = bar->addAction(tr("Open MIDI…"), this, &MainWindow::onOpen);
    open->setShortcut(QKeySequence::Open);

    m_playPause = bar->addAction(tr("▶ Play"), &m_transport, &Transport::toggle);
    m_playPause->setShortcut(Qt::Key_Space);
    m_stop = bar->addAction(tr("⏹ Stop"), &m_transport, &Transport::stop);

    m_seek = new QSlider(Qt::Horizontal);
    m_seek->setMinimumWidth(240);
    m_seek->setRange(0, 0);
    connect(m_seek, &QSlider::valueChanged, this, &MainWindow::onSeekSlider);
    bar->addWidget(m_seek);
    m_timeLabel = new QLabel("0:00 / 0:00");
    bar->addWidget(m_timeLabel);

    bar->addWidget(new QLabel(tr(" Speed ")));
    m_speed = new QDoubleSpinBox;
    m_speed->setRange(0.25, 2.0);
    m_speed->setSingleStep(0.25);
    m_speed->setValue(1.0);
    m_speed->setSuffix("x");
    connect(m_speed, &QDoubleSpinBox::valueChanged, &m_transport, &Transport::setSpeed);
    bar->addWidget(m_speed);
    bar->addSeparator();

    m_playback = bar->addAction(tr("Playback"));
    m_live = bar->addAction(tr("Play mode"));
    for (QAction *a : {m_playback, m_live}) a->setCheckable(true);
    auto *group = new QActionGroup(this);
    group->addAction(m_playback);
    group->addAction(m_live);
    m_playback->setChecked(true);
    connect(m_live, &QAction::toggled, this, &MainWindow::onModeChanged);

    m_record = bar->addAction(tr("⏺ Record"));
    m_record->setCheckable(true);
    m_record->setEnabled(false);
    connect(m_record, &QAction::toggled, this, &MainWindow::onRecordToggled);
    bar->addSeparator();

    bar->addWidget(new QLabel(tr(" MIDI in ")));
    m_inputs = new QComboBox;
    m_inputs->setMinimumWidth(180);
    connect(m_inputs, &QComboBox::activated, this, &MainWindow::onInputChosen);
    bar->addWidget(m_inputs);
    bar->addAction(tr("↻"), this, &MainWindow::refreshInputs)->setToolTip(tr("Rescan MIDI devices"));
    bar->addSeparator();
    bar->addAction(tr("Settings…"), this, &MainWindow::onSettings);
}

void MainWindow::applySettings(const Settings &s) {
    m_settings = s;
    m_scene->setSettings(s);
}

bool MainWindow::openMidi(const QString &path) {
    MidiSong song;
    QString err;
    if (!MidiFile::load(path, song, &err)) {
        QMessageBox::warning(this, tr("Open MIDI"), tr("Could not open %1:\n%2").arg(path, err));
        return false;
    }
    m_playback->setChecked(true);
    m_transport.pause();
    m_song = std::move(song);
    m_hasSong = true;
    m_scene->setSong(&m_song);
    m_transport.setDuration(m_song.duration);
    m_seek->setRange(0, int(m_song.duration * 1000));
    setWindowTitle(QString("OpenthesiaQt - %1").arg(QFileInfo(path).fileName()));
    statusBar()->showMessage(tr("%1 notes, %2").arg(m_song.notes.size()).arg(formatTime(m_song.duration)), 5000);
    updateTimeLabel();
    return true;
}

void MainWindow::onOpen() {
    const QString path = QFileDialog::getOpenFileName(this, tr("Open MIDI"), {}, tr("MIDI files (*.mid *.midi)"));
    if (!path.isEmpty()) openMidi(path);
}

void MainWindow::onFrame() {
    if (liveMode()) {
        m_scene->setLiveTime(m_liveClock.nsecsElapsed() / 1e9);
    } else {
        m_transport.tick();
    }
}

void MainWindow::onModeChanged() {
    const bool live = m_live->isChecked();
    if (live) {
        m_transport.pause();
        m_liveClock.restart();
    } else if (m_record->isChecked()) {
        m_record->setChecked(false);
    }
    m_scene->setMode(live ? PianoScene::Mode::Live : PianoScene::Mode::Playback);
    m_scene->setPlaybackTime(m_transport.position());
    m_record->setEnabled(live);
    m_playPause->setEnabled(!live);
    m_stop->setEnabled(!live);
    m_seek->setEnabled(!live);
    m_speed->setEnabled(!live);
}

void MainWindow::onSeekSlider(int value) { m_transport.seek(value / 1000.0); }

void MainWindow::onPositionChanged(double t) {
    m_scene->setPlaybackTime(t);
    {
        QSignalBlocker block(m_seek);
        m_seek->setValue(int(std::max(0.0, t) * 1000));
    }
    updateTimeLabel();
    if (m_hasSong && m_transport.playing()) {
        while (m_eventIndex < m_song.events.size() && m_song.events[m_eventIndex].time <= t)
            dispatch(m_song.events[m_eventIndex++]);
    }
}

void MainWindow::onSeeked(double t) { resyncScheduler(t); }

void MainWindow::resyncScheduler(double position) {
    m_synth.allNotesOff();
    m_eventIndex = 0;
    if (!m_hasSong) return;
    // Replay program/controller state up to the new position without sounding notes.
    while (m_eventIndex < m_song.events.size() && m_song.events[m_eventIndex].time <= position) {
        const ChannelEvent &e = m_song.events[m_eventIndex++];
        const uint8_t type = e.status & 0xF0;
        if (type != 0x80 && type != 0x90) dispatch(e);
    }
}

void MainWindow::dispatch(const ChannelEvent &e) {
    const int ch = e.status & 0x0F;
    switch (e.status & 0xF0) {
        case 0x90:
            if (e.d2 > 0) {
                m_synth.noteOn(ch, e.d1, e.d2);
                break;
            }
            [[fallthrough]];
        case 0x80: m_synth.noteOff(ch, e.d1); break;
        case 0xB0: m_synth.controlChange(ch, e.d1, e.d2); break;
        case 0xC0: m_synth.programChange(ch, e.d1); break;
        case 0xE0: m_synth.pitchBend(ch, e.d1 | (e.d2 << 7)); break;
        default: break;
    }
}

void MainWindow::userNote(bool on, int note, int velocity) {
    if (on) {
        m_synth.noteOn(0, note, velocity);
    } else {
        m_synth.noteOff(0, note);
    }
    if (note < PianoScene::kFirstNote || note > PianoScene::kLastNote) {
        return;
    }

    m_scene->setUserKey(note, on);
    if (liveMode()) {
        const double now = m_liveClock.nsecsElapsed() / 1e9;
        on ? m_scene->liveNoteOn(note, now) : m_scene->liveNoteOff(note, now);
        m_recorder.add(on, note, velocity);
    }
}

void MainWindow::onRecordToggled(bool on) {
    if (on) {
        m_recorder.start();
        statusBar()->showMessage(tr("Recording… play some notes"));
    } else {
        m_recorder.stop();
        saveRecording();
    }
}

void MainWindow::saveRecording() {
    if (m_recorder.events().empty()) {
        statusBar()->showMessage(tr("Nothing recorded"), 5000);
        return;
    }
    QString path = QFileDialog::getSaveFileName(this, tr("Save recording"), "recording.mid", tr("MIDI files (*.mid)"));
    if (path.isEmpty()) return;
    if (QFileInfo(path).suffix().isEmpty()) path += ".mid";
    QString err;
    if (MidiWriter::save(path, m_recorder.events(), &err)) {
        statusBar()->showMessage(tr("Saved %1").arg(path), 5000);
    } else {
        QMessageBox::warning(this, tr("Save recording"), err);
    }
}

void MainWindow::onSettings() {
    SettingsDialog dlg(m_settings, this);
    if (dlg.exec() != QDialog::Accepted) return;
    const Settings s = dlg.result();
    const bool fontChanged = s.soundFont != m_settings.soundFont;
    Settings merged = s;
    merged.midiInput = m_settings.midiInput;
    applySettings(merged);
    merged.save();
    if (fontChanged) {
        const QString font = s.soundFont.isEmpty() ? SynthEngine::findDefaultSoundFont() : s.soundFont;
        QString err;
        if (!font.isEmpty() && !m_synth.loadSoundFont(font, &err)) QMessageBox::warning(this, tr("SoundFont"), err);
    }
}

void MainWindow::refreshInputs() {
    const QStringList ports = m_input.ports();
    m_inputs->clear();
    m_inputs->addItem(tr("None"));
    m_inputs->addItems(ports);
    const int saved = ports.indexOf(m_settings.midiInput);
    if (saved >= 0) {
        m_inputs->setCurrentIndex(saved + 1);
        onInputChosen(saved + 1);
    } else {
        m_inputs->setCurrentIndex(0);
    }
}

void MainWindow::onInputChosen(int index) {
    m_input.close();
    if (index <= 0) {
        m_settings.midiInput.clear();
    } else {
        QString err;
        if (m_input.open(index - 1, &err)) {
            m_settings.midiInput = m_inputs->itemText(index);
            statusBar()->showMessage(tr("MIDI input: %1").arg(m_settings.midiInput), 5000);
        } else {
            statusBar()->showMessage(err);
            m_inputs->setCurrentIndex(0);
            m_settings.midiInput.clear();
        }
    }
    m_settings.save();
}

void MainWindow::updateTimeLabel() {
    m_timeLabel->setText(QString("%1 / %2").arg(formatTime(m_transport.position()), formatTime(m_transport.duration())));
}
