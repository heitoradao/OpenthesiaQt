#include "SynthEngine.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <mutex>

#include "../third_party/miniaudio.h"
#include "../third_party/tsf.h"

struct SynthEngine::Impl {
    std::mutex mutex;
    tsf *font = nullptr;
    ma_device device;
    bool deviceInit = false;
    bool deviceRunning = false;

    static void callback(ma_device *dev, void *out, const void *, ma_uint32 frames) {
        auto *self = static_cast<Impl *>(dev->pUserData);
        std::lock_guard<std::mutex> lock(self->mutex);
        if (self->font)
            tsf_render_float(self->font, static_cast<float *>(out), int(frames), 0);
        else
            std::memset(out, 0, size_t(frames) * 2 * sizeof(float));
    }
};

SynthEngine::SynthEngine(QObject *parent) : QObject(parent), d(new Impl) {}

SynthEngine::~SynthEngine() {
    if (d->deviceInit) ma_device_uninit(&d->device);
    if (d->font) tsf_close(d->font);
}

bool SynthEngine::loadSoundFont(const QString &path, QString *error) {
    tsf *f = tsf_load_filename(QFile::encodeName(path).constData());
    if (!f) {
        if (error) *error = tr("Could not load SoundFont %1").arg(path);
        return false;
    }
    tsf_set_output(f, TSF_STEREO_INTERLEAVED, 44100, 0);
    tsf_set_max_voices(f, 256);
    for (int ch = 0; ch < 16; ++ch) tsf_channel_set_presetnumber(f, ch, 0, ch == 9);

    tsf *old;
    {
        std::lock_guard<std::mutex> lock(d->mutex);
        old = d->font;
        d->font = f;
    }
    if (old) tsf_close(old);
    return true;
}

bool SynthEngine::startAudio(QString *error) {
    if (d->deviceRunning) return true;
    if (!d->deviceInit) {
        ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
        cfg.playback.format = ma_format_f32;
        cfg.playback.channels = 2;
        cfg.sampleRate = 44100;
        cfg.dataCallback = Impl::callback;
        cfg.pUserData = d.get();
        cfg.performanceProfile = ma_performance_profile_low_latency;
        if (ma_device_init(nullptr, &cfg, &d->device) != MA_SUCCESS) {
            if (error) *error = tr("No audio output device available");
            return false;
        }
        d->deviceInit = true;
    }
    if (ma_device_start(&d->device) != MA_SUCCESS) {
        if (error) *error = tr("Could not start audio output");
        return false;
    }
    d->deviceRunning = true;
    return true;
}

bool SynthEngine::hasSoundFont() const {
    std::lock_guard<std::mutex> lock(d->mutex);
    return d->font != nullptr;
}

bool SynthEngine::audioRunning() const { return d->deviceRunning; }

void SynthEngine::noteOn(int channel, int note, int velocity) {
    std::lock_guard<std::mutex> lock(d->mutex);
    if (d->font) tsf_channel_note_on(d->font, channel, note, velocity / 127.0f);
}

void SynthEngine::noteOff(int channel, int note) {
    std::lock_guard<std::mutex> lock(d->mutex);
    if (d->font) tsf_channel_note_off(d->font, channel, note);
}

void SynthEngine::controlChange(int channel, int controller, int value) {
    std::lock_guard<std::mutex> lock(d->mutex);
    if (d->font) tsf_channel_midi_control(d->font, channel, controller, value);
}

void SynthEngine::programChange(int channel, int program) {
    std::lock_guard<std::mutex> lock(d->mutex);
    if (d->font) tsf_channel_set_presetnumber(d->font, channel, program, channel == 9);
}

void SynthEngine::pitchBend(int channel, int value14) {
    std::lock_guard<std::mutex> lock(d->mutex);
    if (d->font) tsf_channel_set_pitchwheel(d->font, channel, value14);
}

void SynthEngine::allNotesOff() {
    std::lock_guard<std::mutex> lock(d->mutex);
    if (!d->font) return;
    for (int ch = 0; ch < 16; ++ch) {
        tsf_channel_note_off_all(d->font, ch);
        tsf_channel_midi_control(d->font, ch, 64, 0);  // release sustain pedal
    }
}

QString SynthEngine::findDefaultSoundFont() {
    const QString app = QCoreApplication::applicationDirPath();
    const QStringList dirs = {app + "/SoundFonts", QDir::currentPath() + "/SoundFonts", "/usr/share/sounds/sf2",
                              "/usr/share/soundfonts", "/etc/alternatives"};
    const QStringList preferred = {"SalamanderGrandPiano.sf2", "default-GM.sf2"};
    for (const QString &dir : dirs) {
        for (const QString &name : preferred)
            if (QFileInfo::exists(dir + "/" + name)) return dir + "/" + name;
        const QStringList found = QDir(dir).entryList({"*.sf2"}, QDir::Files);
        if (!found.isEmpty()) return dir + "/" + found.first();
    }
    return {};
}
