#pragma once

#include <QObject>
#include <QStringList>
#include <memory>

class RtMidiIn;

// Live MIDI input (RtMidi). Note events are delivered on the thread that owns this object.
class MidiInput : public QObject {
    Q_OBJECT
public:
    explicit MidiInput(QObject *parent = nullptr);
    ~MidiInput() override;

    QStringList ports();
    bool open(int index, QString *error = nullptr);
    void close();
    bool isOpen() const { return m_open; }

signals:
    void noteEvent(bool on, int note, int velocity);

private:
    static void callback(double, std::vector<unsigned char> *message, void *user);

    std::unique_ptr<RtMidiIn> m_in;
    bool m_open = false;
};
