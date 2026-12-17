/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SZPIEG) */
/* SZPIEG's engine: a cheap toy keyboard, on purpose. No JUCE here (tests/engine_tests.cpp runs it alone).
 *
 * - The power: six AA cells in the back, all six in or nothing works. Power-on time drains them; low cells sag the
 *   pitch, choke the speaker and make the thing die more often. It dies anyway, now and then, without asking.
 * - The cable: a half-seated jack. Unseated it crackles, hums and drops out; seated it is (almost) quiet - and slips
 *   a little now and then.
 * - The noise floor: hiss and mains hum all the time the cable is in, louder with the power on. Dark (no hiss above
 *   ~6 kHz): bad, never shrill.
 * - The keys: 49 (C2..C6). Per instance a few are dead and a few stick (they let go on their next press, a
 *   transport stop or all-notes-off).
 * - The sound: one "piano": a few partials, a buzzing loop, 8 bit at 11 kHz with its aliasing, each key a little
 *   out of tune, 4 voices that steal with a click, a tiny rattling speaker.
 * - The way out: NaN/Inf -> silence and a clean restart, no DC, a peak limiter at -3 dBFS, highs above ~5 kHz held
 *   down. */
#pragma once
#include <cstdint>

namespace sz {

constexpr int LOW_KEY = 36, NKEYS = 49, NVOICE = 4, NCELLS = 6;

struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed = 0x5a17u) : s(seed ? seed : 1u) {}
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float)(next() >> 8) * (1.0f / 16777216.0f); }      /* 0..1 */
    float bi() { return uni() * 2.0f - 1.0f; }                               /* -1..1 */
};

enum KeyFault : uint8_t { K_OK = 0, K_DEAD = 1, K_STICKY = 2 };

/* what is kept with the project (and shown by the panel) */
struct Persist {
    uint8_t cells = 0;        /* bit per cell slot: inserted */
    float charge = 1.0f;      /* of the cells that are in (1: fresh) */
    float seat = 0.35f;       /* the jack: 0 out .. 1 fully in */
    bool cover = true;        /* the battery cover is on */
    uint32_t seed = 0;        /* this instance's own broken keys */
};

class Engine
{
public:
    void prepare(double sampleRate);
    void reset();
    void setSeed(uint32_t seed);              /* picks the dead and sticky keys */

    void noteOn(int note, int vel);
    void noteOff(int note);
    void allNotesOff();                        /* (also frees the sticky keys) */
    void pressPower();                         /* the POWER button: the one that works */
    void setVolume(float v) { volume = v; }    /* 0..1 */

    void insertCell(int slot);
    void removeCell(int slot);
    void freshCells();                         /* a new set: charge back to 1 */
    void setSeat(float s);
    void setCover(bool on) { st.cover = on; }

    void process(float *l, float *r, int n);

    const Persist &state() const { return st; }
    void setState(const Persist &p);
    bool allCells() const { return st.cells == (1u << NCELLS) - 1u; }
    bool powered() const { return on; }
    bool booting() const { return bootLeft > 0; }
    float sag() const { return sagNow; }       /* 0 .. ~1: how much the cells give in right now (the panel's flicker) */
    KeyFault fault(int note) const;
    bool keyDown(int note) const;              /* (the panel's keys: down or stuck) */
    int deaths() const { return deathCount; }

    /* tests */
    float testDieRate = -1.0f;                 /* >= 0: overrides the chance to die per second */

private:
    struct Voice {
        int note = -1;
        float phase = 0, inc = 0, amp = 0, env = 0, age = 0;
        bool held = false, stuck = false;
        float detune = 1.0f;
    };
    double sr = 48000.0;
    Persist st;
    Rng rng{0x5a17u}, noiseRng{0x1234567u};
    KeyFault faults[NKEYS] = {};
    float tune[NKEYS] = {};
    Voice voices[NVOICE];
    int nextVoice = 0;

    bool on = false;
    int bootLeft = 0, offFor = 0, deathCount = 0;
    float volume = 0.8f;

    /* the 11 kHz, 8-bit sample clock */
    float holdPhase = 0, held = 0;
    /* noise floor */
    float pinkB[3] = {}, hissLp = 0, humPh = 0, buzzPh = 0;
    /* cable */
    float crackle = 0, dropGain = 1, dropTarget = 1, slipTimer = 0;
    /* speaker */
    float bp1 = 0, bp2 = 0, lp1 = 0, lp2 = 0, hpX = 0, hpY = 0, deHi = 0;
    float sagNow = 0;
    /* out */
    float lim = 1.0f, dcX = 0, dcY = 0;
    float secAcc = 0;
    double powerTime = 0;

    float renderVoices();
    void die();
};

} // namespace sz
