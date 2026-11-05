#pragma once

#include <QObject>
#include <QString>
#include <memory>

// SoundFont synthesizer (TinySoundFont) rendered through a miniaudio output device.
class SynthEngine : public QObject {
    Q_OBJECT
public:
    explicit SynthEngine(QObject *parent = nullptr);
    ~SynthEngine() override;

    bool loadSoundFont(const QString &path, QString *error = nullptr);
    bool startAudio(QString *error = nullptr);
    bool hasSoundFont() const;
    bool audioRunning() const;

    void noteOn(int channel, int note, int velocity);
    void noteOff(int channel, int note);
    void controlChange(int channel, int controller, int value);
    void programChange(int channel, int program);
    void pitchBend(int channel, int value14);
    void allNotesOff();

    // Looks next to the executable, in ./SoundFonts and in common system locations.
    static QString findDefaultSoundFont();

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};
