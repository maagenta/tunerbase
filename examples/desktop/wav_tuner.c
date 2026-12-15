/*
 * wav_tuner - runs TunerBase over a WAV file and prints one line per analysis.
 *
 *   wav_tuner recording.wav [guitar|bass|chromatic] [--changes]
 *
 * Accepts 16-bit PCM WAV files, mono or stereo (channels are mixed).
 * --changes prints only when the displayed note or the in-tune state changes.
 * Useful to test the engine with real recordings.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tunerbase.h"

static uint32_t read_u32(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint16_t read_u16(const unsigned char *p) { return (uint16_t)(p[0] | (p[1] << 8)); }

/* Loads a 16-bit PCM WAV as mono. Returns the number of samples, or -1. */
static long load_wav(const char *path, int16_t **out, float *rate) {
    FILE *f = fopen(path, "rb");
    unsigned char hdr[12], chunk[8];
    unsigned channels = 0, bits = 0;
    long frames = -1;
    if (!f) return -1;
    if (fread(hdr, 1, 12, f) != 12 || memcmp(hdr, "RIFF", 4) || memcmp(hdr + 8, "WAVE", 4)) goto fail;

    while (fread(chunk, 1, 8, f) == 8) {
        uint32_t size = read_u32(chunk + 4);
        if (!memcmp(chunk, "fmt ", 4)) {
            unsigned char fmt[16];
            if (size < 16 || fread(fmt, 1, 16, f) != 16) goto fail;
            if (read_u16(fmt) != 1) {
                fprintf(stderr, "only PCM WAV files are supported\n");
                goto fail;
            }
            channels = read_u16(fmt + 2);
            *rate = (float)read_u32(fmt + 4);
            bits = read_u16(fmt + 14);
            fseek(f, (long)(size - 16 + (size & 1)), SEEK_CUR);
        } else if (!memcmp(chunk, "data", 4)) {
            long i;
            int16_t *raw;
            if (bits != 16 || channels < 1) {
                fprintf(stderr, "only 16-bit WAV files are supported\n");
                goto fail;
            }
            frames = (long)(size / (2u * channels));
            raw = (int16_t *)malloc((size_t)size);
            *out = (int16_t *)malloc((size_t)frames * sizeof(int16_t));
            if (!raw || !*out || fread(raw, 2, (size_t)frames * channels, f) != (size_t)frames * channels) {
                free(raw);
                goto fail;
            }
            for (i = 0; i < frames; ++i) { /* mix to mono (little-endian host assumed) */
                long acc = 0;
                unsigned c;
                for (c = 0; c < channels; ++c) acc += raw[i * (long)channels + (long)c];
                (*out)[i] = (int16_t)(acc / (long)channels);
            }
            free(raw);
            break;
        } else {
            fseek(f, (long)(size + (size & 1)), SEEK_CUR);
        }
    }
    fclose(f);
    return frames;
fail:
    fclose(f);
    return -1;
}

int main(int argc, char **argv) {
    const float guitar[6] = {82.41f, 110.0f, 146.83f, 196.0f, 246.94f, 329.63f};
    const float bass[4] = {41.20f, 55.0f, 73.42f, 98.0f};
    const char *mode = argc > 2 ? argv[2] : "chromatic";
    int changes_only = argc > 3 && !strcmp(argv[3], "--changes");
    int16_t *audio = NULL;
    float rate = 0.0f;
    long n, pos;
    tb_config cfg;
    tb_t *t;
    tb_status st;
    tb_result r;
    uint32_t seq = 0;
    int last_midi = -2, last_tune = -1;
    const int block = 512;

    if (argc < 2) {
        fprintf(stderr, "usage: %s file.wav [guitar|bass|chromatic] [--changes]\n", argv[0]);
        return 2;
    }
    n = load_wav(argv[1], &audio, &rate);
    if (n < 0) {
        fprintf(stderr, "cannot read %s\n", argv[1]);
        return 1;
    }

    cfg = tb_default_config(rate);
    if (!strcmp(mode, "bass")) {
        cfg.window_seconds = 0.15f;
        cfg.min_hz = 28.0f;
        cfg.max_hz = 400.0f;
    } else if (!strcmp(mode, "guitar")) {
        cfg.min_hz = 60.0f;
        cfg.max_hz = 1400.0f;
    }
    t = tb_create(&cfg, NULL, 0, &st);
    if (!t) {
        fprintf(stderr, "tb_create: %s\n", tb_status_string(st));
        return 1;
    }
    if (!strcmp(mode, "guitar")) tb_set_tuning(t, guitar, 6);
    if (!strcmp(mode, "bass")) tb_set_tuning(t, bass, 4);

    printf("# %s: %.0f Hz, %.2f s, mode %s\n", argv[1], rate, (double)n / rate, mode);
    printf("#  time  note   string      hz     cents  level  conf  in-tune\n");
    for (pos = 0; pos < n; pos += block) {
        int count = (int)(n - pos < block ? n - pos : block);
        tb_process_i16(t, audio + pos, count);
        tb_get_result(t, &r);
        if (r.sequence == seq) continue;
        seq = r.sequence;
        {
            int midi = r.note_on ? r.midi_note : -1;
            if (changes_only && midi == last_midi && r.in_tune == last_tune) continue;
            last_midi = midi;
            last_tune = r.in_tune;
        }
        if (!r.note_on) {
            printf("%7.2f  --\n", (double)(pos + count) / rate);
        } else {
            printf("%7.2f  %-2s%d  %6d  %8.2f  %+7.2f  %5.1f  %4.2f  %s\n", (double)(pos + count) / rate,
                   r.note_name, r.octave, r.string_index + 1, r.hz, r.cents, r.level, r.confidence,
                   r.in_tune ? "YES" : (r.in_tune_progress > 0.0f ? "..." : ""));
        }
    }
    tb_destroy(t);
    free(audio);
    return 0;
}
