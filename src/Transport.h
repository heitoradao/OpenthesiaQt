#pragma once

#include <QElapsedTimer>
#include <QObject>

// Playback clock. Driven by tick() from the UI frame timer so scene and audio scheduling share one time source.
class Transport : public QObject {
    Q_OBJECT
public:
    // Negative start position gives notes time to fall into view before the first one plays.
    static constexpr double kLeadIn = 2.0;

    explicit Transport(QObject *parent = nullptr) : QObject(parent), m_position(-kLeadIn) {}

    double duration() const { return m_duration; }
    double position() const { return m_position; }
    double speed() const { return m_speed; }
    bool playing() const { return m_playing; }

    void setDuration(double d) {
        m_duration = d;
        stop();
    }

public slots:
    void play() {
        if (m_playing) return;
        if (m_position >= m_duration) seek(-kLeadIn);
        m_playing = true;
        m_clock.restart();
        emit stateChanged(true);
    }
    void pause() {
        if (!m_playing) return;
        tick();
        m_playing = false;
        emit stateChanged(false);
    }
    void toggle() { m_playing ? pause() : play(); }
    void stop() {
        const bool was = m_playing;
        m_playing = false;
        seek(-kLeadIn);
        if (was) emit stateChanged(false);
    }
    void seek(double t) {
        m_position = qBound(-kLeadIn, t, m_duration);
        m_clock.restart();
        emit seeked(m_position);
        emit positionChanged(m_position);
    }
    void setSpeed(double s) {
        tick();
        m_speed = qBound(0.05, s, 4.0);
    }
    void tick() {
        if (!m_playing) return;
        const double dt = m_clock.restart() / 1000.0;
        m_position += dt * m_speed;
        if (m_position >= m_duration) {
            m_position = m_duration;
            m_playing = false;
            emit positionChanged(m_position);
            emit stateChanged(false);
            emit finished();
            return;
        }
        emit positionChanged(m_position);
    }

signals:
    void positionChanged(double seconds);
    void seeked(double seconds);
    void stateChanged(bool playing);
    void finished();

private:
    QElapsedTimer m_clock;
    double m_duration = 0;
    double m_position;
    double m_speed = 1.0;
    bool m_playing = false;
};
