/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SZPIEG) */
#include "Szpieg.h"
#include <cmath>
#include <algorithm>

namespace sz {

static constexpr float TWO_PI = 6.28318530718f;
static constexpr float ROM_RATE = 11025.0f;   /* the toy's sample clock */
static constexpr float CEILING = 0.7079f;     /* -3 dBFS */

void Engine::prepare(double sampleRate)
{
    sr = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void Engine::reset()
{
    for (auto &v : voices) v = Voice();
    holdPhase = held = 0;
    for (auto &b : pinkB) b = 0;
    hissLp = humPh = buzzPh = 0;
    crackle = 0; dropGain = dropTarget = 1;
    bp1 = bp2 = lp1 = lp2 = hpX = hpY = deHi = 0;
    lim = 1.0f; dcX = dcY = 0;
    sagNow = 0;
}

void Engine::setSeed(uint32_t seed)
{
    st.seed = seed ? seed : 0xC0FFEEu;
    Rng r(st.seed);
    for (int k = 0; k < NKEYS; k++) {
        faults[k] = K_OK;
        tune[k] = std::pow(2.0f, r.bi() * 28.0f / 1200.0f);   /* each key its own few cents off */
    }
    auto pick = [&](KeyFault f, int count) {
        for (int i = 0; i < count;) {
            int k = 2 + (int)(r.uni() * (NKEYS - 4));
            if (faults[k] == K_OK) { faults[k] = f; i++; }
        }
    };
    pick(K_DEAD, 5);
    pick(K_STICKY, 3);
}

void Engine::setState(const Persist &p)
{
    st = p;
    st.charge = std::clamp(st.charge, 0.0f, 1.0f);
    st.seat = std::clamp(st.seat, 0.0f, 1.0f);
    setSeed(st.seed);
    on = false;                      /* a project opens with the toy off: press POWER */
    bootLeft = offFor = 0;
}

KeyFault Engine::fault(int note) const
{
    int k = note - LOW_KEY;
    return k >= 0 && k < NKEYS ? faults[k] : K_OK;
}

bool Engine::keyDown(int note) const
{
    for (auto &v : voices)
        if (v.note == note && v.held) return true;
    return false;
}

static int fold(int note)
{
    while (note < LOW_KEY) note += 12;
    while (note >= LOW_KEY + NKEYS) note -= 12;
    return note;
}

void Engine::noteOn(int note, int vel)
{
    note = fold(note);
    int k = note - LOW_KEY;
    /* a sticky key lets go when it is pressed again (whether it plays or not) */
    for (auto &v : voices)
        if (v.note == note && v.stuck) { v.stuck = false; v.held = false; }
    if (!on || bootLeft > 0 || faults[k] == K_DEAD || vel <= 0)
        return;
    Voice &v = voices[nextVoice];             /* round robin: the oldest goes, mid-note, with its click */
    nextVoice = (nextVoice + 1) % NVOICE;
    v.note = note;
    v.held = true;
    v.stuck = false;
    v.phase = 0;
    v.age = 0;
    v.env = 1.0f;
    v.detune = tune[k];
    v.amp = vel > 96 ? 1.0f : 0.62f;          /* two loudness steps: what "touch response" means here */
    v.inc = 440.0f * std::pow(2.0f, (note - 69) / 12.0f) * tune[k] / ROM_RATE;
}

void Engine::noteOff(int note)
{
    note = fold(note);
    for (auto &v : voices)
        if (v.note == note && v.held && !v.stuck) {
            if (faults[note - LOW_KEY] == K_STICKY) v.stuck = true;
            else v.held = false;
        }
}

void Engine::allNotesOff()
{
    for (auto &v : voices) { v.held = false; v.stuck = false; }
}

void Engine::pressPower()
{
    if (on || bootLeft > 0) {
        on = false; bootLeft = 0;
        for (auto &v : voices) v = Voice();
        return;
    }
    if (!allCells() || st.charge <= 0.01f) return;   /* nothing happens: that's the joke */
    bootLeft = (int)(sr * 0.7);
}

void Engine::insertCell(int slot)
{
    if (slot < 0 || slot >= NCELLS) return;
    if (st.cells == 0) st.charge = 1.0f;   /* the first one in: a new set from the pack */
    st.cells |= (uint8_t)(1u << slot);
    if (allCells() && !on && bootLeft == 0) pressPower();   /* the last one in: it comes on */
}

void Engine::removeCell(int slot)
{
    if (slot < 0 || slot >= NCELLS) return;
    st.cells &= (uint8_t)~(1u << slot);
    if (on || bootLeft > 0) { on = false; bootLeft = 0; for (auto &v : voices) v = Voice(); }
}

void Engine::freshCells() { st.charge = 1.0f; }

void Engine::setSeat(float s) { st.seat = std::clamp(s, 0.0f, 1.0f); }

void Engine::die()
{
    on = false;
    bootLeft = 0;
    deathCount++;
    for (auto &v : voices) v = Voice();
    crackle += 0.12f;                 /* the pop of the rails going down */
}

float Engine::renderVoices()
{
    float sum = 0.0f, pitch = 1.0f - 0.035f * sagNow;
    const float dt = 1.0f / ROM_RATE;
    for (auto &v : voices) {
        if (v.note < 0) continue;
        v.age += dt;
        /* the "piano": a quick strike that falls to a thin sustain, a little loop that buzzes in it */
        float target = v.held ? 0.0f : -1.0f;
        if (v.held) v.env *= std::exp(-dt / (v.age < 0.4f ? 0.35f : 3.5f));
        else v.env *= std::exp(-dt / 0.07f);
        (void)target;
        if (v.env < 0.002f) { v.note = -1; continue; }
        v.phase += v.inc * pitch;
        v.phase -= std::floor(v.phase);
        float p = v.phase * TWO_PI;
        float bright = std::exp(-v.age * 6.0f);
        float s = std::sin(p) + (0.55f + 0.3f * bright) * std::sin(2.0f * p) + 0.32f * bright * std::sin(3.0f * p)
                + 0.22f * std::sin(4.03f * p) + 0.12f * bright * std::sin(7.1f * p);
        float loop = std::fmod(v.age, 0.043f) / 0.043f;           /* the badly cut sustain loop */
        float buzz = v.age > 0.25f ? (1.0f - 0.35f * loop) : 1.0f;
        sum += s * v.env * v.amp * buzz * 0.2f;
    }
    return sum;
}

void Engine::process(float *l, float *r, int n)
{
    const float isr = (float)(1.0 / sr);
    const float holdInc = ROM_RATE * isr;
    for (int i = 0; i < n; i++) {
        /* ---- once in a while: the random things ---- */
        secAcc += isr;
        if (secAcc >= 0.05f) {
            secAcc -= 0.05f;
            float bad = 1.0f - st.seat;
            if (on) {
                float rate = testDieRate >= 0.0f ? testDieRate : 1.0f / 50.0f + (1.0f - st.charge) * 0.12f + sagNow * 0.03f;
                if (rng.uni() < rate * 0.05f) die();
                if (st.charge <= 0.0f) die();
                /* the jack works its way out again */
                slipTimer += 0.05f;
                if (slipTimer > 70.0f && rng.uni() < 0.01f) {
                    st.seat = std::max(0.55f, st.seat - 0.08f - 0.1f * rng.uni());
                    slipTimer = 0;
                }
            }
            /* the cable: drop-outs */
            if (bad > 0.04f && rng.uni() < bad * 0.18f) dropTarget = rng.uni() * 0.35f;
            else if (rng.uni() < 0.35f) dropTarget = 1.0f;
        }
        if (on) {
            powerTime += isr;
            int active = 0;
            for (auto &v : voices) if (v.note >= 0) active++;
            st.charge -= isr * (1.0f / (25.0f * 60.0f)) * (1.0f + 0.25f * active);
            if (st.charge < 0.0f) st.charge = 0.0f;
            float want = 0.08f * active + (1.0f - st.charge) * 0.7f;
            sagNow += (want - sagNow) * 0.0005f;
        } else {
            sagNow *= 0.999f;
        }
        if (bootLeft > 0 && --bootLeft == 0) { on = true; crackle += 0.08f; }

        float plugged = st.seat > 0.05f ? 1.0f : 0.0f;
        float bad = 1.0f - st.seat;
        if (bad < 0.03f) bad = 0.0f;

        /* ---- the toy itself, at 11 kHz and 8 bit ---- */
        holdPhase += holdInc;
        if (holdPhase >= 1.0f) {
            holdPhase -= 1.0f;
            float x = renderVoices();
            x = std::clamp(x, -1.0f, 1.0f);
            held = std::round(x * 63.0f) / 63.0f;      /* (not even 8 bits really) */
        }
        float tone = held * volume * (1.0f - 0.35f * sagNow);

        /* ---- the noise floor: hiss (dark), hum, the display's buzz ---- */
        float w = noiseRng.bi();
        pinkB[0] = 0.99765f * pinkB[0] + w * 0.0990460f;
        pinkB[1] = 0.96300f * pinkB[1] + w * 0.2965164f;
        pinkB[2] = 0.57000f * pinkB[2] + w * 1.0526913f;
        float pink = (pinkB[0] + pinkB[1] + pinkB[2] + w * 0.1848f) * 0.2f;
        hissLp += (pink - hissLp) * 0.45f;
        humPh += 50.0f * isr; humPh -= std::floor(humPh);
        float hum = std::fabs(std::sin(humPh * TWO_PI)) - 0.637f;     /* rectified: a fat 100 Hz with its harmonics */
        buzzPh += 100.0f * isr; buzzPh -= std::floor(buzzPh);
        float buzz = (on && buzzPh < 0.08f) ? 0.5f : 0.0f;
        float floorLevel = on ? 1.0f : 0.35f;
        float noise = (hissLp * 0.028f + hum * (0.012f + 0.04f * bad) + buzz * 0.003f) * floorLevel;

        /* ---- the cable: crackle and drop-outs ---- */
        if (bad > 0.0f && noiseRng.uni() < bad * 0.0006f) crackle += bad * (0.05f + 0.12f * noiseRng.uni());
        float crk = crackle * noiseRng.bi();
        crackle *= 0.985f;
        dropGain += (dropTarget - dropGain) * 0.02f;
        float g = bad > 0.0f ? dropGain : 1.0f;

        /* ---- the speaker: no lows, a honk at 1.3 kHz, nothing up high, and it rattles ---- */
        float x = tone * g;
        hpY = 0.97f * (hpY + x - hpX); hpX = x;                    /* ~240 Hz high-pass */
        float f1 = 2.0f * std::sin(3.14159f * 1300.0f * isr);
        float hp = hpY - lp1 - 0.6f * bp1;                         /* SVF, Q ~1.7 */
        bp1 += f1 * hp; lp1 += f1 * bp1;
        float spk = hpY * 0.6f + bp1 * 0.9f;
        float fl = 1.0f - std::exp(-TWO_PI * 4200.0f * isr);
        lp2 += (spk - lp2) * fl; bp2 += (lp2 - bp2) * fl;          /* 2 x one-pole: ~4 kHz */
        spk = bp2;
        if (std::fabs(spk) > 0.18f)                                 /* the cone hits its frame */
            spk += (spk > 0 ? 1.0f : -1.0f) * (std::fabs(spk) - 0.18f) * noiseRng.uni() * 0.6f;
        spk = std::tanh(spk * 1.6f + 0.15f) - std::tanh(0.15f);

        float y = (spk + noise + crk) * plugged;

        /* ---- the way out ---- */
        if (!std::isfinite(y)) { reset(); y = 0.0f; }
        dcY = y - dcX + 0.9995f * dcY; dcX = y; y = dcY;           /* no DC */
        deHi += (y - deHi) * (1.0f - std::exp(-TWO_PI * 5000.0f * isr));
        y = deHi;                                                  /* nothing shrill */
        float a = std::fabs(y) * lim;
        if (a > CEILING) lim = CEILING / std::fabs(y);
        else lim += (1.0f - lim) * 0.0002f;
        y *= lim;
        y = std::clamp(y, -CEILING, CEILING);
        l[i] = y;
        if (r) r[i] = y;
    }
}

} // namespace sz
