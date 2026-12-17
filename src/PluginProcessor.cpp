/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SZPIEG) */
#include "PluginProcessor.h"
#include "PluginEditor.h"

SzpiegProcessor::SzpiegProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "SZPIEG", createLayout())
{
    volumeParam = apvts.getParameter("volume");
    sz::Persist p;
    p.seed = (juce::uint32)juce::Random::getSystemRandom().nextInt() | 1u;   /* each new instance breaks its own keys */
    engine.setState(p);
    shadow.setState(p);
    publish();
}

juce::AudioProcessorValueTreeState::ParameterLayout SzpiegProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"volume", 1}, "VOLUME",
                                                      juce::NormalisableRange<float>(0.0f, 1.0f), 0.8f));
    return l;
}

bool SzpiegProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    auto o = layouts.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
}

void SzpiegProcessor::prepareToPlay(double sampleRate, int)
{
    auto keep = engine.state();
    bool wasOn = engine.powered();
    engine.prepare(sampleRate);
    engine.setState(keep);
    if (wasOn) engine.pressPower();
    keyboardState.reset();
}

void SzpiegProcessor::command(Cmd c, float v)
{
    int s1, n1, s2, n2;
    fifo.prepareToWrite(1, s1, n1, s2, n2);
    if (n1 > 0) cmds[(size_t)s1] = {c, v};
    else if (n2 > 0) cmds[(size_t)s2] = {c, v};
    fifo.finishedWrite(n1 + n2);
    /* (the panel sees its own cable and cover at once) */
    if (c == C_SEAT) seat.store(v);
    if (c == C_COVER) cover.store(v > 0.5f);
}

void SzpiegProcessor::publish()
{
    auto &s = engine.state();
    powered.store(engine.powered());
    booting.store(engine.booting());
    cells.store(s.cells);
    charge.store(s.charge);
    seat.store(s.seat);
    cover.store(s.cover);
    sag.store(engine.sag());
    deaths.store(engine.deaths());
    juce::uint64 m = 0;
    for (int k = 0; k < sz::NKEYS; k++)
        if (engine.keyDown(sz::LOW_KEY + k)) m |= (juce::uint64)1 << k;
    keysDown.store(m);
}

void SzpiegProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals nd;
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead(fifo.getNumReady(), s1, n1, s2, n2);
        auto run = [this](const Command &c) {
            switch (c.c) {
            case C_POWER: engine.pressPower(); break;
            case C_CELL_IN: engine.insertCell((int)c.v); break;
            case C_CELL_OUT: engine.removeCell((int)c.v); break;
            case C_SEAT: engine.setSeat(c.v); break;
            case C_COVER: engine.setCover(c.v > 0.5f); break;
            case C_PANIC: engine.allNotesOff(); break;
            }
        };
        for (int i = 0; i < n1; i++) run(cmds[(size_t)(s1 + i)]);
        for (int i = 0; i < n2; i++) run(cmds[(size_t)(s2 + i)]);
        fifo.finishedRead(n1 + n2);
    }
    /* a transport stop lets the stuck keys go (a DAW must not drone forever) */
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            bool playing = pos->getIsPlaying();
            if (wasPlaying && !playing) engine.allNotesOff();
            wasPlaying = playing;
        }
    keyboardState.processNextMidiBuffer(midi, 0, buffer.getNumSamples(), true);
    engine.setVolume(volumeParam->getValue());

    const int n = buffer.getNumSamples();
    float *l = buffer.getWritePointer(0);
    float *r = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    int pos = 0;
    for (const auto meta : midi) {
        int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > pos) { engine.process(l + pos, r ? r + pos : nullptr, at - pos); pos = at; }
        auto m = meta.getMessage();
        if (midiLearn.handle(m, *this)) continue;
        if (m.isNoteOn()) engine.noteOn(m.getNoteNumber(), m.getVelocity());
        else if (m.isNoteOff()) engine.noteOff(m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
    }
    if (pos < n) engine.process(l + pos, r ? r + pos : nullptr, n - pos);
    for (int c = 2; c < buffer.getNumChannels(); c++) buffer.clear(c, 0, n);
    publish();
}

void SzpiegProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    auto state = apvts.copyState();
    auto &s = engine.state();
    state.setProperty("cells", (int)s.cells, nullptr);
    state.setProperty("charge", (double)s.charge, nullptr);
    state.setProperty("seat", (double)seat.load(), nullptr);
    state.setProperty("cover", cover.load(), nullptr);
    state.setProperty("seed", juce::String::toHexString((juce::int64)s.seed), nullptr);
    state.setProperty("uiScale", (double)uiScale.load(), nullptr);
    state.setProperty("uiView", uiView.load(), nullptr);
    midiLearn.save(state, *this);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}

void SzpiegProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml(*xml);
    apvts.replaceState(state);
    sz::Persist p;
    p.cells = (uint8_t)(int)state.getProperty("cells", 0);
    p.charge = (float)(double)state.getProperty("charge", 1.0);
    p.seat = (float)(double)state.getProperty("seat", 0.35);
    p.cover = (bool)state.getProperty("cover", true);
    p.seed = (uint32_t)state.getProperty("seed", "1").toString().getHexValue64();
    suspendProcessing(true);
    engine.setState(p);      /* (a project opens with the toy off: press POWER) */
    suspendProcessing(false);
    shadow.setState(p);
    if (state.hasProperty("uiScale")) { uiScale = (float)(double)state.getProperty("uiScale"); uiScaleSet = true; }
    uiView = (int)state.getProperty("uiView", 0);
    midiLearn.load(state, *this);
    publish();
}

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new SzpiegProcessor(); }
