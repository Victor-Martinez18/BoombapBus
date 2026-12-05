#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

//==============================================================================
// Todas las coordenadas de la interfaz estan en pixeles de la imagen original (1024 x 1536)
// y se escalan al tamano actual de la ventana.
namespace Layout
{
    constexpr float imageW = 1024.0f, imageH = 1536.0f;
}

//==============================================================================
class BoombapLookAndFeel : public juce::LookAndFeel_V4
{
public:
    BoombapLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    juce::Font getSliderPopupFont (juce::Slider&) override;
    int getSliderPopupPlacement (juce::Slider&) override;
};

//==============================================================================
class LedButton : public juce::Button
{
public:
    LedButton (const juce::String& name, juce::Image ledImage, juce::Rectangle<float> ledRectInButton);
    void paintButton (juce::Graphics&, bool isOver, bool isDown) override;

private:
    juce::Image led;
    juce::Rectangle<float> ledRel;   // relativo al boton, en proporciones 0..1
};

//==============================================================================
class GainReductionMeter : public juce::Component
{
public:
    GainReductionMeter();
    void setLevels (float leftDb, float rightDb) { gr[0] = leftDb; gr[1] = rightDb; repaint(); }
    void paint (juce::Graphics&) override;

private:
    juce::Image lit;
    float gr[2] { 0.0f, 0.0f };
};

//==============================================================================
class OversamplingSelector : public juce::Component
{
public:
    OversamplingSelector (juce::RangedAudioParameter& p);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void step (int delta);
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment attachment;
    int index = 0;
};

//==============================================================================
class BoombapBusEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BoombapBusEditor (BoombapBusProcessor&);
    ~BoombapBusEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    juce::Rectangle<int> scaled (float x, float y, float w, float h) const;

    BoombapBusProcessor& proc;
    BoombapLookAndFeel lnf;
    juce::Image background;

    struct Knob
    {
        const char* paramId = nullptr;
        float cx = 0.0f, cy = 0.0f;
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    std::array<Knob, 9> knobs;

    std::unique_ptr<LedButton> compInBtn, extScBtn, clipBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> compInAtt, extScAtt, clipAtt;

    GainReductionMeter meter;
    std::unique_ptr<OversamplingSelector> osSelector;

    float displayGr[2] { 0.0f, 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BoombapBusEditor)
};
