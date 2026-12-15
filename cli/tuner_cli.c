/*
 * tuner-cli - a minimal command-line tuner built on TunerBase.
 *
 *   tuner-cli [chromatic|guitar|bass] [--plain]
 *
 * Captures the default microphone and rewrites one line:
 *
 *   > A2  +1.2 cents
 *
 * Green when within the in-tune threshold. --plain disables colours
 * (they are also off when the output is not a terminal). Ctrl+C quits.
 */
#define MINIAUDIO_IMPLEMENTATION
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_ENGINE
#define MA_NO_NODE_GRAPH
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_JACK  /* avoid noisy "jack server is not running" messages */
#include "miniaudio.h"

#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <io.h>
#define isatty _isatty
#define fileno _fileno
#else
#include <unistd.h>
#endif

#include "tunerbase.h"

static const float kGuitar[6] = {82.41f, 110.0f, 146.83f, 196.0f, 246.94f, 329.63f};
static const float kBass[4] = {41.20f, 55.0f, 73.42f, 98.0f};
static const float kInTuneCents = 5.0f;

/* Shared between the audio thread and the display loop. */
static tb_t *g_tuner = NULL;
static ma_mutex g_lock;
static tb_result g_latest;
static volatile sig_atomic_t g_quit = 0;

static void on_signal(int sig) {
    (void)sig;
    g_quit = 1;
}

/* Audio thread: feed the engine and publish a copy of each new result. */
static void on_audio(ma_device *device, void *output, const void *input, ma_uint32 frames) {
    (void)device;
    (void)output;
    if (!input) return;
    if (tb_process_f32(g_tuner, (const float *)input, (int)frames) > 0) {
        tb_result r;
        tb_get_result(g_tuner, &r);
        ma_mutex_lock(&g_lock);
        g_latest = r;
        ma_mutex_unlock(&g_lock);
    }
}

static void draw(const tb_result *r, int color) {
    const char *on = "", *off = "";
    if (!r->note_on) {
        printf("\r> --\x1b[K");
    } else {
        if (color && fabsf(r->cents) <= kInTuneCents) {
            on = "\x1b[32m"; /* green */
            off = "\x1b[0m";
        }
        printf("\r> %s%s%d  %+.1f cents%s\x1b[K", on, r->note_name, r->octave, r->cents, off);
    }
    fflush(stdout);
}

int main(int argc, char **argv) {
    const char *mode = "chromatic";
    int color = isatty(fileno(stdout));
    int i;

    for (i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--plain")) {
            color = 0;
        } else if (!strcmp(argv[i], "chromatic") || !strcmp(argv[i], "guitar") || !strcmp(argv[i], "bass")) {
            mode = argv[i];
        } else {
            fprintf(stderr, "usage: %s [chromatic|guitar|bass] [--plain]\n", argv[0]);
            return 2;
        }
    }

    /* Open the default microphone at its native rate, mono float. */
    ma_device_config dc = ma_device_config_init(ma_device_type_capture);
    dc.capture.format = ma_format_f32;
    dc.capture.channels = 1;
    dc.sampleRate = 0; /* device default */
    dc.dataCallback = on_audio;

    ma_device device;
    if (ma_device_init(NULL, &dc, &device) != MA_SUCCESS) {
        fprintf(stderr, "tuner-cli: cannot open the microphone\n");
        return 1;
    }

    /* Create the engine for the rate the device actually uses. */
    tb_config cfg = tb_default_config((float)device.sampleRate);
    if (!strcmp(mode, "guitar")) {
        cfg.min_hz = 60.0f;
        cfg.max_hz = 1400.0f;
    } else if (!strcmp(mode, "bass")) {
        cfg.window_seconds = 0.15f;
        cfg.min_hz = 28.0f;
        cfg.max_hz = 400.0f;
    }
    cfg.in_tune_cents = kInTuneCents;

    tb_status st;
    g_tuner = tb_create(&cfg, NULL, 0, &st);
    if (!g_tuner) {
        fprintf(stderr, "tuner-cli: %s\n", tb_status_string(st));
        ma_device_uninit(&device);
        return 1;
    }
    if (!strcmp(mode, "guitar")) tb_set_tuning(g_tuner, kGuitar, 6);
    if (!strcmp(mode, "bass")) tb_set_tuning(g_tuner, kBass, 4);
    tb_get_result(g_tuner, &g_latest);

    ma_mutex_init(&g_lock);
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    if (ma_device_start(&device) != MA_SUCCESS) {
        fprintf(stderr, "tuner-cli: cannot start the microphone\n");
        ma_device_uninit(&device);
        tb_destroy(g_tuner);
        return 1;
    }

    printf("tuner-cli  %s, %u Hz  (Ctrl+C to quit)\n", mode, device.sampleRate);

    /* Display loop: about 30 refreshes per second. */
    while (!g_quit) {
        tb_result r;
        ma_mutex_lock(&g_lock);
        r = g_latest;
        ma_mutex_unlock(&g_lock);
        draw(&r, color);
        ma_sleep(33);
    }

    printf("\n");
    ma_device_uninit(&device); /* stops the audio thread before the engine goes away */
    ma_mutex_uninit(&g_lock);
    tb_destroy(g_tuner);
    return 0;
}
