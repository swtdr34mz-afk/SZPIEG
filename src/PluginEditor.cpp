/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SZPIEG) */
#include "PluginEditor.h"
#include "TipsText.h"
#include "WindowSize.h"
#include "BinaryData.h"
#include "../common/SwtdPicture.h"

using juce::Colour;
using R = juce::Rectangle<float>;
using P = juce::Point<float>;

static const char *PLUGIN = "SZPIEG";
static const int WHITE_OF[12] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6};
static constexpr float KX0 = 46.0f, KW = 21.0f, KY = 116.0f, KH = 98.0f;

SzpiegEditor::SzpiegEditor(SzpiegProcessor &p) : AudioProcessorEditor(p), proc(p), lcdRng(0x5397)
{
    fBold = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansBold_ttf, BinaryData::FiraSansBold_ttfSize);
    fBlack = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansExtraBold_ttf, BinaryData::FiraSansExtraBold_ttfSize);
    fMono = juce::Typeface::createSystemTypefaceFor(BinaryData::AnonymousProBold_ttf, BinaryData::AnonymousProBold_ttfSize);
    canvas = juce::Image(juce::Image::RGB, W, H, true, juce::SoftwareImageType());   /* (pixels written later: software) */
    for (auto &l : lcd) l = "              ";
    scrambleLcd();

    help.kofiNear(22.0f / 15.0f, 0.0f);
    addAndMakeVisible(help);
    tips = std::make_unique<swtd::Tips>(this, [this](juce::Component &c, juce::Point<int> at) {
        swtd::Found f;
        if (&c != this) return f;
        auto cp = toCanvas(at.toFloat());
        f.label = hitName(cp);
        if (f.label == "VOLUME") f.param = proc.volumeParam;
        return f;
    }, "szpieg", kTips);

    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio((double)W / H);
    getConstrainer()->setSizeLimits(W, H, W * 4, H * 4);
    float s = proc.uiScaleSet ? proc.uiScale.load() : (float)winsize::last(PLUGIN, 2.0);
    s = juce::jlimit(1.0f, 4.0f, s);
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    swtd::fitToScreen(*this);
    render();
    startTimerHz(20);
}

SzpiegEditor::~SzpiegEditor()
{
    stopTimer();
    if (heldNote >= 0) proc.keyboardState.noteOff(1, heldNote, 0.0f);
}

void SzpiegEditor::resized()
{
    float s = (float)getWidth() / W;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember(PLUGIN, s);
    help.place(639.0f / W, 11.0f / H, 15.0f / W);
}

juce::Point<float> SzpiegEditor::toCanvas(P p) const
{
    return { p.x * W / juce::jmax(1, getWidth()), p.y * H / juce::jmax(1, getHeight()) };
}

void SzpiegEditor::paint(juce::Graphics &g)
{
    g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);   /* big square pixels, as it should be */
    g.drawImage(canvas, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
}

/* ------------------------------------------------------------------------------------------------ state --- */
void SzpiegEditor::timerCallback()
{
    tick++;
    bool on = proc.powered.load();
    if (on && tick % 2 == 0) scrambleLcd();
    int sig = (on ? 1 : 0) | (proc.booting.load() ? 2 : 0) | (proc.cover.load() ? 4 : 0) | (proc.cells.load() << 3)
              | (proc.uiView.load() << 10) | ((int)(proc.seat.load() * 40.0f) << 11);
    auto keys = proc.keysDown.load();
    if (sig != lastSig || keys != lastKeys || on || tick % 2 == 0) {   /* (the header's marquee moves too) */
        lastSig = sig;
        lastKeys = keys;
        render();
        repaint();
    }
}

void SzpiegEditor::scrambleLcd()
{
    static const char *junk = "#?%&@[]{}<>|/\\:;=+*~^0123456789ABCDEFGHJKLMNPRSTUVWXYZ    ";
    static const char *seeds[4] = {"[S?NG]  S#S T1", " 2?:Nu#cr%ck?r", "P!AN0/CL@SS1C ", "BA?K   -    + "};
    int n = (int)std::strlen(junk);
    for (int l = 0; l < 4; l++) {
        if (lcd[l].trim().isEmpty()) lcd[l] = seeds[l];
        for (int k = 0; k < 3; k++) {
            int i = lcdRng.nextInt(14);
            lcd[l] = lcd[l].substring(0, i) + juce::String::charToString((juce::juce_wchar)junk[lcdRng.nextInt(n)]) + lcd[l].substring(i + 1);
        }
    }
}

/* ------------------------------------------------------------------------------------------------ draw --- */
void SzpiegEditor::render()
{
    juce::Graphics g(canvas);
    drawDesk(g);
    if (proc.uiView.load() == 0) drawFront(g);
    else drawBack(g);
    drawHeader(g);
    quantize();
}

/* 1997: 216 colours, a 4x4 Bayer dither */
void SzpiegEditor::quantize()
{
    static const int bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    juce::Image::BitmapData bd(canvas, juce::Image::BitmapData::readWrite);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            auto c = bd.getPixelColour(x, y);
            float t = (bayer[y & 3][x & 3] + 0.5f) / 16.0f - 0.5f;
            auto q = [t](juce::uint8 v) {
                float f = v / 51.0f + t;
                return (juce::uint8)(juce::jlimit(0, 5, (int)std::lround(f)) * 51);
            };
            bd.setPixelColour(x, y, Colour(q(c.getRed()), q(c.getGreen()), q(c.getBlue())));
        }
}

void SzpiegEditor::bevel(juce::Graphics &g, R r, Colour face, bool down, const juce::String &text, Colour ink)
{
    g.setColour(face);
    g.fillRect(r);
    auto hi = down ? face.darker(0.8f) : face.brighter(0.9f), lo = down ? face.brighter(0.9f) : face.darker(0.9f);
    g.setColour(hi);
    g.fillRect(r.getX(), r.getY(), r.getWidth(), 1.0f);
    g.fillRect(r.getX(), r.getY(), 1.0f, r.getHeight());
    g.setColour(lo);
    g.fillRect(r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f);
    g.fillRect(r.getRight() - 1.0f, r.getY(), 1.0f, r.getHeight());
    if (text.isNotEmpty()) {
        g.setColour(ink);
        g.setFont(font(fBold, r.getHeight() * 0.72f));
        g.drawText(text, r.translated(down ? 1.0f : 0.0f, down ? 1.0f : 0.0f), juce::Justification::centred, false);
    }
}

void SzpiegEditor::drawHeader(juce::Graphics &g)
{
    R bar(0, 0, (float)W, 22);
    g.setGradientFill(juce::ColourGradient(Colour(0xff000080), 0, 0, Colour(0xff1084d0), (float)W, 0, false));
    g.fillRect(bar);
    g.setColour(Colour(0xff000000));
    g.fillRect(0.0f, 22.0f, (float)W, 1.0f);
    g.setFont(font(fBlack, 17.0f));
    g.setColour(Colour(0xff000000));
    g.drawText("SZPIEG", R(7, 2, 90, 20), juce::Justification::centredLeft, false);
    g.setColour(Colour(0xffffff00));
    g.drawText("SZPIEG", R(6, 1, 90, 20), juce::Justification::centredLeft, false);
    g.setFont(font(fBold, 9.0f));
    g.setColour(Colour(0xffffffff));
    g.drawText("SpyTone(tm) v1.0", R(76, 6, 80, 12), juce::Justification::centredLeft, false);

    /* the marquee: the only place that tells you anything */
    juce::String msg;
    int cells = proc.cells.load();
    if (cells != 63) msg = "*** WELCOME TO SZPIEG *** NO BATTERIES?! *** FLIP IT OVER *** ";
    else if (!proc.powered.load() && !proc.booting.load()) msg = "*** PRESS POWER *** PRESS IT AGAIN *** ";
    else if (proc.seat.load() < 0.97f) msg = "*** IS THE CABLE ALL THE WAY IN? *** ";
    else msg = "*** BEST VIEWED IN 800x600 *** YOU ARE VISITOR #000047 *** SIGN MY GUESTBOOK *** ";
    R m(160, 4, 340, 14);
    bevel(g, m, Colour(0xff000000), true);
    g.saveState();
    g.reduceClipRegion(m.reduced(2).toNearestInt());
    g.setFont(font(fMono, 10.0f));
    g.setColour(Colour(0xff00ff00));
    float tw = juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), msg);
    float off = std::fmod(tick * 3.0f, tw);
    for (float x = m.getX() + 2 - off; x < m.getRight(); x += tw)
        g.drawText(msg, R(x, m.getY() + 1, tw + 4, 12), juce::Justification::centredLeft, false);
    g.restoreState();
    bevel(g, flipBtn, Colour(0xffc0c0c0), false, proc.uiView.load() == 0 ? "FLIP OVER" : "FLIP BACK");
}

void SzpiegEditor::drawDesk(juce::Graphics &g)
{
    /* a tiled "wood" background, 64 px a tile, the seams showing */
    juce::Random r(77);
    for (int ty = 0; ty < H; ty += 64)
        for (int tx = 0; tx < W; tx += 64)
            for (int y = 0; y < 64; y++) {
                float v = 0.5f + 0.5f * std::sin(y * 0.55f + std::sin((tx + y) * 0.07f) * 2.0f);
                g.setColour(Colour(0xff8a5a2b).interpolatedWith(Colour(0xffc48a4a), v));
                g.fillRect((float)tx, (float)(ty + y), 64.0f, 1.0f);
            }
    g.setColour(Colour(0x40000000));
    for (int tx = 64; tx < W; tx += 64) g.fillRect((float)tx, 0.0f, 1.0f, (float)H);
    /* the drop shadow, hard-edged */
    g.setColour(Colour(0xff3a2410));
    g.fillRoundedRectangle(body.translated(5, 5), 10.0f);
    auto tag = swtd::soft(juce::ImageCache::getFromMemory(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize));
    g.setOpacity(0.9f);
    g.drawImage(tag, R(608, 229, 60, 7), juce::RectanglePlacement::centred);
    g.setOpacity(1.0f);
}

void SzpiegEditor::drawLcd(juce::Graphics &g, R box)
{
    bevel(g, box, Colour(0xff9c9c9c), true);
    auto scr = box.reduced(4);
    bool on = proc.powered.load(), boot = proc.booting.load();
    float sag = proc.sag.load();
    Colour bg = on || boot ? Colour(0xff8fc261).interpolatedWith(Colour(0xff6f8a55), juce::jlimit(0.0f, 1.0f, sag * 1.4f))
                           : Colour(0xff6e7564);
    g.setGradientFill(juce::ColourGradient(bg.brighter(0.15f), scr.getX(), scr.getY(), bg.darker(0.25f), scr.getX(), scr.getBottom(), false));
    g.fillRect(scr);
    if (boot) {   /* every segment at once */
        g.setColour(Colour(0xff203018));
        for (int l = 0; l < 4; l++)
            for (int c = 0; c < 14; c++) g.fillRect(scr.getX() + 2 + c * 6.5f, scr.getY() + 2 + l * 9.8f, 5.0f, 8.0f);
        return;
    }
    if (!on) return;
    g.setFont(font(fMono, 9.5f));
    for (int l = 0; l < 4; l++) {
        float a = 0.25f + 0.35f * lcdRng.nextFloat();   /* low contrast, and it flickers */
        g.setColour(bg.interpolatedWith(Colour(0xff203018), a));
        g.drawText(lcd[l], R(scr.getX() + 1, scr.getY() + l * 9.8f, scr.getWidth(), 10), juce::Justification::centredLeft, false);
    }
    g.setColour(bg.interpolatedWith(Colour(0xff203018), 0.5f));   /* the BACK - + bar, half gone */
    g.fillRect(scr.getX(), scr.getBottom() - 9.0f, scr.getWidth() * (0.4f + 0.5f * lcdRng.nextFloat()), 2.0f);
}

void SzpiegEditor::drawFront(juce::Graphics &g)
{
    /* the body: black plastic, a banded gradient, a 1-px bevel */
    g.setGradientFill(juce::ColourGradient(Colour(0xff4a4a4e), 0, body.getY(), Colour(0xff111113), 0, body.getBottom(), false));
    g.fillRoundedRectangle(body, 10.0f);
    g.setColour(Colour(0xff8a8a90));
    g.drawRoundedRectangle(body.reduced(0.5f), 10.0f, 1.0f);

    /* speakers: a grid of holes */
    for (auto sp : {R(37, 38, 132, 60), R(533, 38, 132, 60)}) {
        g.setColour(Colour(0xff0a0a0a));
        g.fillRoundedRectangle(sp, 6.0f);
        for (float y = sp.getY() + 4; y < sp.getBottom() - 4; y += 5)
            for (float x = sp.getX() + 4 + (((int)y / 5) % 2) * 2.5f; x < sp.getRight() - 4; x += 5) {
                g.setColour(Colour(0xff7a7a7e));
                g.fillRect(x, y, 2.0f, 2.0f);
                g.setColour(Colour(0xff000000));
                g.fillRect(x, y, 1.0f, 1.0f);   /* the hole, lit from the top left */
            }
    }
    /* the handle */
    g.setColour(Colour(0xff050505));
    g.fillRoundedRectangle(R(296, 33, 108, 10), 4.0f);
    g.setColour(Colour(0xff6a6a6a));
    g.drawHorizontalLine(43, 298, 402);

    /* the control plate */
    bevel(g, R(186, 48, 330, 62), Colour(0xff26262a), false);
    g.setFont(font(fBlack, 9.0f));
    g.setColour(Colour(0xffe0e0e0));
    g.drawText("SZPIEG", R(192, 52, 50, 11), juce::Justification::centredLeft, false);
    /* POWER: round, with its ring */
    g.setColour(Colour(0xff0e0e0e));
    g.fillEllipse(power.expanded(2));
    g.setColour(proc.powered.load() ? Colour(0xffff2020) : Colour(0xff505050));
    g.fillEllipse(power);
    g.setColour(Colour(0xffcfcfcf));
    g.drawEllipse(power.reduced(3.5f), 1.0f);
    g.fillRect(power.getCentreX() - 0.5f, power.getY() + 2.0f, 1.0f, 4.0f);
    g.setFont(font(fBold, 5.5f));
    g.setColour(Colour(0xffb0b0b0));
    g.drawText("POWER", R(194, 98, 26, 7), juce::Justification::centred, false);
    bevel(g, volUp, Colour(0xff3a3a3e), false, "+", Colour(0xffd0d0d0));
    bevel(g, volDn, Colour(0xff3a3a3e), false, "-", Colour(0xffd0d0d0));
    g.setColour(Colour(0xffb0b0b0));
    g.drawText("VOL", R(218, 98, 26, 7), juce::Justification::centred, false);
    drawLcd(g, lcdBox);
    /* the dial, silver, too shiny */
    g.setGradientFill(juce::ColourGradient(Colour(0xffffffff), dial.getX() + 6, dial.getY() + 5, Colour(0xff40404a), dial.getRight(), dial.getBottom(), true));
    g.fillEllipse(dial);
    g.setColour(Colour(0xff202028));
    g.drawEllipse(dial, 1.0f);
    g.fillEllipse(dial.getX() + 16, dial.getY() + 6, 4, 4);
    /* six buttons, the first one blue; labels nobody can read */
    static const char *labels[6] = {"S0NG", "R#YTH", "T?NE", "FNC", "REC", "?"};
    for (int i = 0; i < 6; i++) {
        bevel(g, panelBtn(i), i == 0 ? Colour(0xff2a5cff) : Colour(0xff36363a), false);
        g.setFont(font(fBold, 4.5f));
        g.setColour(Colour(0xff707070));
        g.drawText(labels[i], panelBtn(i).translated(0, -8).withHeight(7), juce::Justification::centred, false);
    }
    /* the brand, in "chrome" */
    g.setFont(font(fBlack, 15.0f).italicised());
    g.setGradientFill(juce::ColourGradient(Colour(0xffffffff), 0, 98, Colour(0xff7090c0), 0, 114, false));
    g.drawText("SpyTone", R(552, 98, 110, 16), juce::Justification::centredRight, false);
    g.setFont(font(fBold, 6.0f));
    g.setColour(Colour(0xffa0a0a0));
    g.drawText("SZ-300", R(604, 108, 58, 8), juce::Justification::centredRight, false);

    drawKeys(g);

    /* the printed strip under the keys */
    g.setFont(font(fBold, 5.5f));
    g.setColour(Colour(0xff8a8a8a));
    const char *strip[] = {"Drum A", "Drum B", "Drum C", "Bass A", "Pi4no?", "Spy"};
    for (int i = 0; i < 6; i++) g.drawText(strip[i], R(KX0 + i * KW * 2 + 2, 216, KW * 2 - 4, 8), juce::Justification::centred, false);

    /* the cable: from the left edge into the side of the body, the plug out as far as it is out */
    float pr = plugRight(), cy = 70.0f;
    g.setColour(Colour(0xff0a0a0a));
    g.fillRect(body.getX() - 1.0f, cy - 3.0f, 3.0f, 6.0f);   /* the socket */
    g.setGradientFill(juce::ColourGradient(Colour(0xffffffff), 0, cy - 2, Colour(0xff606060), 0, cy + 2, false));
    g.fillRect(pr, cy - 2.0f, body.getX() + 1.0f - pr, 4.0f);   /* the shaft, chrome */
    g.setColour(Colour(0xff1a1a1a));
    g.fillRoundedRectangle(pr - 16.0f, cy - 4.5f, 16.0f, 9.0f, 2.0f);
    g.setColour(Colour(0xff4a4a4a));
    g.drawHorizontalLine((int)cy - 4, pr - 15.0f, pr - 1.0f);
    g.setColour(Colour(0xff151515));
    g.fillRect(0.0f, cy - 1.5f, pr - 16.0f, 3.0f);   /* the cord */
}

float SzpiegEditor::plugRight() const
{
    return body.getX() + 1.0f - (1.0f - proc.seat.load()) * 12.0f;
}

juce::Rectangle<float> SzpiegEditor::keyRect(int k, bool &black) const
{
    int oct = k / 12, s = k % 12;
    black = WHITE_OF[s] < 0;
    if (!black) return {KX0 + (oct * 7 + WHITE_OF[s]) * KW, KY, KW, KH};
    int before = WHITE_OF[s - 1];
    float cx = KX0 + (oct * 7 + before + 1) * KW;
    return {cx - 6.5f, KY, 13.0f, 60.0f};
}

int SzpiegEditor::keyAt(P p) const
{
    bool b;
    for (int pass = 0; pass < 2; pass++)
        for (int k = 0; k < sz::NKEYS; k++) {
            auto r = keyRect(k, b);
            if (b == (pass == 0) && r.contains(p)) return k;
        }
    return -1;
}

void SzpiegEditor::drawKeys(juce::Graphics &g)
{
    auto down = proc.keysDown.load();
    bool b;
    g.setColour(Colour(0xff050505));
    g.fillRect(KX0 - 3, KY - 2, 29 * KW + 6, KH + 3);
    for (int pass = 0; pass < 2; pass++)
        for (int k = 0; k < sz::NKEYS; k++) {
            auto r = keyRect(k, b);
            if (b != (pass == 1)) continue;
            bool d = (down >> k) & 1u;
            if (!b) {
                auto kr = r.reduced(0.5f, 0).withTrimmedBottom(d ? 0.0f : 2.0f);
                juce::Random rr(k * 31 + 5);
                Colour ivory = Colour(0xfff4f0e2).interpolatedWith(Colour(0xffd8cf9a), rr.nextFloat() * 0.6f);   /* yellowed */
                g.setGradientFill(juce::ColourGradient(d ? ivory.darker(0.3f) : ivory, 0, KY, d ? ivory.darker(0.5f) : ivory.darker(0.15f), 0, KY + KH, false));
                g.fillRect(kr);
                g.setColour(Colour(0xff7a7a70));
                g.drawRect(kr, 1.0f);
                if (!d) {
                    g.setColour(Colour(0xffb8b4a4));
                    g.fillRect(kr.getX() + 1, kr.getBottom(), kr.getWidth() - 2, 2.0f);   /* the key's front edge */
                }
            } else {
                auto kr = r.withTrimmedBottom(d ? 0.0f : 3.0f);
                g.setGradientFill(juce::ColourGradient(Colour(0xff3a3a3a), kr.getX(), 0, Colour(0xff050505), kr.getRight(), 0, false));
                g.fillRect(kr);
                if (!d) {
                    g.setColour(Colour(0xff6a6a6a));
                    g.fillRect(kr.getX() + 2, kr.getY() + 2, 2.0f, kr.getHeight() - 6);   /* the 1997 highlight */
                }
            }
        }
}

void SzpiegEditor::drawBack(juce::Graphics &g)
{
    /* the underside: flat matte plastic, ribs, feet, screws */
    g.setColour(Colour(0xff2b2b2e));
    g.fillRoundedRectangle(body, 10.0f);
    g.setColour(Colour(0xff6a6a70));
    g.drawRoundedRectangle(body.reduced(0.5f), 10.0f, 1.0f);
    g.setColour(Colour(0xff222225));
    for (float x = body.getX() + 20; x < body.getRight() - 20; x += 9) g.fillRect(x, body.getY() + 12, 3.0f, 10.0f);
    for (auto f : {P(60, 50), P(660, 50), P(60, 210), P(660, 210)}) {
        g.setColour(Colour(0xff0c0c0c));
        g.fillEllipse(f.x - 10, f.y - 6, 20, 12);
        g.setColour(Colour(0xff3c3c3c));
        g.drawEllipse(f.x - 10, f.y - 6, 20, 12, 1.0f);
    }
    for (auto s : {P(130, 60), P(580, 60), P(210, 214), P(350, 214), P(460, 214)}) {
        g.setColour(Colour(0xff9a9aa0));
        g.fillEllipse(s.x - 3, s.y - 3, 6, 6);
        g.setColour(Colour(0xff303030));
        g.drawLine(s.x - 2, s.y, s.x + 2, s.y, 1.0f);
        g.drawLine(s.x, s.y - 2, s.x, s.y + 2, 1.0f);
    }
    /* the sticker */
    bevel(g, R(478, 160, 150, 50), Colour(0xffe8e4d8), false);
    g.setFont(font(fMono, 7.5f));
    g.setColour(Colour(0xff202020));
    g.drawMultiLineText("MODEL: SZ-300\nDC 9V   6 x AA\nMADE IN P.R.C.\nSER. 000000047", 484, 170, 140);

    /* the battery pack, still in its blister */
    bevel(g, pack, Colour(0xffd81c1c), false);
    g.setFont(font(fBlack, 10.0f));
    g.setColour(Colour(0xffffff00));
    g.drawText("SUPER-MAX", pack.withHeight(16).translated(0, 3), juce::Justification::centred, false);
    g.setFont(font(fBold, 7.0f));
    g.setColour(Colour(0xffffffff));
    g.drawText("6 x AA  ALKALINE  NEW!", pack.withHeight(10).translated(0, 17), juce::Justification::centred, false);
    for (int i = 0; i < 3; i++) {
        R c(pack.getX() + 14 + i * 42.0f, pack.getY() + 34, 36, 48);
        g.setGradientFill(juce::ColourGradient(Colour(0xff1030c0), c.getX(), 0, Colour(0xff5080ff), c.getCentreX(), 0, true));
        g.fillRect(c.reduced(4, 0));
        g.setColour(Colour(0xffe0b020));
        g.fillRect(c.reduced(4, 0).withHeight(10));
    }

    /* the compartment */
    g.setColour(Colour(0xff101012));
    g.fillRect(comp);
    g.setColour(Colour(0xff050505));
    g.drawRect(comp, 2.0f);
    int cells = proc.cells.load();
    if (proc.cover.load()) {
        bevel(g, comp.reduced(-2), Colour(0xff323236), false);
        g.setColour(Colour(0xff26262a));
        for (float y = comp.getY() + 12; y < comp.getBottom() - 8; y += 6) g.fillRect(comp.getX() + 14, y, comp.getWidth() - 28, 2.0f);
        g.setFont(font(fBold, 9.0f));
        g.setColour(Colour(0xff9a9aa0));
        g.drawText("OPEN  >>", comp.withTrimmedTop(comp.getHeight() - 20), juce::Justification::centred, false);
    } else {
        for (int i = 0; i < sz::NCELLS; i++) {
            auto s = cellSlot(i);
            bool flip = (i % 2) == 1;    /* every other one the other way round */
            if ((cells >> i) & 1) {
                auto c = s.reduced(2, 8);
                g.setGradientFill(juce::ColourGradient(Colour(0xff6090ff), 0, c.getY(), Colour(0xff0a1a70), 0, c.getBottom(), false));
                g.fillRect(c);
                g.setColour(Colour(0xffe0b020));
                g.fillRect(flip ? c.withTrimmedLeft(c.getWidth() - 12) : c.withWidth(12));
                g.setColour(Colour(0xffc0c0c0));
                g.fillRect(flip ? c.getRight() : c.getX() - 3, c.getCentreY() - 3, 3.0f, 6.0f);
                g.setFont(font(fBlack, 6.0f));
                g.setColour(Colour(0xffffffff));
                g.drawText("SUPER-MAX", c, juce::Justification::centred, false);
            } else {
                g.setColour(Colour(0xffa0a0a0));   /* the spring and the plus contact */
                float sx = flip ? s.getX() + 3 : s.getRight() - 9;
                for (int z = 0; z < 5; z++) g.drawLine(sx, s.getY() + 9 + z * 3.5f, sx + 6, s.getY() + 10.75f + z * 3.5f, 1.0f);
                g.fillRect(flip ? s.getRight() - 4 : s.getX() + 1, s.getCentreY() - 3, 3.0f, 6.0f);
                g.setFont(font(fBold, 9.0f));
                g.setColour(Colour(0xff505050));
                g.drawText(flip ? "-        +" : "+        -", s, juce::Justification::centred, false);
            }
        }
        /* the cover, lying beside it */
        bevel(g, coverAway, Colour(0xff323236), false);
        g.setColour(Colour(0xff26262a));
        for (float y = coverAway.getY() + 12; y < coverAway.getBottom() - 8; y += 6) g.fillRect(coverAway.getX() + 14, y, coverAway.getWidth() - 28, 2.0f);
    }
}

/* ------------------------------------------------------------------------------------------------ mouse --- */
juce::String SzpiegEditor::hitName(P p) const
{
    if (flipBtn.contains(p)) return "FLIP OVER";
    if (proc.uiView.load() == 0) {
        if (power.expanded(3).contains(p)) return "POWER";
        if (volUp.contains(p) || volDn.contains(p)) return "VOLUME";
        if (lcdBox.contains(p)) return "DISPLAY";
        if (dial.contains(p)) return "DIAL";
        for (int i = 0; i < 6; i++) if (panelBtn(i).contains(p)) return "BUTTONS";
        if (R(0, 60, plugRight() + 2, 20).contains(p)) return "CABLE";
        if (keyAt(p) >= 0) return "KEYS";
    } else {
        if (pack.contains(p)) return "BATTERY PACK";
        if (proc.cover.load() && comp.expanded(2).contains(p)) return "COVER";
        if (!proc.cover.load() && coverAway.contains(p)) return "COVER";
        if (!proc.cover.load() && comp.contains(p)) return "BATTERIES";
    }
    return {};
}

void SzpiegEditor::mouseDown(const juce::MouseEvent &e)
{
    auto p = toCanvas(e.position);
    auto what = hitName(p);
    if (what == "VOLUME" && swtd::MidiLearn::showMenu(*this, e, proc.volumeParam)) return;
    if (e.mods.isPopupMenu()) return;
    if (what == "FLIP OVER") {
        if (heldNote >= 0) { proc.keyboardState.noteOff(1, heldNote, 0.0f); heldNote = -1; }
        proc.uiView = proc.uiView.load() == 0 ? 1 : 0;
    } else if (what == "POWER") {
        proc.command(SzpiegProcessor::C_POWER);
    } else if (what == "CABLE") {
        dragCable = true;
        dragX0 = p.x;
        seat0 = proc.seat.load();
    } else if (what == "KEYS") {
        heldNote = sz::LOW_KEY + keyAt(p);
        proc.keyboardState.noteOn(1, heldNote, 0.8f);
    } else if (what == "DISPLAY" || what == "DIAL" || what == "BUTTONS" || what == "VOLUME") {
        scrambleLcd();   /* nothing. well, almost nothing. */
    } else if (what == "COVER") {
        proc.command(SzpiegProcessor::C_COVER, proc.cover.load() ? 0.0f : 1.0f);
    } else if (what == "BATTERY PACK") {
        int c = proc.cells.load();
        for (int i = 0; i < sz::NCELLS; i++)
            if (!((c >> i) & 1)) {
                if (proc.cover.load()) proc.command(SzpiegProcessor::C_COVER, 0.0f);
                proc.command(SzpiegProcessor::C_CELL_IN, (float)i);
                proc.cells = c | (1 << i);   /* (the next click sees it at once) */
                break;
            }
    } else if (what == "BATTERIES") {
        for (int i = 0; i < sz::NCELLS; i++)
            if (cellSlot(i).contains(p)) {
                bool in = (proc.cells.load() >> i) & 1;
                proc.command(in ? SzpiegProcessor::C_CELL_OUT : SzpiegProcessor::C_CELL_IN, (float)i);
                proc.cells = in ? proc.cells.load() & ~(1 << i) : proc.cells.load() | (1 << i);
            }
    }
    lastSig = -1;
}

void SzpiegEditor::mouseDrag(const juce::MouseEvent &e)
{
    auto p = toCanvas(e.position);
    if (dragCable) {
        float s = juce::jlimit(0.0f, 1.0f, seat0 + (p.x - dragX0) / 12.0f);
        if (s > 0.96f) s = 1.0f;   /* it clicks in */
        proc.command(SzpiegProcessor::C_SEAT, s);
        lastSig = -1;
    } else if (heldNote >= 0) {
        int k = keyAt(p);
        int n = k < 0 ? -1 : sz::LOW_KEY + k;
        if (n != heldNote && n >= 0) {   /* glissando */
            proc.keyboardState.noteOff(1, heldNote, 0.0f);
            heldNote = n;
            proc.keyboardState.noteOn(1, heldNote, 0.8f);
        }
    }
}

void SzpiegEditor::mouseUp(const juce::MouseEvent &)
{
    dragCable = false;
    if (heldNote >= 0) { proc.keyboardState.noteOff(1, heldNote, 0.0f); heldNote = -1; }
}

juce::AudioProcessorEditor *SzpiegProcessor::createEditor() { return new SzpiegEditor(*this); }
