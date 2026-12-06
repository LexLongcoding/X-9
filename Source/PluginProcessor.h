// X-9 Bass Synth Compressor - Copyright (C) 2026 LexLongcoding
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "X9Engine.h"
#include "Parameters.h"
#include "PresetManager.h"
#include <array>
#include <atomic>

class X9AudioProcessor : public juce::AudioProcessor
{
public:
    X9AudioProcessor();
    ~X9AudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "X-9 Bass Synth Compressor"; }
    bool acceptsMidi() const override { return true; }     // MIDI CC learn
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    // Presets are not host programs (some hosts re-send program 0 on stop - Decu6000 lesson).
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "X-9"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets { apvts };

    static int paramIndexForId (const juce::String& id);

    // Settings as the engine sees them right now (also used to draw the transfer curve).
    x9::Settings currentSettings() const;

    //==============================================================================
    // Knob (CC) MIDI learn. Params are addressed by their index in Params::specs.
    void armCcLearn (int paramIndex)    { learnCcParam.store (paramIndex); }   // -1 cancels
    int  getArmedCcParam() const        { return learnCcParam.load(); }
    int  getCcLearnCount() const        { return ccLearnCount.load(); }
    int  getLastLearnedCc() const       { return lastLearnedCc.load(); }
    int  ccForParam (int paramIndex) const;
    void clearCcForParam (int paramIndex);
    void clearAllCcs();

    //==============================================================================
    // Metering (audio thread writes, editor reads)
    float getInMeter() const    { return inMeter.load (std::memory_order_relaxed); }    // linear peak
    float getOutMeter() const   { return outMeter.load (std::memory_order_relaxed); }
    float getGrDb() const       { return grNow.load (std::memory_order_relaxed); }       // <= 0
    float getDetectorDb() const { return detDb.load (std::memory_order_relaxed); }
    float getAutoMakeupDb() const { return autoMakeup.load (std::memory_order_relaxed); }   // adaptive AUTO makeup now
    bool  isSidechainMissing() const { return scMissing.load (std::memory_order_relaxed); }
    float getHostBpm() const    { return hostBpm.load (std::memory_order_relaxed); }

    struct Frame { float inDb = -100.0f, outDb = -100.0f, grDb = 0.0f; };
    static constexpr int historySize = 300;     // 10 ms frames = 3 s
    void copyHistory (Frame* dest, int n) const;   // newest n frames, oldest first

    // Editor state saved with the session (message thread only).
    float uiScale = 0.85f;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    float pv (int index) const { return raw[static_cast<size_t> (index)]->load(); }
    void handleController (int cc, int value);
    void processChunk (juce::AudioBuffer<float>&, int start, int n);
    juce::String ccMapToString() const;
    void ccMapFromString (const juce::String&);

    static constexpr int numCcs = 120;
    std::array<juce::RangedAudioParameter*, static_cast<size_t> (Params::numParams)> paramList {};
    std::array<std::atomic<float>*, static_cast<size_t> (Params::numParams)> raw {};
    juce::AudioProcessorParameter* bypassParam = nullptr;

    struct Ix
    {
        int inGain, model, thresh, ratio, attack, release, knee, accent, makeup, autoMk, relSync, relDiv;
        int scSource, scHpf, scFocus, scAmount, scListen, xover, subComp, subDrive, subLevel;
        int drive, mix, outGain, clip, bypass;
    } ix {};

    // ---- audio thread state
    x9::Engine engine;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    juce::AudioBuffer<float> work;       // 0-1 main L/R, 2-3 sidechain L/R
    static constexpr int osFactor = 2, chunkSize = 64;
    int maxBlock = 512;
    double sampleRateHz = 48000.0;

    std::atomic<float> inMeter { 0.0f }, outMeter { 0.0f }, grNow { 0.0f }, detDb { -100.0f }, hostBpm { 120.0f }, autoMakeup { 0.0f };
    std::atomic<bool> scMissing { false };

    std::array<std::atomic<float>, historySize> histIn {}, histOut {}, histGr {};
    std::atomic<int> histWrite { 0 };
    int frameSamples = 480, frameCount = 0;
    float frameIn = 0.0f, frameOut = 0.0f, frameGr = 0.0f;

    std::atomic<int> learnCcParam { -1 }, ccLearnCount { 0 }, lastLearnedCc { -1 };
    std::array<std::atomic<int>, numCcs> ccToParam;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (X9AudioProcessor)
};
