#include "MidiInput.h"

#include "../third_party/RtMidi.h"

MidiInput::MidiInput(QObject *parent) : QObject(parent) {
    try {
        m_in = std::make_unique<RtMidiIn>(RtMidi::UNSPECIFIED, "OpenthesiaQt");
        m_in->ignoreTypes(true, true, true);
    } catch (RtMidiError &) {
        m_in.reset();  // no MIDI backend available (e.g. no ALSA sequencer)
    }
}

MidiInput::~MidiInput() { close(); }

QStringList MidiInput::ports() {
    QStringList names;
    if (!m_in) return names;
    try {
        const unsigned n = m_in->getPortCount();
        for (unsigned i = 0; i < n; ++i) names << QString::fromStdString(m_in->getPortName(i));
    } catch (RtMidiError &) {
    }
    return names;
}

bool MidiInput::open(int index, QString *error) {
    close();
    if (!m_in) {
        if (error) *error = tr("MIDI backend unavailable");
        return false;
    }
    try {
        m_in->openPort(unsigned(index));
        m_in->setCallback(&MidiInput::callback, this);
        m_open = true;
        return true;
    } catch (RtMidiError &e) {
        if (error) *error = QString::fromStdString(e.getMessage());
        return false;
    }
}

void MidiInput::close() {
    if (m_in && m_open) {
        try {
            m_in->cancelCallback();
            m_in->closePort();
        } catch (RtMidiError &) {
        }
    }
    m_open = false;
}

void MidiInput::callback(double, std::vector<unsigned char> *message, void *user) {
    if (!message || message->size() < 3) return;
    auto *self = static_cast<MidiInput *>(user);
    const unsigned char type = (*message)[0] & 0xF0;
    if (type != 0x90 && type != 0x80) return;
    const int note = (*message)[1];
    const int vel = (*message)[2];
    const bool on = type == 0x90 && vel > 0;
    // Called from the RtMidi thread; the connection to the receiver is queued automatically.
    emit self->noteEvent(on, note, vel);
}
