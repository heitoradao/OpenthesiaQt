#include "MidiFile.h"

#include <QFile>
#include <algorithm>
#include <map>

namespace {

struct RawEvent {
    uint64_t tick;
    int order;  // note-off 0, other 1, note-on 2: keeps retriggers and state changes ordered
    uint8_t status, d1, d2;
    int track;
};

struct Tempo {
    uint64_t tick;
    uint32_t microsPerQuarter;
    double startSec;
};

class Reader {
public:
    Reader(const uint8_t *p, size_t n) : m_p(p), m_end(p + n) {}
    bool atEnd() const { return m_p >= m_end; }
    size_t remaining() const { return size_t(m_end - m_p); }
    bool u8(uint8_t &v) {
        if (atEnd()) return false;
        v = *m_p++;
        return true;
    }
    bool be(int bytes, uint32_t &v) {
        if (remaining() < size_t(bytes)) return false;
        v = 0;
        for (int i = 0; i < bytes; ++i) v = (v << 8) | *m_p++;
        return true;
    }
    bool varLen(uint32_t &v) {
        v = 0;
        for (int i = 0; i < 4; ++i) {
            uint8_t b;
            if (!u8(b)) return false;
            v = (v << 7) | (b & 0x7F);
            if (!(b & 0x80)) return true;
        }
        return false;
    }
    bool skip(size_t n) {
        if (remaining() < n) return false;
        m_p += n;
        return true;
    }
    const uint8_t *ptr() const { return m_p; }

private:
    const uint8_t *m_p;
    const uint8_t *m_end;
};

void parseTrack(Reader r, int track, std::vector<RawEvent> &out, std::vector<Tempo> &tempos) {
    uint64_t tick = 0;
    uint8_t running = 0;
    while (!r.atEnd()) {
        uint32_t delta;
        if (!r.varLen(delta)) return;
        tick += delta;
        uint8_t status;
        if (!r.u8(status)) return;
        if (status < 0x80) {
            if (!running) return;
            // running status: the byte we read is the first data byte
            const uint8_t d1 = status;
            status = running;
            uint8_t d2 = 0;
            const uint8_t type = status & 0xF0;
            if (type != 0xC0 && type != 0xD0 && !r.u8(d2)) return;
            const int order = (type == 0x90 && d2 > 0) ? 2 : ((type == 0x80 || type == 0x90) ? 0 : 1);
            out.push_back({tick, order, status, d1, d2, track});
            continue;
        }
        if (status == 0xFF) {
            uint8_t type;
            uint32_t len;
            if (!r.u8(type) || !r.varLen(len) || r.remaining() < len) return;
            if (type == 0x51 && len == 3) {
                const uint8_t *d = r.ptr();
                tempos.push_back({tick, uint32_t(d[0] << 16 | d[1] << 8 | d[2]), 0});
            }
            r.skip(len);
            if (type == 0x2F) return;
            continue;
        }
        if (status == 0xF0 || status == 0xF7) {
            uint32_t len;
            if (!r.varLen(len) || !r.skip(len)) return;
            continue;
        }
        running = status;
        const uint8_t type = status & 0xF0;
        uint8_t d1, d2 = 0;
        if (!r.u8(d1)) return;
        if (type != 0xC0 && type != 0xD0 && !r.u8(d2)) return;
        const int order = (type == 0x90 && d2 > 0) ? 2 : ((type == 0x80 || type == 0x90) ? 0 : 1);
        out.push_back({tick, order, status, d1, d2, track});
    }
}

void putBe(QByteArray &b, uint32_t v, int bytes) {
    for (int i = bytes - 1; i >= 0; --i) b.append(char((v >> (8 * i)) & 0xFF));
}

void putVarLen(QByteArray &b, uint32_t v) {
    uint8_t buf[5];
    int n = 0;
    buf[n++] = v & 0x7F;
    while (v >>= 7) buf[n++] = (v & 0x7F) | 0x80;
    while (n--) b.append(char(buf[n]));
}

}  // namespace

bool MidiFile::load(const QString &path, MidiSong &song, QString *error) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = f.errorString();
        return false;
    }
    return parse(f.readAll(), song, error);
}

bool MidiFile::parse(const QByteArray &data, MidiSong &song, QString *error) {
    auto fail = [&](const QString &m) {
        if (error) *error = m;
        return false;
    };
    Reader r(reinterpret_cast<const uint8_t *>(data.constData()), size_t(data.size()));
    uint32_t magic = 0, len = 0, format = 0, ntrks = 0, division = 0;
    if (!r.be(4, magic) || magic != 0x4D546864) return fail("Not a MIDI file");
    if (!r.be(4, len) || len < 6 || !r.be(2, format) || !r.be(2, ntrks) || !r.be(2, division))
        return fail("Truncated MIDI header");
    r.skip(len - 6);
    if (division == 0) return fail("Invalid time division");

    std::vector<RawEvent> raw;
    std::vector<Tempo> tempos;
    int track = 0;
    while (r.remaining() >= 8) {
        uint32_t id = 0, clen = 0;
        r.be(4, id);
        r.be(4, clen);
        const size_t n = std::min<size_t>(clen, r.remaining());
        if (id == 0x4D54726B) {  // "MTrk"
            parseTrack(Reader(r.ptr(), n), track++, raw, tempos);
        }
        r.skip(n);
    }

    // Seconds-per-tick conversion: metrical (PPQ + tempo map) or SMPTE.
    const bool smpte = division & 0x8000;
    double smpteTicksPerSec = 0;
    if (smpte) {
        const int fps = -int(int8_t(division >> 8));
        smpteTicksPerSec = double(fps) * double(division & 0xFF);
        if (smpteTicksPerSec <= 0) return fail("Invalid SMPTE division");
    } else {
        std::stable_sort(tempos.begin(), tempos.end(), [](const Tempo &a, const Tempo &b) { return a.tick < b.tick; });
        if (tempos.empty() || tempos.front().tick > 0) tempos.insert(tempos.begin(), {0, 500000, 0});
        for (size_t i = 1; i < tempos.size(); ++i) {
            tempos[i].startSec = tempos[i - 1].startSec +
                                 double(tempos[i].tick - tempos[i - 1].tick) * tempos[i - 1].microsPerQuarter / 1e6 / division;
        }
    }
    auto toSeconds = [&](uint64_t tick) {
        if (smpte) {
            return double(tick) / smpteTicksPerSec;
        }
        auto it = std::upper_bound(tempos.begin(), tempos.end(), tick, [](uint64_t t, const Tempo &x) { return t < x.tick; });
        --it;
        return it->startSec + double(tick - it->tick) * it->microsPerQuarter / 1e6 / division;
    };

    std::stable_sort(raw.begin(), raw.end(), [](const RawEvent &a, const RawEvent &b) {
        return a.tick != b.tick ? a.tick < b.tick : a.order < b.order;
    });

    song = MidiSong();
    std::map<int, std::vector<size_t>> open;  // (channel << 8 | note) -> FIFO of open note indices
    for (const RawEvent &e : raw) {
        const double t = toSeconds(e.tick);
        song.events.push_back({t, e.status, e.d1, e.d2});
        song.duration = std::max(song.duration, t);
        const uint8_t type = e.status & 0xF0;
        const int ch = e.status & 0x0F;
        const int key = ch << 8 | e.d1;
        if (type == 0x90 && e.d2 > 0) {
            NoteEvent n;
            n.note = e.d1;
            n.start = t;
            n.duration = -1;
            n.velocity = e.d2;
            n.channel = ch;
            n.track = e.track;
            song.notes.push_back(n);
            open[key].push_back(song.notes.size() - 1);
        } else if (type == 0x80 || type == 0x90) {
            auto it = open.find(key);
            if (it != open.end() && !it->second.empty()) {
                NoteEvent &n = song.notes[it->second.front()];
                n.duration = t - n.start;
                it->second.erase(it->second.begin());
            }
        }
    }
    for (NoteEvent &n : song.notes)
        if (n.duration < 0) {
            n.duration = std::max(0.0, song.duration - n.start);
        }

    std::stable_sort(song.notes.begin(), song.notes.end(),
                     [](const NoteEvent &a, const NoteEvent &b) { return a.start < b.start; });
    for (const NoteEvent &n : song.notes) {
        song.maxNoteDuration = std::max(song.maxNoteDuration, n.duration);
    }
    return true;
}

QByteArray MidiWriter::build(const std::vector<RecordedEvent> &events) {
    constexpr int ppq = 480;
    constexpr double ticksPerSec = ppq * 2.0;  // 120 BPM

    std::vector<RecordedEvent> sorted = events;
    std::stable_sort(sorted.begin(), sorted.end(), [](const RecordedEvent &a, const RecordedEvent &b) {
        return a.time != b.time ? a.time < b.time : (!a.on && b.on);
    });

    QByteArray track;
    putVarLen(track, 0);
    track.append("\xFF\x51\x03", 3);
    putBe(track, 500000, 3);

    uint64_t lastTick = 0;
    for (const RecordedEvent &e : sorted) {
        const uint64_t tick = uint64_t(std::max(0.0, e.time) * ticksPerSec + 0.5);
        putVarLen(track, uint32_t(tick - lastTick));
        lastTick = tick;
        track.append(char(e.on ? 0x90 : 0x80));
        track.append(char(e.note & 0x7F));
        track.append(char(e.on ? std::clamp(e.velocity, 1, 127) : 64));
    }
    putVarLen(track, 0);
    track.append("\xFF\x2F\x00", 3);

    QByteArray out("MThd", 4);
    putBe(out, 6, 4);
    putBe(out, 0, 2);
    putBe(out, 1, 2);
    putBe(out, ppq, 2);
    out.append("MTrk", 4);
    putBe(out, uint32_t(track.size()), 4);
    out.append(track);
    return out;
}

bool MidiWriter::save(const QString &path, const std::vector<RecordedEvent> &events, QString *error) {
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        if (error) {
            *error = f.errorString();
        }
        return false;
    }
    f.write(build(events));
    return true;
}
