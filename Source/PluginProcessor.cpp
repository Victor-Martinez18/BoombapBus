#include "PluginProcessor.h"
#include "PluginEditor.h"

const juce::StringArray BoombapBusProcessor::ratioChoices   { "1.5:1", "2:1", "4:1", "10:1" };
const float             BoombapBusProcessor::ratioValues[]  { 1.5f, 2.0f, 4.0f, 10.0f };
const juce::StringArray BoombapBusProcessor::attackChoices  { "0.01 ms", "0.1 ms", "0.3 ms", "1 ms", "3 ms", "10 ms", "30 ms" };
const float             BoombapBusProcessor::attackValuesMs[] { 0.01f, 0.1f, 0.3f, 1.0f, 3.0f, 10.0f, 30.0f };
const juce::StringArray BoombapBusProcessor::releaseChoices { "0.1 s", "0.2 s", "0.4 s", "0.6 s", "0.8 s", "1.2 s", "Auto" };
const float             BoombapBusProcessor::releaseValuesS[] { 0.1f, 0.2f, 0.4f, 0.6f, 0.8f, 1.2f, -1.0f };
const juce::StringArray BoombapBusProcessor::osChoices      { "1x", "2x", "4x", "8x" };

//==============================================================================
BoombapBusProcessor::BoombapBusProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                        .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pThreshold = apvts.getRawParameterValue (ParamIDs::threshold);
    pRatio     = apvts.getRawParameterValue (ParamIDs::ratio);
    pMakeup    = apvts.getRawParameterValue (ParamIDs::makeup);
    pAttack    = apvts.getRawParameterValue (ParamIDs::attack);
    pRelease   = apvts.getRawParameterValue (ParamIDs::release);
    pMix       = apvts.getRawParameterValue (ParamIDs::mix);
    pRange     = apvts.getRawParameterValue (ParamIDs::range);
    pHpf       = apvts.getRawParameterValue (ParamIDs::scHpf);
    pLink      = apvts.getRawParameterValue (ParamIDs::link);
    pCompIn    = apvts.getRawParameterValue (ParamIDs::compIn);
    pExtSc     = apvts.getRawParameterValue (ParamIDs::extSc);
    pClip      = apvts.getRawParameterValue (ParamIDs::peakClip);
    pOs        = apvts.getRawParameterValue (ParamIDs::oversampling);
}

juce::AudioProcessorValueTreeState::ParameterLayout BoombapBusProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto dbAttr = AudioParameterFloatAttributes().withLabel ("dB")
                     .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; });

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::threshold, 1 }, "Threshold",
                     NormalisableRange<float> (-40.0f, 0.0f, 0.1f), -10.0f, dbAttr));

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::ratio, 1 }, "Ratio", ratioChoices, 2));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::makeup, 1 }, "Makeup",
                     NormalisableRange<float> (0.0f, 24.0f, 0.1f), 0.0f, dbAttr));

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::attack, 1 }, "Attack", attackChoices, 5));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::release, 1 }, "Release", releaseChoices, 6));

    auto pctAttr = AudioParameterFloatAttributes().withLabel ("%")
                      .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " %"; });

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::mix, 1 }, "Mix",
                     NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, pctAttr));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::range, 1 }, "Range",
                     NormalisableRange<float> (1.0f, 40.0f, 0.1f), 40.0f,
                     AudioParameterFloatAttributes().withLabel ("dB")
                        .withStringFromValueFunction ([] (float v, int) { return v >= 39.99f ? String ("Full") : String (v, 1) + " dB"; })));

    NormalisableRange<float> hpfRange (20.0f, 2000.0f, 1.0f);
    hpfRange.setSkewForCentre (200.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::scHpf, 1 }, "SC High Pass", hpfRange, 20.0f,
                     AudioParameterFloatAttributes().withLabel ("Hz")
                        .withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? String ("Off") : String (roundToInt (v)) + " Hz"; })));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::link, 1 }, "Stereo Link",
                     NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, pctAttr));

    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::compIn, 1 },   "Comp In", true));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::extSc, 1 },    "Ext Sidechain", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::peakClip, 1 }, "Peak Clip", false));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::oversampling, 1 }, "Oversampling", osChoices, 1));

    return { p.begin(), p.end() };
}

//==============================================================================
bool BoombapBusProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    if (in != out)
        return false;

    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void BoombapBusProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    baseRate = sampleRate;
    maxBlock = juce::jmax (1, samplesPerBlock);

    for (int i = 1; i < 4; ++i)
    {
        mainOS[(size_t) i] = std::make_unique<juce::dsp::Oversampling<float>> (
            2, (size_t) i, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
        scOS[(size_t) i] = std::make_unique<juce::dsp::Oversampling<float>> (
            2, (size_t) i, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
        mainOS[(size_t) i]->initProcessing ((size_t) maxBlock);
        scOS[(size_t) i]->initProcessing ((size_t) maxBlock);
    }

    scCopy.setSize (2, maxBlock, false, true, true);

    currentOs = -1;
    setOversamplingIndex ((int) pOs->load());
}

void BoombapBusProcessor::setOversamplingIndex (int index)
{
    index = juce::jlimit (0, 3, index);
    if (index == currentOs)
        return;

    currentOs = index;
    comp.prepare (baseRate * (double) (1 << index));

    if (index > 0)
    {
        mainOS[(size_t) index]->reset();
        scOS[(size_t) index]->reset();
        setLatencySamples (juce::roundToInt (mainOS[(size_t) index]->getLatencyInSamples()));
    }
    else
    {
        setLatencySamples (0);
    }
}

void BoombapBusProcessor::updateSettings()
{
    BusCompressor::Settings s;
    s.thresholdDb = pThreshold->load();
    s.ratio       = ratioValues[juce::jlimit (0, 3, (int) pRatio->load())];
    s.attackMs    = attackValuesMs[juce::jlimit (0, 6, (int) pAttack->load())];
    s.releaseS    = releaseValuesS[juce::jlimit (0, 6, (int) pRelease->load())];
    s.makeupDb    = pMakeup->load();
    s.rangeDb     = pRange->load();
    s.scHpfHz     = pHpf->load();
    s.link        = pLink->load() * 0.01f;
    s.mix         = pMix->load() * 0.01f;
    s.compIn      = pCompIn->load() > 0.5f;
    s.peakClip    = pClip->load() > 0.5f;
    comp.setSettings (s);
}

void BoombapBusProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();

    // Canales de salida extra (si los hubiera) en silencio
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, numSamples);

    if (numSamples == 0)
        return;

    setOversamplingIndex ((int) pOs->load());
    updateSettings();

    // Si el host manda un bloque mayor al previsto, se procesa por partes
    for (int start = 0; start < numSamples; start += maxBlock)
        processChunk (buffer, start, juce::jmin (maxBlock, numSamples - start));
}

void BoombapBusProcessor::processChunk (juce::AudioBuffer<float>& buffer, int start, int numSamples)
{
    auto mainBuf = getBusBuffer (buffer, true, 0);
    const int numMain = juce::jmin (2, mainBuf.getNumChannels());
    if (numMain == 0)
        return;

    float* mainCh[2] = { mainBuf.getWritePointer (0, start),
                         mainBuf.getWritePointer (numMain > 1 ? 1 : 0, start) };

    // Sidechain externo (si el host lo envia)
    int numSc = 0;
    if (pExtSc->load() > 0.5f && getBusCount (true) > 1 && getBus (true, 1)->isEnabled())
    {
        auto scBuf = getBusBuffer (buffer, true, 1);
        numSc = juce::jmin (2, scBuf.getNumChannels());
        for (int c = 0; c < numSc; ++c)
            scCopy.copyFrom (c, 0, scBuf, c, start, numSamples);
    }

    float gr[2] = { 0.0f, 0.0f };

    if (currentOs == 0)
    {
        if (numSc > 0)
            comp.process (mainCh, numMain, scCopy.getArrayOfReadPointers(), numSc, numSamples, gr);
        else
            comp.process (mainCh, numMain, mainCh, numMain, numSamples, gr);
    }
    else
    {
        auto& os = *mainOS[(size_t) currentOs];
        juce::dsp::AudioBlock<float> block (mainCh, (size_t) numMain, (size_t) numSamples);
        auto up = os.processSamplesUp (block);

        float* upCh[2] = { up.getChannelPointer (0), up.getChannelPointer (numMain > 1 ? 1 : 0) };
        const int upLen = (int) up.getNumSamples();

        if (numSc > 0)
        {
            juce::dsp::AudioBlock<float> scBlock (scCopy.getArrayOfWritePointers(), (size_t) numSc, (size_t) numSamples);
            auto upSc = scOS[(size_t) currentOs]->processSamplesUp (scBlock);
            const float* scPtrs[2] = { upSc.getChannelPointer (0), upSc.getChannelPointer (numSc > 1 ? 1 : 0) };
            comp.process (upCh, numMain, scPtrs, numSc, upLen, gr);
        }
        else
        {
            comp.process (upCh, numMain, upCh, numMain, upLen, gr);
        }

        os.processSamplesDown (block);
    }

    for (int c = 0; c < 2; ++c)
    {
        const float prev = meterGr[c].load();
        meterGr[c].store (juce::jmax (prev, gr[c]));   // la interfaz lee y resetea
    }
}

//==============================================================================
juce::AudioProcessorEditor* BoombapBusProcessor::createEditor()
{
    return new BoombapBusEditor (*this);
}

void BoombapBusProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void BoombapBusProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BoombapBusProcessor();
}
