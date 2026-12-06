// X-9 Bass Synth Compressor - Copyright (C) 2026 LexLongcoding
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    juce::String signedNum (float v, int decimals) { return (v > 0.0f ? "+" : "") + juce::String (v, decimals); }

    juce::AudioParameterFloatAttributes attributesFor (Params::Unit unit)
    {
        using U = Params::Unit;
        auto a = juce::AudioParameterFloatAttributes();
        switch (unit)
        {
            case U::Time:
                return a.withLabel ("s")
                    .withStringFromValueFunction ([] (float v, int)
                    {
                        if (v < 0.001f) return juce::String (v * 1000.0f, 2) + " ms";
                        if (v < 0.01f)  return juce::String (v * 1000.0f, 1) + " ms";
                        return v < 1.0f ? juce::String (juce::roundToInt (v * 1000.0f)) + " ms" : juce::String (v, 2) + " s";
                    })
                    .withValueFromStringFunction ([] (const juce::String& t)
                    {
                        const float v = t.getFloatValue();
                        return t.containsIgnoreCase ("ms") ? v / 1000.0f : v;
                    });
            case U::Hz:
                return a.withLabel ("Hz")
                    .withStringFromValueFunction ([] (float v, int)
                    {
                        if (v >= 1000.0f) return juce::String (v / 1000.0f, 2) + " kHz";
                        return juce::String (juce::roundToInt (v)) + " Hz";
                    })
                    .withValueFromStringFunction ([] (const juce::String& t)
                    {
                        const float v = t.getFloatValue();
                        return t.containsIgnoreCase ("k") ? v * 1000.0f : v;
                    });
            case U::Db:
                return a.withLabel ("dB")
                    .withStringFromValueFunction ([] (float v, int) { return signedNum (v, 1) + " dB"; })
                    .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); });
            case U::Ratio:
                return a.withLabel (":1")
                    .withStringFromValueFunction ([] (float v, int) { return juce::String (v, v < 10.0f ? 1 : 0) + ":1"; })
                    .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); });
            case U::Bipolar:
                return a.withLabel ("%")
                    .withStringFromValueFunction ([] (float v, int) { return signedNum (std::round (v * 100.0f), 0) + "%"; })
                    .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue() / 100.0f; });
            case U::Percent:
            case U::Toggle:
            case U::Choice:
            default:
                break;
        }
        return a.withLabel ("%")
            .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; })
            .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue() / 100.0f; });
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout X9AudioProcessor::createLayout()
{
    using U = Params::Unit;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& s : Params::specs)
    {
        const juce::ParameterID pid { s.id, 1 };
        if (s.unit == U::Toggle)
            layout.add (std::make_unique<juce::AudioParameterBool> (pid, s.name, s.def >= 0.5f));
        else if (s.unit == U::Choice)
            layout.add (std::make_unique<juce::AudioParameterChoice> (pid, s.name,
                            juce::StringArray::fromTokens (s.choices, "|", ""), static_cast<int> (s.def)));
        else
        {
            juce::NormalisableRange<float> range (s.min, s.max);
            if (s.centre > 0.0f)
                range.setSkewForCentre (s.centre);
            layout.add (std::make_unique<juce::AudioParameterFloat> (pid, s.name, range, s.def, attributesFor (s.unit)));
        }
    }
    return layout;
}

int X9AudioProcessor::paramIndexForId (const juce::String& id)
{
    for (int i = 0; i < Params::numParams; ++i)
        if (id == Params::specs[i].id)
            return i;
    return -1;
}

X9AudioProcessor::X9AudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "X9_COMPRESSOR", createLayout())
{
    for (int i = 0; i < Params::numParams; ++i)
    {
        paramList[static_cast<size_t> (i)] = apvts.getParameter (Params::specs[i].id);
        raw[static_cast<size_t> (i)] = apvts.getRawParameterValue (Params::specs[i].id);
    }
    for (auto& c : ccToParam)
        c.store (-1);

    auto f = [] (const char* id) { const int i = paramIndexForId (id); jassert (i >= 0); return i; };
    ix = { f ("in_gain"), f ("cmp_model"), f ("cmp_thresh"), f ("cmp_ratio"), f ("cmp_attack"), f ("cmp_release"),
           f ("cmp_knee"), f ("cmp_accent"), f ("cmp_makeup"), f ("cmp_auto"), f ("cmp_relsync"), f ("cmp_reldiv"),
           f ("sc_source"), f ("sc_hpf"), f ("sc_focus"), f ("sc_amount"), f ("sc_listen"),
           f ("low_xover"), f ("low_comp"), f ("low_drive"), f ("low_level"),
           f ("out_drive"), f ("out_mix"), f ("out_gain"), f ("out_clip"), f ("out_bypass") };
    bypassParam = paramList[static_cast<size_t> (ix.bypass)];
}

bool X9AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (in != out || (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()))
        return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void X9AudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sampleRateHz = sampleRate;
    maxBlock = juce::jmax (64, samplesPerBlock);
    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
        4, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampler->initProcessing (static_cast<size_t> (maxBlock));
    oversampler->reset();
    setLatencySamples (juce::roundToInt (oversampler->getLatencyInSamples()));
    work.setSize (4, maxBlock, false, true, true);
    engine.prepare (sampleRate * osFactor);
    engine.setSettings (currentSettings());
    frameSamples = juce::jmax (1, juce::roundToInt (sampleRate * 0.01));
    frameCount = 0;
}

x9::Settings X9AudioProcessor::currentSettings() const
{
    x9::Settings s;
    s.inputDb = pv (ix.inGain);
    s.model = juce::jlimit (0, Params::numModels - 1, static_cast<int> (pv (ix.model)));
    s.thresholdDb = pv (ix.thresh);
    s.ratio = pv (ix.ratio);
    s.kneeDb = pv (ix.knee);
    s.attack = pv (ix.attack);
    if (pv (ix.relSync) >= 0.5f)
    {
        const int d = juce::jlimit (0, Params::numRelDivs - 1, static_cast<int> (pv (ix.relDiv)));
        s.release = juce::jlimit (0.005f, 4.0f, Params::relDivBeats[d] * 60.0f / juce::jmax (20.0f, hostBpm.load()));
    }
    else
        s.release = pv (ix.release);
    s.accent = pv (ix.accent);
    s.makeupDb = pv (ix.makeup);
    s.autoMakeup = pv (ix.autoMk) >= 0.5f;
    s.externalSidechain = pv (ix.scSource) >= 0.5f;
    s.scHpf = pv (ix.scHpf);
    s.scFocus = pv (ix.scFocus);
    s.scBoostDb = pv (ix.scAmount);
    s.listen = pv (ix.scListen) >= 0.5f;
    s.xover = pv (ix.xover);
    s.subComp = pv (ix.subComp);
    s.subDrive = pv (ix.subDrive);
    s.subLevelDb = pv (ix.subLevel);
    s.drive = pv (ix.drive);
    s.mix = pv (ix.mix);
    s.outputDb = pv (ix.outGain);
    s.clip = pv (ix.clip) >= 0.5f;
    s.bypass = pv (ix.bypass) >= 0.5f;
    return s;
}

void X9AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isController())
            handleController (m.getControllerNumber(), m.getControllerValue());
    }
    midi.clear();

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                hostBpm.store (static_cast<float> (*bpm), std::memory_order_relaxed);

    const int total = buffer.getNumSamples();
    for (int start = 0; start < total; start += maxBlock)
        processChunk (buffer, start, juce::jmin (maxBlock, total - start));
}

void X9AudioProcessor::processChunk (juce::AudioBuffer<float>& buffer, int start, int n)
{
    auto settings = currentSettings();
    const int mainIn = getMainBusNumInputChannels();
    const int mainOut = getMainBusNumOutputChannels();
    auto* scBus = getBus (true, 1);
    const bool scEnabled = scBus != nullptr && scBus->isEnabled() && scBus->getNumberOfChannels() > 0;
    // EXTERNAL with no sidechain routed: fall back to the main signal (and tell the editor)
    scMissing.store (settings.externalSidechain && ! scEnabled, std::memory_order_relaxed);
    if (settings.externalSidechain && ! scEnabled) settings.externalSidechain = false;
    engine.setSettings (settings);

    // gather: main L/R (mono duplicated), sidechain L/R
    const auto mainBuf = getBusBuffer (buffer, true, 0);
    for (int ch = 0; ch < 4; ++ch)
    {
        float* dst = work.getWritePointer (ch);
        const float* src = nullptr;
        if (ch < 2 && mainIn > 0)
            src = mainBuf.getReadPointer (juce::jmin (ch, mainBuf.getNumChannels() - 1), start);
        else if (ch >= 2 && scEnabled)
        {
            const auto scBuf = getBusBuffer (buffer, true, 1);
            if (scBuf.getNumChannels() > 0)
                src = scBuf.getReadPointer (juce::jmin (ch - 2, scBuf.getNumChannels() - 1), start);
        }
        if (src != nullptr) juce::FloatVectorOperations::copy (dst, src, n);
        else                juce::FloatVectorOperations::clear (dst, n);
    }

    juce::dsp::AudioBlock<float> block (work.getArrayOfWritePointers(), 4, static_cast<size_t> (n));
    auto up = oversampler->processSamplesUp (block);
    const int upN = static_cast<int> (up.getNumSamples());
    float inPk = 0.0f, outPk = 0.0f, gr = 0.0f;
    for (int off = 0; off < upN; off += chunkSize * osFactor)
    {
        const int m = juce::jmin (chunkSize * osFactor, upN - off);
        const auto st = engine.process (up.getChannelPointer (0) + off, up.getChannelPointer (1) + off,
                                        up.getChannelPointer (2) + off, up.getChannelPointer (3) + off, m);
        inPk = juce::jmax (inPk, st.inPeak);
        outPk = juce::jmax (outPk, st.outPeak);
        gr = juce::jmin (gr, st.minGr);
        detDb.store (st.detDb, std::memory_order_relaxed);
        autoMakeup.store (st.autoMakeupDb, std::memory_order_relaxed);

        // history frames (10 ms)
        frameIn = juce::jmax (frameIn, st.inPeak);
        frameOut = juce::jmax (frameOut, st.outPeak);
        frameGr = juce::jmin (frameGr, st.minGr);
        frameCount += m / osFactor;
        if (frameCount >= frameSamples)
        {
            const int w = histWrite.load (std::memory_order_relaxed);
            histIn[static_cast<size_t> (w)].store (x9::gainToDb (frameIn), std::memory_order_relaxed);
            histOut[static_cast<size_t> (w)].store (x9::gainToDb (frameOut), std::memory_order_relaxed);
            histGr[static_cast<size_t> (w)].store (frameGr, std::memory_order_relaxed);
            histWrite.store ((w + 1) % historySize, std::memory_order_relaxed);
            frameCount -= frameSamples;
            frameIn = frameOut = 0.0f;
            frameGr = 0.0f;
        }
    }
    oversampler->processSamplesDown (block);

    for (int ch = 0; ch < mainOut && ch < buffer.getNumChannels(); ++ch)
        juce::FloatVectorOperations::copy (buffer.getWritePointer (ch, start), work.getReadPointer (juce::jmin (ch, 1)), n);
    for (int ch = mainOut; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, start, n);

    inMeter.store (juce::jmax (inPk, inMeter.load (std::memory_order_relaxed) * 0.9f), std::memory_order_relaxed);
    outMeter.store (juce::jmax (outPk, outMeter.load (std::memory_order_relaxed) * 0.9f), std::memory_order_relaxed);
    grNow.store (gr, std::memory_order_relaxed);
}

void X9AudioProcessor::copyHistory (Frame* dest, int n) const
{
    n = juce::jmin (n, historySize);
    const int w = histWrite.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
    {
        const auto k = static_cast<size_t> ((w - n + i + historySize) % historySize);
        dest[i] = { histIn[k].load (std::memory_order_relaxed), histOut[k].load (std::memory_order_relaxed),
                    histGr[k].load (std::memory_order_relaxed) };
    }
}

//==============================================================================
// CC learn (same as Bassline YF-21)
void X9AudioProcessor::handleController (int cc, int value)
{
    if (cc < 0 || cc >= numCcs)
        return;
    const int armed = learnCcParam.exchange (-1);
    if (armed >= 0 && armed < Params::numParams)
    {
        for (auto& c : ccToParam)
            if (c.load() == armed) c.store (-1);
        ccToParam[static_cast<size_t> (cc)].store (armed);
        lastLearnedCc.store (cc);
        ccLearnCount.fetch_add (1);
    }
    const int idx = ccToParam[static_cast<size_t> (cc)].load();
    if (idx >= 0 && idx < Params::numParams)
        paramList[static_cast<size_t> (idx)]->setValueNotifyingHost (static_cast<float> (value) / 127.0f);
}

int X9AudioProcessor::ccForParam (int paramIndex) const
{
    for (int cc = 0; cc < numCcs; ++cc)
        if (ccToParam[static_cast<size_t> (cc)].load() == paramIndex)
            return cc;
    return -1;
}

void X9AudioProcessor::clearCcForParam (int paramIndex)
{
    for (auto& c : ccToParam)
        if (c.load() == paramIndex) c.store (-1);
}

void X9AudioProcessor::clearAllCcs()
{
    for (auto& c : ccToParam) c.store (-1);
}

juce::String X9AudioProcessor::ccMapToString() const
{
    juce::StringArray items;
    for (int cc = 0; cc < numCcs; ++cc)
    {
        const int idx = ccToParam[static_cast<size_t> (cc)].load();
        if (idx >= 0 && idx < Params::numParams)
            items.add (juce::String (cc) + "=" + Params::specs[idx].id);
    }
    return items.joinIntoString (",");
}

void X9AudioProcessor::ccMapFromString (const juce::String& text)
{
    clearAllCcs();
    for (const auto& item : juce::StringArray::fromTokens (text, ",", ""))
    {
        const int cc = item.upToFirstOccurrenceOf ("=", false, false).getIntValue();
        const int idx = paramIndexForId (item.fromFirstOccurrenceOf ("=", false, false));
        if (cc >= 0 && cc < numCcs && idx >= 0 && item.containsChar ('='))
            ccToParam[static_cast<size_t> (cc)].store (idx);
    }
}

//==============================================================================
juce::AudioProcessorEditor* X9AudioProcessor::createEditor()
{
    return new X9AudioProcessorEditor (*this);
}

void X9AudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    juce::ValueTree extra ("X9Extra");
    extra.setProperty ("ccMap", ccMapToString(), nullptr);
    extra.setProperty ("uiScale", uiScale, nullptr);
    extra.setProperty ("presetName", presets.getCurrentName(), nullptr);
    extra.setProperty ("presetModified", presets.isModified(), nullptr);
    state.removeChild (state.getChildWithName ("X9Extra"), nullptr);
    state.appendChild (extra, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void X9AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;
    auto state = juce::ValueTree::fromXml (*xml);
    const auto extra = state.getChildWithName ("X9Extra");
    state.removeChild (extra, nullptr);
    apvts.replaceState (state);

    if (extra.isValid())
    {
        ccMapFromString (extra.getProperty ("ccMap").toString());
        uiScale = juce::jlimit (0.5f, 1.5f, static_cast<float> (extra.getProperty ("uiScale", 0.85f)));
        presets.restoreSession (extra.getProperty ("presetName").toString(),
                                static_cast<bool> (extra.getProperty ("presetModified", false)));
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new X9AudioProcessor();
}
