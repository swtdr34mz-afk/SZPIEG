/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SZPIEG) */
/* A picture of the editor (a PNG), without a window, for checking the drawing:
 *   SzpiegShot out.png [front|back] [empty|cells|on] [scale]
 * "cells": all six in but the cover off; "on": cells in, powered, a chord held, the cable half in. */
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdlib>

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String out = argc > 1 ? argv[1] : "shot.png";
    juce::String view = argc > 2 ? argv[2] : "front", what = argc > 3 ? argv[3] : "on";
    int scale = argc > 4 ? std::atoi(argv[4]) : 2;
    SzpiegProcessor proc;
    proc.setPlayConfigDetails(0, 2, 48000.0, 512);
    proc.prepareToPlay(48000.0, 512);
    juce::AudioBuffer<float> buf(2, 512);
    auto blocks = [&](int n, juce::MidiBuffer m = {}) {
        for (int b = 0; b < n; b++) { buf.clear(); proc.processBlock(buf, m); m.clear(); }
    };
    if (what != "empty") {
        proc.command(SzpiegProcessor::C_COVER, 0.0f);
        for (int c = 0; c < sz::NCELLS; c++) proc.command(SzpiegProcessor::C_CELL_IN, (float)c);
        blocks(150);
    }
    if (what == "on") {
        juce::MidiBuffer m;
        for (int n : {48, 60, 64, 67}) m.addEvent(juce::MidiMessage::noteOn(1, n, (juce::uint8)100), 0);
        blocks(1, m);
        blocks(10);
    } else if (proc.powered.load()) {
        proc.command(SzpiegProcessor::C_POWER);   /* (the picture of a toy that is off) */
        blocks(2);
    }
    {   /* state out and back in */
        juce::MemoryBlock st;
        proc.getStateInformation(st);
        std::printf("state %d bytes, cells %d, on %d, seat %.2f\n", (int)st.getSize(), proc.cells.load(), (int)proc.powered.load(), proc.seat.load());
    }
    proc.uiView = view == "back" ? 1 : 0;
    std::unique_ptr<SzpiegEditor> ed(static_cast<SzpiegEditor *>(proc.createEditor()));
    ed->render();
    auto &pic = ed->picture();
    juce::Image big(juce::Image::RGB, pic.getWidth() * scale, pic.getHeight() * scale, false, juce::SoftwareImageType());
    {
        juce::Graphics g(big);
        g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
        g.drawImage(pic, big.getBounds().toFloat());
    }
    juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
    f.deleteFile();
    juce::FileOutputStream os(f);
    juce::PNGImageFormat().writeImageToStream(big, os);
    return 0;
}
