/*
 * adamrig.c -- adamcore's headless runner (~/Workspace/adamcore,
 * cli/adamcore-cli.c), cut down for the ticker's rig, plus
 * --dump-every N PREFIX: all RAM, VRAM and the VDP's registers every N
 * frames, as PREFIX<frame>.ram (65536 bytes, as the CPU sees them) and
 * PREFIX<frame>.vram (16384 bytes, then R0-R7), which emu/adam/screen.py
 * reads.
 *
 * Built by emu/adam/run.sh against ~/Workspace/adamcore/build/
 * libadamcore.a.
 *
 * adamcore - Linux development runner
 * Copyright (C) 2026 Thomas Cherryhomes
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "adamcore.h"
#include "adamcore_debug.h"

static void write_ppm(const char *path, const uint16_t *fb, int w, int h)
{
    FILE *fp = fopen(path, "wb");
    int i;
    if (!fp) return;
    fprintf(fp, "P6\n%d %d\n255\n", w, h);
    for (i = 0; i < w * h; i++) {
        uint16_t p = fb[i];
        unsigned char rgb[3];
        rgb[0] = (unsigned char)(((p >> 11) & 0x1F) << 3);
        rgb[1] = (unsigned char)(((p >> 5) & 0x3F) << 2);
        rgb[2] = (unsigned char)((p & 0x1F) << 3);
        fwrite(rgb, 1, 3, fp);
    }
    fclose(fp);
}

/* Through adamcore's debug API, not its struct: libadamcore.a may be
   older than the headers (a dump through the struct came out 8 bytes off). */
static void dump(const adamcore *c, const char *prefix, int f)
{
    static uint8_t mem[65536];
    uint8_t regs[8], status;
    uint16_t addr;
    char path[600];
    FILE *fp;

    adamcore_peek_block(c, 0, mem, sizeof(mem));        /* as the CPU sees it */
    snprintf(path, sizeof(path), "%s%06d.ram", prefix, f);
    if ((fp = fopen(path, "wb"))) {
        fwrite(mem, 1, sizeof(mem), fp);
        fclose(fp);
    }
    adamcore_vdp_state(c, regs, &status, &addr);
    snprintf(path, sizeof(path), "%s%06d.vram", prefix, f);
    if ((fp = fopen(path, "wb"))) {
        fwrite(adamcore_vdp_vram(c), 1, 16384, fp);
        fwrite(regs, 1, 8, fp);
        fclose(fp);
    }
}

int main(int argc, char **argv)
{
    adamcore_config cfg;
    adamcore *c;
    int frames = 600, ppm_every = 0, dump_every = 0, stdin_keys = 0, throttle = 0;
    const char *ppm_prefix = NULL, *dump_prefix = NULL, *wav = NULL;
    int i;

    memset(&cfg, 0, sizeof(cfg));
    cfg.start_machine = ADAMCORE_MACHINE_ADAM;
    cfg.audio_rate = 44100;

    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "-os7")) cfg.os7_rom_path = argv[++i];
        else if (!strcmp(a, "-eos")) cfg.eos_rom_path = argv[++i];
        else if (!strcmp(a, "-wp")) cfg.wp_rom_path = argv[++i];
        else if (!strcmp(a, "-fujinet")) cfg.boip_listen_port = atoi(argv[++i]);
        else if (!strcmp(a, "--frames")) frames = atoi(argv[++i]);
        else if (!strcmp(a, "--ppm-every")) { ppm_every = atoi(argv[++i]); ppm_prefix = argv[++i]; }
        else if (!strcmp(a, "--dump-every")) { dump_every = atoi(argv[++i]); dump_prefix = argv[++i]; }
        else if (!strcmp(a, "--wav")) wav = argv[++i];
        else if (!strcmp(a, "--stdin-keys")) stdin_keys = 1;
        else if (!strcmp(a, "--throttle")) throttle = 1;
        else { fprintf(stderr, "unknown arg %s\n", a); return 2; }
    }

    c = adamcore_create(&cfg);
    if (!c) { fprintf(stderr, "adamcore_create failed (ROM paths?)\n"); return 1; }
    if (stdin_keys)
        fcntl(0, F_SETFL, O_NONBLOCK);

    {
        FILE *wf = NULL;
        long wav_samples = 0;
        int16_t abuf[1024];
        struct timespec next;
        int f;

        if (wav && (wf = fopen(wav, "wb")))
            fseek(wf, 44, SEEK_SET);    /* the header, at the end */
        clock_gettime(CLOCK_MONOTONIC, &next);
        for (f = 0; f < frames; f++) {
            if (throttle) {
                next.tv_nsec += 16688000;       /* 59.922 Hz */
                while (next.tv_nsec >= 1000000000L) {
                    next.tv_nsec -= 1000000000;
                    next.tv_sec++;
                }
                clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL);
            }
            adamcore_run_frame(c);
            if (stdin_keys) {
                unsigned char kb[64];
                ssize_t n = read(0, kb, sizeof(kb)), k;
                for (k = 0; k < n; k++)
                    adamcore_inject_key(c, kb[k] == '\n' ? 0x0D : kb[k]);
            }
            if (wf) {
                int want = 736;                 /* 44100 / 59.922 */
                while (want > 0) {
                    int chunk = want > 1024 ? 1024 : want;
                    adamcore_render_audio(c, abuf, chunk);
                    fwrite(abuf, 2, (size_t)chunk, wf);
                    wav_samples += chunk;
                    want -= chunk;
                }
            }
            if (ppm_every && f % ppm_every == 0) {
                char path[600];
                int w, h;
                const uint16_t *fb = adamcore_framebuffer(c, &w, &h);
                snprintf(path, sizeof(path), "%s%06d.ppm", ppm_prefix, f);
                write_ppm(path, fb, w, h);
            }
            if (dump_every && f % dump_every == 0)
                dump(c, dump_prefix, f);
        }
        if (dump_every)
            dump(c, dump_prefix, f);
        if (wf) {
            uint32_t data = (uint32_t)(wav_samples * 2), riff = data + 36;
            uint32_t rate = 44100, brate = 44100 * 2;
            uint16_t align = 2, bits = 16, fmt = 1, ch = 1;
            fseek(wf, 0, SEEK_SET);
            fwrite("RIFF", 1, 4, wf); fwrite(&riff, 4, 1, wf);
            fwrite("WAVEfmt ", 1, 8, wf);
            riff = 16; fwrite(&riff, 4, 1, wf);
            fwrite(&fmt, 2, 1, wf); fwrite(&ch, 2, 1, wf);
            fwrite(&rate, 4, 1, wf); fwrite(&brate, 4, 1, wf);
            fwrite(&align, 2, 1, wf); fwrite(&bits, 2, 1, wf);
            fwrite("data", 1, 4, wf); fwrite(&data, 4, 1, wf);
            fclose(wf);
        }
    }
    adamcore_destroy(c);
    return 0;
}
