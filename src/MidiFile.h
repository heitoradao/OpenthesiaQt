#pragma once

#include <QByteArray>
#include <QString>
#include <cstdint>
#include <vector>

struct NoteEvent {
    int note = 0;
    double start = 0;     // seconds
    double duration = 0;  // seconds
    int velocity = 0;
    int channel = 0;
    int track = 0;
    double end() const { return start + duration; }
};

// Raw channel message used to drive the synthesizer during playback.
struct ChannelEvent {
    double time = 0;  // seconds
    uint8_t status = 0;
    uint8_t d1 = 0;
    uint8_t d2 = 0;
};

struct MidiSong {
    std::vector<NoteEvent> notes;      // sorted by start
    std::vector<ChannelEvent> events;  // sorted by time (note-offs first on ties)
    double duration = 0;
    double maxNoteDuration = 0;
};

namespace MidiFile {
bool load(const QString &path, MidiSong &song, QString *error = nullptr);
bool parse(const QByteArray &data, MidiSong &song, QString *error = nullptr);
}  // namespace MidiFile

struct RecordedEvent {
    double time = 0;  // seconds from the first recorded event
    bool on = false;
    int note = 0;
    int velocity = 0;
};

namespace MidiWriter {
// Single-track format 0 file, 120 BPM, 480 PPQ (960 ticks per second).
QByteArray build(const std::vector<RecordedEvent> &events);
bool save(const QString &path, const std::vector<RecordedEvent> &events, QString *error = nullptr);
}  // namespace MidiWriter
