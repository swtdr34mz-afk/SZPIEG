/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SZPIEG) */
/* SZPIEG as a plugin (VST3, AU on the Mac, LV2, CLAP) and a standalone app: the toy (dsp/Szpieg.h), one parameter for
 * the host (VOLUME), MIDI in (notes, all-notes-off, sustain ignored like the real thing), the host's transport (a stop
 * frees stuck keys). The batteries, the cable, the cover and this instance's broken keys are kept with the project.
 * The panel talks to the toy through a small queue and reads its state from atomics. */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "Szpieg.h"
#include "SwtdMidiLearn.h"

class SzpiegProcessor : public juce::AudioProcessor, public swtd::MidiLearnHost
{
public:
    SzpiegProcessor();
    ~SzpiegProcessor() override = default;

    swtd::MidiLearn midiLearn;
    swtd::MidiLearn &getMidiLearn() override { return midiLearn; }

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "SZPIEG"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Piano (probably)"; }
    void changeProgramName(int, const juce::String &) override {}
    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter *volumeParam = nullptr;

    enum Cmd { C_POWER, C_CELL_IN, C_CELL_OUT, C_SEAT, C_COVER, C_PANIC };
    void command(Cmd c, float v = 0.0f);

    /* the toy as the panel sees it */
    std::atomic<bool> powered{false}, booting{false}, cover{true};
    std::atomic<int> cells{0}, deaths{0};
    std::atomic<float> charge{1.0f}, seat{0.35f}, sag{0.0f};
    std::atomic<juce::uint64> keysDown{0};
    sz::KeyFault faultOf(int note) const { return shadow.fault(note); }

    juce::MidiKeyboardState keyboardState;
    std::atomic<float> uiScale{2.0f};
    std::atomic<bool> uiScaleSet{false};
    std::atomic<int> uiView{0};          /* 0 front, 1 back */

private:
    sz::Engine engine;
    sz::Engine shadow;                   /* (the panel's copy of the broken keys: same seed, never runs) */
    struct Command { int c; float v; };
    juce::AbstractFifo fifo{256};
    std::array<Command, 256> cmds;
    bool wasPlaying = false;
    void publish();
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SzpiegProcessor)
};
