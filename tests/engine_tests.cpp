/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SZPIEG) */
/* SZPIEG's engine alone: the jokes must work, and nothing may hurt. */
#include "Szpieg.h"
#include <cmath>
#include <cstdio>
#include <vector>

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } else std::printf("ok: %s\n", msg); } while (0)

static float run(sz::Engine &e, double secs, float *rmsOut = nullptr)
{
    const int B = 480;
    std::vector<float> l(B), r(B);
    float peak = 0; double sq = 0; long cnt = 0;
    for (int b = 0; b < (int)(secs * 48000 / B); b++) {
        e.process(l.data(), r.data(), B);
        for (int i = 0; i < B; i++) {
            if (!std::isfinite(l[i])) return 99.0f;
            peak = std::fmax(peak, std::fabs(l[i]));
            sq += l[i] * l[i]; cnt++;
        }
    }
    if (rmsOut) *rmsOut = (float)std::sqrt(sq / (cnt ? cnt : 1));
    return peak;
}

static sz::Engine ready(float seat = 1.0f)
{
    sz::Engine e;
    e.prepare(48000);
    sz::Persist p; p.seed = 42; p.seat = seat;
    e.setState(p);
    e.testDieRate = 0.0f;
    for (int c = 0; c < sz::NCELLS; c++) e.insertCell(c);
    run(e, 1.0);
    return e;
}

static int okKey(const sz::Engine &e, int from)
{
    for (int n = from; n < sz::LOW_KEY + sz::NKEYS; n++)
        if (e.fault(n) == sz::K_OK) return n;
    return -1;
}

int main()
{
    {   /* no batteries: dead, POWER does nothing, notes do nothing */
        sz::Engine e; e.prepare(48000); sz::Persist p; p.seed = 42; e.setState(p);
        e.pressPower(); run(e, 1.0);
        CHECK(!e.powered(), "no cells: POWER does nothing");
    }
    {   /* five of six: still dead; the sixth switches it on */
        sz::Engine e; e.prepare(48000); sz::Persist p; p.seed = 42; e.setState(p);
        for (int c = 0; c < 5; c++) e.insertCell(c);
        run(e, 1.0);
        CHECK(!e.powered(), "five cells: still off");
        e.insertCell(5); run(e, 1.0);
        CHECK(e.powered(), "sixth cell: it comes on");
        e.removeCell(2);
        CHECK(!e.powered(), "a cell out: off at once");
    }
    {   /* a working key plays; a dead key does not */
        auto e = ready();
        float quiet; run(e, 0.5, &quiet);
        int k = okKey(e, 60);
        e.noteOn(k, 100); float loud; run(e, 0.5, &loud);
        CHECK(loud > quiet * 1.5f, "a good key sounds over the noise floor");
        e.allNotesOff(); run(e, 1.0);
        int dead = -1;
        for (int n = sz::LOW_KEY; n < sz::LOW_KEY + sz::NKEYS; n++) if (e.fault(n) == sz::K_DEAD) { dead = n; break; }
        e.noteOn(dead, 100);
        CHECK(!e.keyDown(dead), "a dead key does nothing");
    }
    {   /* a sticky key hangs after note-off, lets go on its next press and on all-notes-off */
        auto e = ready();
        int st = -1;
        for (int n = sz::LOW_KEY; n < sz::LOW_KEY + sz::NKEYS; n++) if (e.fault(n) == sz::K_STICKY) { st = n; break; }
        e.noteOn(st, 100); e.noteOff(st);
        CHECK(e.keyDown(st), "sticky key hangs");
        e.noteOn(st, 100);
        CHECK(e.keyDown(st), "pressed again: plays again");
        e.noteOff(st); e.allNotesOff();
        CHECK(!e.keyDown(st), "all notes off frees it");
    }
    {   /* the faults: 5 dead, 3 sticky, the same for the same seed */
        auto a = ready(), b = ready();
        int d = 0, s = 0, same = 1;
        for (int n = sz::LOW_KEY; n < sz::LOW_KEY + sz::NKEYS; n++) {
            d += a.fault(n) == sz::K_DEAD; s += a.fault(n) == sz::K_STICKY;
            same &= a.fault(n) == b.fault(n);
        }
        CHECK(d == 5 && s == 3 && same, "5 dead + 3 sticky keys, kept per instance");
    }
    {   /* it dies on its own, and POWER brings it back */
        auto e = ready();
        e.testDieRate = 50.0f;
        run(e, 1.0);
        CHECK(!e.powered() && e.deaths() > 0, "it dies by itself");
        e.testDieRate = 0.0f;
        e.pressPower(); run(e, 1.0);
        CHECK(e.powered(), "POWER brings it back");
    }
    {   /* the cable: unplugged = silence; half in = louder trouble than fully in */
        auto e = ready(0.0f);
        float rms; run(e, 1.0, &rms);
        CHECK(rms < 1e-6f, "unplugged: silence");
        auto half = ready(0.4f), full = ready(1.0f);
        float rh, rf; run(half, 3.0, &rh); run(full, 3.0, &rf);
        CHECK(rh > rf * 1.2f, "half-seated cable: more noise than seated");
        CHECK(rf > 0.01f, "seated: the noise floor is still there (high)");
    }
    {   /* flat cells: it dies and will not come back until new ones go in */
        auto e = ready();
        sz::Persist p = e.state(); p.charge = 0.0f; e.setState(p);
        e.pressPower(); run(e, 0.5);
        CHECK(!e.powered(), "flat cells: no power");
        for (int c = 0; c < sz::NCELLS; c++) e.removeCell(c);
        for (int c = 0; c < sz::NCELLS; c++) e.insertCell(c);
        run(e, 1.0);
        CHECK(e.powered() && e.state().charge > 0.99f, "a new set: on again");
    }
    {   /* hearing: the worst case stays at or under -3 dBFS and finite */
        auto e = ready(0.3f);
        e.setVolume(1.0f);
        for (int n = sz::LOW_KEY; n < sz::LOW_KEY + sz::NKEYS; n += 3) e.noteOn(n, 127);
        float peak = run(e, 4.0);
        CHECK(peak <= 0.7080f, "everything at once: <= -3 dBFS, finite");
    }
    std::printf(fails ? "\n%d FAILED\n" : "\nall ok\n", fails);
    return fails ? 1 : 0;
}
