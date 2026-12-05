#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
    const juce::Colour cream  (0xffefe2c0);
    const juce::Colour orange (0xffe8661c);
    const juce::Colour panel  (0xff1b1a19);

    // --- Medidor: posiciones de los segmentos en la imagen original ---------
    constexpr float meterX = 126.0f, meterY = 294.0f, meterW = 770.0f, meterH = 80.0f;
    constexpr float segEdges[20] = { 128, 171, 216, 257, 298, 339, 380, 423, 467, 509,
                                     552, 595, 636, 676, 715, 753, 790, 826, 860, 895 };
    constexpr float rowY[2][2]   = { { 296, 327 }, { 343, 374 } };
    // Marcas de la escala: dB -> x
    constexpr float tickDb[6] = { 0, 2, 4, 8, 12, 20 };
    constexpr float tickX[6]  = { 170, 308, 443, 580, 712, 840 };

    float dbAtX (float x)
    {
        if (x <= tickX[0])
            return (x - tickX[0]) * (tickDb[1] - tickDb[0]) / (tickX[1] - tickX[0]);
        for (int i = 0; i < 5; ++i)
            if (x <= tickX[i + 1])
                return tickDb[i] + (x - tickX[i]) * (tickDb[i + 1] - tickDb[i]) / (tickX[i + 1] - tickX[i]);
        return tickDb[5] + (x - tickX[5]) * (tickDb[5] - tickDb[4]) / (tickX[5] - tickX[4]);
    }
}

//==============================================================================
BoombapLookAndFeel::BoombapLookAndFeel()
{
    setColour (juce::BubbleComponent::backgroundColourId, panel.withAlpha (0.95f));
    setColour (juce::BubbleComponent::outlineColourId, orange);
    setColour (juce::TooltipWindow::textColourId, cream);
}

void BoombapLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                           float startAngle, float endAngle, juce::Slider&)
{
    // La perilla ya esta pintada en el fondo; aqui solo dibujamos el indicador crema rotado.
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float scale = bounds.getWidth() / 170.0f;           // el componente mide 170 px de imagen
    const auto c      = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    const float rInner = 17.0f * scale, rOuter = 76.0f * scale, width = 10.0f * scale;

    juce::Path pointer;
    pointer.addRoundedRectangle (-width * 0.5f, -rOuter, width, rOuter - rInner, width * 0.5f);
    const auto xf = juce::AffineTransform::rotation (angle).translated (c.x, c.y);

    // sombra
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (c.x + 1.5f * scale, c.y + 2.0f * scale));

    // cuerpo con un poco de degradado
    juce::ColourGradient grad (cream.brighter (0.15f), c.x, c.y - rOuter, cream.darker (0.25f), c.x, c.y, false);
    g.setGradientFill (grad);
    g.fillPath (pointer, xf);

    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.strokePath (pointer, juce::PathStrokeType (0.8f * scale), xf);
}

juce::Font BoombapLookAndFeel::getSliderPopupFont (juce::Slider&)
{
    return juce::Font (juce::FontOptions (15.0f, juce::Font::bold));
}

int BoombapLookAndFeel::getSliderPopupPlacement (juce::Slider&)
{
    return juce::BubbleComponent::below;
}

//==============================================================================
LedButton::LedButton (const juce::String& name, juce::Image ledImage, juce::Rectangle<float> ledRectInButton)
    : juce::Button (name), led (std::move (ledImage)), ledRel (ledRectInButton)
{
    setClickingTogglesState (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void LedButton::paintButton (juce::Graphics& g, bool isOver, bool isDown)
{
    const auto b = getLocalBounds().toFloat();
    const auto r = juce::Rectangle<float> (b.getX() + ledRel.getX() * b.getWidth(),
                                           b.getY() + ledRel.getY() * b.getHeight(),
                                           ledRel.getWidth() * b.getWidth(),
                                           ledRel.getHeight() * b.getHeight());
    if (getToggleState())
    {
        // brillo alrededor del LED
        juce::ColourGradient glow (orange.withAlpha (0.35f), r.getCentreX(), r.getCentreY(),
                                   orange.withAlpha (0.0f), r.getCentreX() + r.getWidth(), r.getCentreY(), true);
        g.setGradientFill (glow);
        g.fillEllipse (r.expanded (r.getWidth() * 0.6f, r.getHeight() * 0.9f));
        g.drawImage (led, r, juce::RectanglePlacement::stretchToFit);
    }

    if (isDown)
    {
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.fillRoundedRectangle (b.reduced (b.getWidth() * 0.06f), 6.0f);
    }
    else if (isOver)
    {
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.fillRoundedRectangle (b.reduced (b.getWidth() * 0.06f), 6.0f);
    }
}

//==============================================================================
GainReductionMeter::GainReductionMeter()
{
    lit = juce::ImageCache::getFromMemory (BinaryData::meter_lit_png, BinaryData::meter_lit_pngSize);
    setInterceptsMouseClicks (false, false);
}

void GainReductionMeter::paint (juce::Graphics& g)
{
    const float sx = (float) getWidth() / meterW, sy = (float) getHeight() / meterH;

    for (int row = 0; row < 2; ++row)
    {
        for (int i = 0; i < 19; ++i)
        {
            const float x0 = segEdges[i], x1 = segEdges[i + 1];
            const float threshold = juce::jmax (0.1f, dbAtX ((x0 + x1) * 0.5f));
            if (gr[row] < threshold)
                break;

            const auto src = juce::Rectangle<int> ((int) (x0 - meterX), (int) (rowY[row][0] - meterY),
                                                   (int) (x1 - x0), (int) (rowY[row][1] - rowY[row][0]));
            const auto dst = juce::Rectangle<float> (src.getX() * sx, src.getY() * sy,
                                                     src.getWidth() * sx, src.getHeight() * sy);
            g.drawImage (lit, dst.getX(), dst.getY(), dst.getWidth(), dst.getHeight(),
                         src.getX(), src.getY(), src.getWidth(), src.getHeight());
        }
    }
}

//==============================================================================
OversamplingSelector::OversamplingSelector (juce::RangedAudioParameter& p)
    : param (p),
      attachment (p, [this] (float v) { index = juce::roundToInt (v); repaint(); })
{
    attachment.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void OversamplingSelector::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    // la caja mide 195 x 85 px de imagen; el texto va en los primeros 120 px
    const auto textArea = b.withWidth (b.getWidth() * 120.0f / 195.0f);
    const auto txt = BoombapBusProcessor::osChoices[juce::jlimit (0, 3, index)];

    g.setFont (juce::Font (juce::FontOptions (b.getHeight() * 0.52f, juce::Font::bold)));
    g.setColour (orange.withAlpha (0.25f));
    g.drawText (txt, textArea.translated (0.0f, 1.0f).expanded (1.0f), juce::Justification::centred);
    g.setColour (cream);
    g.drawText (txt, textArea, juce::Justification::centred);
}

void OversamplingSelector::step (int delta)
{
    const int next = juce::jlimit (0, 3, index + delta);
    if (next != index)
        attachment.setValueAsCompleteGesture ((float) next);
}

void OversamplingSelector::mouseDown (const juce::MouseEvent& e)
{
    const float relX = (float) e.x / (float) getWidth();
    const float relY = (float) e.y / (float) getHeight();

    if (relX > 120.0f / 195.0f)
        step (relY < 0.5f ? 1 : -1);          // flechas arriba / abajo
    else
        step (index >= 3 ? -3 : 1);           // clic en el numero: recorre 1x-2x-4x-8x
}

void OversamplingSelector::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (std::abs (w.deltaY) > 0.0f)
        step (w.deltaY > 0.0f ? 1 : -1);
}

//==============================================================================
BoombapBusEditor::BoombapBusEditor (BoombapBusProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    background = juce::ImageCache::getFromMemory (BinaryData::background_jpg, BinaryData::background_jpgSize);

    struct Spec { const char* id; float cx, cy; };
    const Spec specs[9] = { { ParamIDs::threshold, 234.5f, 554.0f }, { ParamIDs::ratio,   509.5f, 555.0f }, { ParamIDs::makeup, 785.5f, 555.0f },
                            { ParamIDs::attack,    234.5f, 779.0f }, { ParamIDs::release, 510.5f, 781.0f }, { ParamIDs::mix,    786.0f, 781.0f },
                            { ParamIDs::range,     227.5f, 1078.0f }, { ParamIDs::scHpf,  510.5f, 1078.0f }, { ParamIDs::link,  795.0f, 1078.0f } };

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.paramId = specs[i].id;
        k.cx = specs[i].cx;
        k.cy = specs[i].cy;
        auto& s = k.slider;
        s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        s.setPopupDisplayEnabled (true, true, this);
        s.setMouseDragSensitivity (220);
        s.setMouseCursor (juce::MouseCursor::PointingHandCursor);
        addAndMakeVisible (s);

        k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, k.paramId, s);

        if (auto* param = proc.apvts.getParameter (k.paramId))
            s.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    }

    auto led = [] (const void* d, int sz) { return juce::ImageCache::getFromMemory (d, sz); };

    // Rectangulo del LED relativo a cada boton (boton = 135 x 107 px de imagen)
    compInBtn = std::make_unique<LedButton> ("Comp In", led (BinaryData::led0_png, BinaryData::led0_pngSize),
                    juce::Rectangle<float> ((116.0f - 80.0f) / 135.0f, (1352.0f - 1338.0f) / 107.0f, 64.0f / 135.0f, 34.0f / 107.0f));
    extScBtn  = std::make_unique<LedButton> ("Ext Sidechain", led (BinaryData::led1_png, BinaryData::led1_pngSize),
                    juce::Rectangle<float> ((353.0f - 315.0f) / 135.0f, (1354.0f - 1338.0f) / 107.0f, 63.0f / 135.0f, 35.0f / 107.0f));
    clipBtn   = std::make_unique<LedButton> ("Peak Clip", led (BinaryData::led2_png, BinaryData::led2_pngSize),
                    juce::Rectangle<float> ((600.0f - 560.0f) / 135.0f, (1352.0f - 1338.0f) / 107.0f, 65.0f / 135.0f, 37.0f / 107.0f));

    for (auto* b : { compInBtn.get(), extScBtn.get(), clipBtn.get() })
        addAndMakeVisible (*b);

    compInAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ParamIDs::compIn,   *compInBtn);
    extScAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ParamIDs::extSc,    *extScBtn);
    clipAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ParamIDs::peakClip, *clipBtn);

    osSelector = std::make_unique<OversamplingSelector> (*proc.apvts.getParameter (ParamIDs::oversampling));
    addAndMakeVisible (*osSelector);
    addAndMakeVisible (meter);

    setResizable (true, true);
    setResizeLimits (384, 576, 1024, 1536);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (Layout::imageW / Layout::imageH);
    setSize (512, 768);

    startTimerHz (30);
}

BoombapBusEditor::~BoombapBusEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

juce::Rectangle<int> BoombapBusEditor::scaled (float x, float y, float w, float h) const
{
    const float s = (float) getWidth() / Layout::imageW;
    return juce::Rectangle<float> (x * s, y * s, w * s, h * s).getSmallestIntegerContainer();
}

void BoombapBusEditor::paint (juce::Graphics& g)
{
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (background, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
}

void BoombapBusEditor::resized()
{
    for (auto& k : knobs)
        k.slider.setBounds (scaled (k.cx - 85.0f, k.cy - 85.0f, 170.0f, 170.0f));

    compInBtn->setBounds (scaled (80.0f,  1338.0f, 135.0f, 107.0f));
    extScBtn ->setBounds (scaled (315.0f, 1338.0f, 135.0f, 107.0f));
    clipBtn  ->setBounds (scaled (560.0f, 1338.0f, 135.0f, 107.0f));
    osSelector->setBounds (scaled (785.0f, 1340.0f, 195.0f, 85.0f));
    meter.setBounds (scaled (meterX, meterY, meterW, meterH));
}

void BoombapBusEditor::timerCallback()
{
    for (int c = 0; c < 2; ++c)
    {
        const float v = proc.meterGr[c].exchange (0.0f);
        // subida instantanea, caida suave
        displayGr[c] = v > displayGr[c] ? v : displayGr[c] + (v - displayGr[c]) * 0.2f;
    }
    meter.setLevels (displayGr[0], displayGr[1]);
}
