// Real recordings: one WAV per note, named after the note it holds, e.g.
// guitar_14_A2_fifth.wav. Checks the detected note against the file name.
//
// The samples live outside the tests (TB_SAMPLES_DIR, or the first argument).
// If the folder is missing the test is skipped (exit code 77).
//
// Hard checks: a note is detected, it is the note in the file name (no octave
// errors), it stays on it, and open strings are recognised in guitar mode.
// Cents are measured against the instrument, not a reference: open strings
// (what was tuned) get a limit; fretted notes carry the guitar's own
// intonation (they go sharp up the neck), so they and the comparison of one
// note on several strings are only reported. Fine accuracy is test_detection's job.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <string>
#include <vector>

#include "check.h"
#include "run.h"
#include "tunerbase.h"

#ifndef TB_SAMPLES_DIR
#define TB_SAMPLES_DIR ""
#endif

namespace fs = std::filesystem;

namespace {

constexpr int kSkip = 77;
constexpr double kLeadInSeconds = 1.0;    // room noise before the note
constexpr double kTailSeconds = 0.5;      // where that noise is taken from
constexpr double kAttackSeconds = 0.3;    // ignore the pick attack
constexpr double kMaxOpenCents = 15.0;    // open strings: how well the guitar was tuned
constexpr double kMinOnExpected = 0.8;    // share of note_on frames on the right note

const char *const kStringNames[] = {"sixth", "fifth", "fourth", "third", "second", "first"};
const float kGuitar[] = {82.41f, 110.00f, 146.83f, 196.00f, 246.94f, 329.63f};
const int kGuitarMidi[] = {40, 45, 50, 55, 59, 64};

struct Wav {
    float rate = 0.0f;
    std::vector<float> mono;
};

uint32_t le32(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }
uint16_t le16(const unsigned char *p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }

// PCM 16/24/32-bit or float32, any channel count, mixed down to mono.
bool load_wav(const fs::path &path, Wav *out, std::string *error) {
    std::ifstream f(path, std::ios::binary);
    std::vector<unsigned char> b((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (b.size() < 12 || memcmp(b.data(), "RIFF", 4) || memcmp(b.data() + 8, "WAVE", 4)) {
        *error = "not a RIFF/WAVE file";
        return false;
    }
    int format = 0, channels = 0, bits = 0;
    uint32_t rate = 0;
    const unsigned char *data = nullptr;
    size_t data_size = 0;
    for (size_t pos = 12; pos + 8 <= b.size();) {
        uint32_t size = le32(&b[pos + 4]);
        size_t body = pos + 8;
        size_t avail = std::min<size_t>(size, b.size() - body);
        if (!memcmp(&b[pos], "fmt ", 4) && avail >= 16) {
            format = le16(&b[body]);
            channels = le16(&b[body + 2]);
            rate = le32(&b[body + 4]);
            bits = le16(&b[body + 14]);
            if (format == 0xFFFE && avail >= 26) format = le16(&b[body + 24]);  // extensible
        } else if (!memcmp(&b[pos], "data", 4)) {
            data = &b[body];
            data_size = avail;
        }
        pos = body + size + (size & 1);
    }
    bool pcm = format == 1 && (bits == 16 || bits == 24 || bits == 32);
    bool flt = format == 3 && bits == 32;
    if (!data || channels <= 0 || rate == 0 || (!pcm && !flt)) {
        *error = "unsupported format " + std::to_string(format) + ", " + std::to_string(bits) + " bit";
        return false;
    }
    size_t bytes = static_cast<size_t>(bits / 8);
    size_t frames = data_size / (bytes * static_cast<size_t>(channels));
    out->rate = static_cast<float>(rate);
    out->mono.assign(frames, 0.0f);
    for (size_t i = 0; i < frames; ++i) {
        double sum = 0.0;
        for (int c = 0; c < channels; ++c) {
            const unsigned char *p = data + (i * static_cast<size_t>(channels) + static_cast<size_t>(c)) * bytes;
            double v;
            if (flt) {
                float x;
                memcpy(&x, p, 4);
                v = x;
            } else if (bits == 16) {
                v = static_cast<int16_t>(le16(p)) / 32768.0;
            } else if (bits == 24) {
                int32_t x = static_cast<int32_t>(static_cast<uint32_t>(p[0]) << 8 | static_cast<uint32_t>(p[1]) << 16 |
                                                 static_cast<uint32_t>(p[2]) << 24);
                v = (x >> 8) / 8388608.0;
            } else {
                v = static_cast<int32_t>(le32(p)) / 2147483648.0;
            }
            sum += v;
        }
        out->mono[i] = static_cast<float>(sum / channels);
    }
    return true;
}

struct Sample {
    fs::path path;
    std::string label;  // e.g. "A2 fifth"
    int midi;
    int string;  // 0 = sixth (low E) ... 5 = first (high E)
};

// guitar_NN_<note><octave>_<string>.wav, note = C, C#, ... B.
bool parse_name(const fs::path &path, Sample *s) {
    static const std::regex re(R"(^guitar_\d+_([A-G])(#?)(-?\d)_(sixth|fifth|fourth|third|second|first)\.wav$)",
                               std::regex::icase);
    std::smatch m;
    std::string name = path.filename().string();
    if (!std::regex_match(name, m, re)) return false;
    static const int pc[] = {9, 11, 0, 2, 4, 5, 7};  // A B C D E F G
    int note = pc[toupper(m[1].str()[0]) - 'A'] + (m[2].length() ? 1 : 0);
    s->path = path;
    s->midi = 12 * (std::stoi(m[3].str()) + 1) + note;
    s->label = m[1].str() + m[2].str() + m[3].str() + " " + m[4].str();
    s->string = -1;
    for (int i = 0; i < 6; ++i)
        if (!strcasecmp(m[4].str().c_str(), kStringNames[i])) s->string = i;
    return true;
}

double midi_hz(int midi) { return 440.0 * pow(2.0, (midi - 69) / 12.0); }

std::string note_text(int midi) {
    static const char *names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    if (midi < 0) return "-";
    return std::string(names[midi % 12]) + std::to_string(midi / 12 - 1);
}

template <typename T>
T median(std::vector<T> v) {
    if (v.empty()) return T();
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

struct Reading {
    int frames = 0;          // note_on frames after the attack
    int on_expected = 0;     // of those, on the expected note
    int midi = -1;           // median detected note
    double cents = 0.0;      // median error against the expected note
    double first_on = -1.0;  // seconds to the first note_on
    int string = -1;         // guitar mode: most frequent string_index
};

// The recordings start at the pick attack. A tuner is normally already
// listening when the string is plucked, so each file is preceded by
// kLeadInSeconds of its own room noise (taken from its tail) and the times
// below are measured from the attack.
Reading analyse(const Wav &wav, int expected_midi, bool guitar) {
    tb_config c = tb_default_config(wav.rate);
    tb_t *t = tb_create(&c, nullptr, 0, nullptr);
    if (guitar) tb_set_tuning(t, kGuitar, 6);

    size_t lead = std::min(static_cast<size_t>(kLeadInSeconds * wav.rate), wav.mono.size());
    size_t tail = std::min(static_cast<size_t>(kTailSeconds * wav.rate), wav.mono.size());
    std::vector<float> audio;
    audio.reserve(lead + wav.mono.size());
    while (audio.size() < lead) {  // repeat the tail as needed
        size_t n = std::min(tail, lead - audio.size());
        audio.insert(audio.end(), wav.mono.end() - static_cast<std::ptrdiff_t>(tail),
                     wav.mono.end() - static_cast<std::ptrdiff_t>(tail - n));
    }
    audio.insert(audio.end(), wav.mono.begin(), wav.mono.end());
    const double offset = static_cast<double>(lead) / wav.rate;

    auto frames = run(t, audio, wav.rate);
    tb_destroy(t);
    for (Frame &f : frames) f.time -= offset;

    Reading r;
    std::vector<int> midis;
    std::vector<double> cents;
    std::map<int, int> strings;
    for (const Frame &f : frames) {
        if (f.time < 0.0) continue;  // lead-in
        if (f.r.note_on && r.first_on < 0.0) r.first_on = f.time;
        if (f.time < kAttackSeconds || !f.r.note_on) continue;
        ++r.frames;
        midis.push_back(f.r.midi_note);
        if (f.r.midi_note == expected_midi) ++r.on_expected;
        cents.push_back(1200.0 * log2(f.r.hz / midi_hz(expected_midi)));
        ++strings[f.r.string_index];
    }
    r.midi = midis.empty() ? -1 : median(midis);
    r.cents = median(cents);
    int best = 0;
    for (auto &kv : strings)
        if (kv.second > best) best = kv.second, r.string = kv.first;
    return r;
}

}  // namespace

int main(int argc, char **argv) {
    fs::path dir = argc > 1 ? argv[1] : TB_SAMPLES_DIR;
    std::error_code ec;
    if (dir.empty() || !fs::is_directory(dir, ec)) {
        printf("test_samples: no samples at '%s', skipped\n", dir.string().c_str());
        return kSkip;
    }

    std::vector<Sample> samples;
    for (auto &e : fs::recursive_directory_iterator(dir, ec)) {
        Sample s;
        if (e.is_regular_file() && parse_name(e.path(), &s)) samples.push_back(s);
    }
    std::sort(samples.begin(), samples.end(), [](const Sample &a, const Sample &b) { return a.path < b.path; });
    if (samples.empty()) {
        printf("test_samples: no guitar_NN_<note>_<string>.wav files in '%s', skipped\n", dir.string().c_str());
        return kSkip;
    }

    printf("  %-34s %-6s %-6s %6s %8s %7s\n", "file", "expect", "got", "on%", "cents", "lock s");
    std::map<int, std::vector<std::pair<std::string, double>>> by_note;  // midi -> (label, cents)
    for (const Sample &s : samples) {
        Wav wav;
        std::string error;
        std::string name = s.path.filename().string();
        if (!load_wav(s.path, &wav, &error)) {
            CHECK(false, "%s: %s", name.c_str(), error.c_str());
            continue;
        }
        Reading r = analyse(wav, s.midi, false);
        double share = r.frames ? static_cast<double>(r.on_expected) / r.frames : 0.0;
        printf("  %-34s %-6s %-6s %5.0f%% %+8.1f %7.2f\n", name.c_str(), note_text(s.midi).c_str(),
               note_text(r.midi).c_str(), 100.0 * share, r.cents, r.first_on);

        bool open = s.string >= 0 && s.midi == kGuitarMidi[s.string];
        CHECK(r.frames > 0, "%s: no note detected", name.c_str());
        if (r.frames == 0) continue;
        CHECK(r.midi == s.midi, "%s: note %s, expected %s", name.c_str(), note_text(r.midi).c_str(),
              note_text(s.midi).c_str());
        CHECK(share >= kMinOnExpected, "%s: only %.0f%% of the frames on %s", name.c_str(), 100.0 * share,
              note_text(s.midi).c_str());
        if (open)
            CHECK(fabs(r.cents) < kMaxOpenCents, "%s: open string %.1f cents from %s", name.c_str(), r.cents,
                  note_text(s.midi).c_str());
        if (r.midi == s.midi) by_note[s.midi].push_back({s.label, r.cents});

        // Open strings in guitar mode: the string must be identified.
        if (open) {
            Reading g = analyse(wav, s.midi, true);
            printf("  %-34s guitar mode: string %d (expected %d), %+.1f cents\n", "", g.string, s.string, g.cents);
            CHECK(g.string == s.string, "%s: guitar mode string %d, expected %d", name.c_str(), g.string, s.string);
        }
    }

    // The same note on different strings: shows the guitar's intonation.
    printf("  same note on several strings (report only):\n");
    for (auto &kv : by_note) {
        if (kv.second.size() < 2) continue;
        double lo = 1e9, hi = -1e9;
        std::string list;
        for (auto &p : kv.second) {
            lo = fmin(lo, p.second);
            hi = fmax(hi, p.second);
            char buf[64];
            snprintf(buf, sizeof buf, " %s %+.1f", p.first.c_str(), p.second);
            list += buf;
        }
        printf("    %-4s spread %5.1f cents:%s\n", note_text(kv.first).c_str(), hi - lo, list.c_str());
    }

    return CHECK_SUMMARY("test_samples");
}
