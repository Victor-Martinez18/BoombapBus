#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "BusCompressor.h"

namespace ParamIDs
{
    inline constexpr auto threshold    = "threshold";
    inline constexpr auto ratio        = "ratio";
    inline constexpr auto makeup       = "makeup";
    inline constexpr auto attack       = "attack";
    inline constexpr auto release      = "release";
    inline constexpr auto mix          = "mix";
    inline constexpr auto range        = "range";
    inline constexpr auto scHpf        = "schpf";
    inline constexpr auto link         = "link";
    inline constexpr auto compIn       = "compin";
    inline constexpr auto extSc        = "extsc";
    inline constexpr auto peakClip     = "peakclip";
    inline constexpr auto oversampling = "oversampling";
}

class BoombapBusProcessor : public juce::AudioProcessor
{
public:
    BoombapBusProcessor();
    ~BoombapBusProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Boombap Bus"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Medidor de reduccion de ganancia (dB) para la interfaz
    std::atomic<float> meterGr[2] { 0.0f, 0.0f };

    static const juce::StringArray ratioChoices, attackChoices, releaseChoices, osChoices;
    static const float ratioValues[], attackValuesMs[], releaseValuesS[];

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateSettings();
    void processChunk (juce::AudioBuffer<float>& buffer, int start, int numSamples);
    void setOversamplingIndex (int index);

    BusCompressor comp;

    // Indice 0 = 1x (sin oversampling), 1 = 2x, 2 = 4x, 3 = 8x
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 4> mainOS, scOS;
    int currentOs = -1;
    double baseRate = 44100.0;
    int maxBlock = 512;

    juce::AudioBuffer<float> scCopy;

    std::atomic<float>* pThreshold = nullptr; std::atomic<float>* pRatio = nullptr;
    std::atomic<float>* pMakeup = nullptr;    std::atomic<float>* pAttack = nullptr;
    std::atomic<float>* pRelease = nullptr;   std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pRange = nullptr;     std::atomic<float>* pHpf = nullptr;
    std::atomic<float>* pLink = nullptr;      std::atomic<float>* pCompIn = nullptr;
    std::atomic<float>* pExtSc = nullptr;     std::atomic<float>* pClip = nullptr;
    std::atomic<float>* pOs = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BoombapBusProcessor)
};
