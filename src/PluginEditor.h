/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SZPIEG) */
/* SZPIEG's window: a "skin" as plugins had them in 1997. Everything is drawn into one small picture (W x H) that is
 * then pressed into 216 web-safe colours with an ordered dither and blown up with big square pixels. Front: the toy
 * with its keys, its useless display, its buttons that do nothing, the cable to push in. Back (FLIP OVER): the battery
 * compartment, its cover, a pack of new cells. */
#pragma once
#include "PluginProcessor.h"
#include "SwtdHelp.h"
#include "../common/SwtdPicture.h"

class SzpiegEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int W = 700, H = 236;
    explicit SzpiegEditor(SzpiegProcessor &);
    ~SzpiegEditor() override;
    void paint(juce::Graphics &) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;

    /* (the picture tool and the tests) */
    void render();
    juce::Image &picture() { return canvas; }
    juce::String hitName(juce::Point<float> p) const;   /* what is under a canvas point (the tooltips' label) */

private:
    SzpiegProcessor &proc;
    juce::Image canvas;
    juce::Typeface::Ptr fBold, fBlack, fMono;
    swtd::HelpButton help{"szpieg"};
    std::unique_ptr<swtd::Tips> tips;
    juce::Random lcdRng;
    int tick = 0, heldNote = -1, dragCell = -1;
    bool dragCable = false;
    float dragX0 = 0, seat0 = 0;
    juce::uint64 lastKeys = ~0ull;
    int lastSig = -1;
    juce::String lcd[4];

    juce::Font font(juce::Typeface::Ptr t, float h) const { return juce::Font(juce::FontOptions(t).withHeight(h)); }
    juce::Point<float> toCanvas(juce::Point<float> p) const;
    void timerCallback() override;
    void drawHeader(juce::Graphics &);
    void drawDesk(juce::Graphics &);
    void drawFront(juce::Graphics &);
    void drawBack(juce::Graphics &);
    void drawKeys(juce::Graphics &);
    void drawLcd(juce::Graphics &, juce::Rectangle<float>);
    void bevel(juce::Graphics &, juce::Rectangle<float>, juce::Colour face, bool down, const juce::String &text = {},
               juce::Colour ink = juce::Colour(0xff000000));
    void quantize();
    void scrambleLcd();

    /* places (canvas units) */
    juce::Rectangle<float> flipBtn{512, 3, 92, 16}, body{25, 30, 652, 198}, power{200, 84, 13, 13}, volUp{222, 78, 18, 8},
        volDn{222, 89, 18, 8}, lcdBox{250, 56, 100, 48}, dial{355, 67, 26, 26}, comp{248, 66, 204, 108},
        pack{56, 112, 150, 90}, coverAway{476, 48, 196, 100};
    juce::Rectangle<float> panelBtn(int i) const { return {392.0f + i * 20.0f, 74.0f, 17.0f, 10.0f}; }
    juce::Rectangle<float> cellSlot(int i) const { return {comp.getX() + 6 + (i % 3) * 65.0f, comp.getY() + 14 + (i / 3) * 48.0f, 61, 34}; }
    float plugRight() const;
    int keyAt(juce::Point<float>) const;
    juce::Rectangle<float> keyRect(int k, bool &black) const;

    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SzpiegEditor)
};
