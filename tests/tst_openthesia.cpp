#include <QGraphicsView>
#include <QImage>
#include <QPainter>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include "MainWindow.h"
#include "MidiFile.h"
#include "MidiRecorder.h"
#include "PianoScene.h"
#include "Transport.h"

namespace {

// 480 PPQ; tempo 500000 us/qn at tick 0, 250000 at tick 480 (second beat is twice as fast).
// Track uses running status for the second note-on.
QByteArray tempoChangeFile() {
    QByteArray trk;
    auto add = [&](std::initializer_list<int> bytes) {
        for (int b : bytes) trk.append(char(b));
    };
    add({0x00, 0xFF, 0x51, 0x03, 0x07, 0xA1, 0x20});  // tempo 500000
    add({0x00, 0x90, 60, 100});                        // C4 on @0
    add({0x83, 0x60, 0x80, 60, 0});                    // C4 off @480 (delta 480 = 0x83 0x60)
    add({0x00, 0xFF, 0x51, 0x03, 0x03, 0xD0, 0x90});   // tempo 250000 @480
    add({0x00, 0x90, 64, 90});                         // E4 on @480
    add({0x83, 0x60, 0x90, 64, 0});                    // E4 off (note-on vel 0) @960
    add({0x00, 0xFF, 0x2F, 0x00});

    QByteArray f("MThd", 4);
    f.append(QByteArray::fromHex("00000006" "0001" "0001" "01E0"));
    f.append("MTrk", 4);
    const uint32_t n = trk.size();
    f.append(char(n >> 24)).append(char(n >> 16)).append(char(n >> 8)).append(char(n));
    f.append(trk);
    return f;
}

NoteItem *findVisibleNote(PianoScene &s, int note) {
    const auto span = PianoScene::keySpan(note);
    for (QGraphicsItem *it : s.items())
        if (auto *n = dynamic_cast<NoteItem *>(it))
            if (n->isVisible() && qAbs(n->x() - (span.first + 0.5)) < 0.01) return n;
    return nullptr;
}

}  // namespace

class OpenthesiaTests : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

    void parsesTempoChangeAndRunningStatus() {
        MidiSong song;
        QString err;
        QVERIFY2(MidiFile::parse(tempoChangeFile(), song, &err), qPrintable(err));
        QCOMPARE(song.notes.size(), size_t(2));
        QCOMPARE(song.notes[0].note, 60);
        QVERIFY(qAbs(song.notes[0].start - 0.0) < 1e-9);
        QVERIFY(qAbs(song.notes[0].duration - 0.5) < 1e-9);  // 480 ticks @ 500000 us/qn
        QCOMPARE(song.notes[1].note, 64);
        QVERIFY(qAbs(song.notes[1].start - 0.5) < 1e-9);
        QVERIFY(qAbs(song.notes[1].duration - 0.25) < 1e-9);  // 480 ticks @ 250000 us/qn
        QVERIFY(qAbs(song.duration - 0.75) < 1e-9);
    }

    void rejectsGarbage() {
        MidiSong song;
        QString err;
        QVERIFY(!MidiFile::parse("not a midi file", song, &err));
        QVERIFY(!err.isEmpty());
    }

    void writerRoundTrips() {
        std::vector<RecordedEvent> ev = {{0.0, true, 60, 100}, {0.5, false, 60, 0}, {0.5, true, 62, 80}, {1.25, false, 62, 0}};
        MidiSong song;
        QVERIFY(MidiFile::parse(MidiWriter::build(ev), song));
        QCOMPARE(song.notes.size(), size_t(2));
        QVERIFY(qAbs(song.notes[0].duration - 0.5) < 1e-3);
        QVERIFY(qAbs(song.notes[1].start - 0.5) < 1e-3);
        QVERIFY(qAbs(song.notes[1].duration - 0.75) < 1e-3);
        QCOMPARE(song.notes[1].velocity, 80);
    }

    void recorderReleasesHeldNotes() {
        MidiRecorder rec;
        rec.start();
        rec.add(true, 60, 90);
        rec.stop();
        QCOMPARE(rec.events().size(), size_t(2));
        QVERIFY(!rec.events().back().on);
        MidiSong song;
        QVERIFY(MidiFile::parse(MidiWriter::build(rec.events()), song));
        QCOMPARE(song.notes.size(), size_t(1));
    }

    void keyLayout() {
        QVERIFY(!PianoScene::isBlack(60));
        QVERIFY(PianoScene::isBlack(61));
        QCOMPARE(PianoScene::keySpan(21).first, 0.0);  // A0 is the first white key
        QCOMPARE(PianoScene::keySpan(108).first + PianoScene::keySpan(108).second, PianoScene::kSceneWidth);
        // a black key straddles the boundary between two white keys
        QCOMPARE(PianoScene::keySpan(22).first + PianoScene::kBlackWidth / 2, PianoScene::kWhiteWidth);
    }

    void fallingNotesGeometry() {
        MidiSong song;
        QVERIFY(MidiFile::parse(tempoChangeFile(), song));
        song.notes[1].start = 3.0;  // E4 plays 3 s after the start
        song.maxNoteDuration = 0.5;

        PianoScene scene;
        Settings s;
        s.pixelsPerSecond = 100;
        scene.setSettings(s);
        scene.setLayoutHeight(600);
        scene.setSong(&song);

        const double edge = scene.keyboardEdge();
        scene.setPlaybackTime(0.0);  // C4 is just starting, E4 is 3 s away
        NoteItem *c4 = findVisibleNote(scene, 60);
        NoteItem *e4 = findVisibleNote(scene, 64);
        QVERIFY(c4 && e4);
        QCOMPARE(c4->y() + c4->boundingRect().height(), edge);  // bottom touches the keyboard
        QVERIFY(qAbs(e4->y() + e4->boundingRect().height() - (edge - 300)) < 1e-6);
        QCOMPARE(scene.visibleNoteCount(), 2);

        scene.setPlaybackTime(1.0);  // C4 already finished
        QVERIFY(!findVisibleNote(scene, 60));
        QCOMPARE(scene.visibleNoteCount(), 1);

        scene.setPlaybackTime(10.0);
        QCOMPARE(scene.visibleNoteCount(), 0);

        // notes further than the visible area are culled
        scene.setPlaybackTime(-20.0);
        QCOMPARE(scene.visibleNoteCount(), 0);
    }

    void upDirectionGeometry() {
        MidiSong song;
        QVERIFY(MidiFile::parse(tempoChangeFile(), song));
        Settings s;
        s.upDirection = true;
        PianoScene scene;
        scene.setSettings(s);
        scene.setLayoutHeight(600);
        scene.setSong(&song);
        scene.setPlaybackTime(-1.0);  // C4 starts in 1 s
        NoteItem *c4 = findVisibleNote(scene, 60);
        QVERIFY(c4);
        QCOMPARE(scene.keyboard()->y(), 0.0);
        QVERIFY(qAbs(c4->y() - (scene.keyboardEdge() + 100)) < 1e-6);  // top edge sits below the keyboard
    }

    void liveNotesGrowAndLeave() {
        PianoScene scene;
        scene.setLayoutHeight(600);
        scene.setMode(PianoScene::Mode::Live);
        scene.liveNoteOn(60, 1.0);
        scene.setLiveTime(2.0);
        NoteItem *n = findVisibleNote(scene, 60);
        QVERIFY(n);
        QVERIFY(qAbs(n->boundingRect().height() - 100) < 1e-6);  // held for 1 s @ 100 px/s
        scene.liveNoteOff(60, 2.0);
        scene.setLiveTime(3.0);
        n = findVisibleNote(scene, 60);
        QVERIFY(n);
        QVERIFY(qAbs(n->boundingRect().height() - 100) < 1e-6);  // length frozen, bar moved away
        scene.setLiveTime(60.0);
        QCOMPARE(scene.visibleNoteCount(), 0);
    }

    void sceneRendersToImage() {
        MidiSong song;
        QVERIFY(MidiFile::parse(tempoChangeFile(), song));
        PianoScene scene;
        scene.setLayoutHeight(500);
        scene.setSong(&song);
        scene.setPlaybackTime(0.1);
        QImage img(1040, 500, QImage::Format_ARGB32);
        QPainter p(&img);
        scene.render(&p);
        p.end();
        // the pressed C4 key (index 23 among white keys from A0) must not be plain white anymore
        const auto span = PianoScene::keySpan(60);
        const QColor c = img.pixelColor(int(span.first + span.second / 2), int(scene.keyboardEdge() + scene.keyboardHeight() - 5));
        QVERIFY(c != QColor("#f4f4f4"));
    }

    void transportClockAndClamping() {
        Transport t;
        t.setDuration(10);
        QCOMPARE(t.position(), -Transport::kLeadIn);
        t.seek(100);
        QCOMPARE(t.position(), 10.0);
        t.seek(-100);
        QCOMPARE(t.position(), -Transport::kLeadIn);
        t.setSpeed(2.0);
        t.play();
        QTest::qWait(100);
        t.tick();
        t.pause();
        QVERIFY(t.position() > -Transport::kLeadIn + 0.15);  // 100 ms at 2x
        QVERIFY(t.position() < -Transport::kLeadIn + 0.5);
    }

    void mainWindowSmoke() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("t.mid");
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(tempoChangeFile());
        f.close();

        MainWindow w;
        w.show();
        QVERIFY(w.openMidi(path));
        QCOMPARE(w.transport()->duration(), 0.75);
        w.transport()->play();
        QTest::qWait(150);
        QVERIFY(w.transport()->position() > -Transport::kLeadIn);
        w.transport()->pause();

        // Play mode: user key presses produce live note bars
        w.findChild<QAction *>();  // toolbar is built
        for (QAction *a : w.findChildren<QAction *>())
            if (a->text() == "Play mode") a->setChecked(true);
        QVERIFY(w.liveMode());
        w.userNote(true, 64, 100);
        QTest::qWait(100);
        QVERIFY(w.scene()->visibleNoteCount() >= 1);
        w.userNote(false, 64, 0);
    }
};

QTEST_MAIN(OpenthesiaTests)
#include "tst_openthesia.moc"
