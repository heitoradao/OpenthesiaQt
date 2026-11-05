#pragma once

#include <QElapsedTimer>
#include <algorithm>
#include <iterator>
#include <vector>

#include "MidiFile.h"

// Collects live note events; time zero is the first recorded event so leading silence is trimmed.
class MidiRecorder {
public:
    void start() {
        m_events.clear();
        m_recording = true;
        m_started = false;
        std::fill(std::begin(m_held), std::end(m_held), false);
    }
    // Releases notes still held so the exported file has no dangling note-ons.
    void stop() {
        if (!m_recording) return;
        for (int n = 0; n < 128; ++n)
            if (m_held[n]) add(false, n, 0);
        m_recording = false;
    }
    bool recording() const { return m_recording; }
    const std::vector<RecordedEvent> &events() const { return m_events; }

    void add(bool on, int note, int velocity) {
        if (!m_recording) return;
        if (!m_started) {
            m_clock.start();
            m_started = true;
        }
        m_held[note & 0x7F] = on;
        m_events.push_back({m_clock.nsecsElapsed() / 1e9, on, note, velocity});
    }

private:
    std::vector<RecordedEvent> m_events;
    QElapsedTimer m_clock;
    bool m_recording = false;
    bool m_started = false;
    bool m_held[128] = {};
};
