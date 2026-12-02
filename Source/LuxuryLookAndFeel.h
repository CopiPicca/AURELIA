#pragma once

#include <JuceHeader.h>
#include <cmath>

namespace AureliaColors
{
    inline const juce::Colour bgObsidian     { 0xff0d0e11 };
    inline const juce::Colour bgCharcoal     { 0xff13151a };
    inline const juce::Colour panelSurface   { 0xff16181f };
    inline const juce::Colour panelInset     { 0xff0a0b0e };
    inline const juce::Colour goldBright     { 0xfff3e5ab };
    inline const juce::Colour goldPrimary    { 0xffd4af37 };
    inline const juce::Colour goldAntique    { 0xffaa7c11 };
    inline const juce::Colour goldHairline   { 0xffc5a059 };
    inline const juce::Colour ivoryText      { 0xffede6d6 };
    inline const juce::Colour mutedText      { 0xff948c7e };
    inline const juce::Colour meterAmber     { 0xffe09f2d };
    inline const juce::Colour meterRed       { 0xffd94b43 };
}

class LuxuryGoldLookAndFeel : public juce::LookAndFeel_V4
{
public:
    LuxuryGoldLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, AureliaColors::bgObsidian);
        setColour (juce::ComboBox::backgroundColourId,        AureliaColors::panelInset);
        setColour (juce::ComboBox::textColourId,              AureliaColors::ivoryText);
        setColour (juce::ComboBox::outlineColourId,           AureliaColors::goldHairline.withAlpha (0.45f));
        setColour (juce::ComboBox::arrowColourId,             AureliaColors::goldPrimary);

        setColour (juce::PopupMenu::backgroundColourId,           AureliaColors::bgCharcoal);
        setColour (juce::PopupMenu::textColourId,                 AureliaColors::ivoryText);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, AureliaColors::goldPrimary.withAlpha (0.22f));
        setColour (juce::PopupMenu::highlightedTextColourId,      AureliaColors::goldBright);

        setColour (juce::TextButton::buttonColourId,   AureliaColors::panelSurface);
        setColour (juce::TextButton::buttonOnColourId, AureliaColors::goldAntique.withAlpha (0.38f));
        setColour (juce::TextButton::textColourOffId,  AureliaColors::ivoryText);
        setColour (juce::TextButton::textColourOnId,   AureliaColors::goldBright);

        setColour (juce::Slider::textBoxTextColourId,       AureliaColors::goldBright);
        setColour (juce::Slider::textBoxBackgroundColourId, AureliaColors::panelInset);
        setColour (juce::Slider::textBoxOutlineColourId,    AureliaColors::goldHairline.withAlpha (0.35f));

        setColour (juce::Label::textColourId, AureliaColors::ivoryText);
        setColour (juce::AlertWindow::backgroundColourId, AureliaColors::bgCharcoal);
        setColour (juce::AlertWindow::textColourId,       AureliaColors::ivoryText);
        setColour (juce::AlertWindow::outlineColourId,    AureliaColors::goldHairline.withAlpha (0.5f));
    }

    void drawRotarySlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPosProportional,
                           float rotaryStartAngle,
                           float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<float> (static_cast<float> (x),
                                                    static_cast<float> (y),
                                                    static_cast<float> (width),
                                                    static_cast<float> (height)).reduced (4.0f);

        const float diameter = juce::jmin (bounds.getWidth(), bounds.getHeight());
        const float radius   = diameter * 0.5f;
        const auto centre    = bounds.getCentre();
        const bool isHero    = (diameter >= 84.0f);

        const float toAngle = rotaryStartAngle
                            + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

        // 1. Scale ticks around outer perimeter
        const int numTicks     = isHero ? 21 : 11;
        const float tickOuterR = radius - 1.0f;
        const float tickInnerR = radius - (isHero ? 5.5f : 4.0f);

        for (int i = 0; i < numTicks; ++i)
        {
            const float norm  = static_cast<float> (i) / static_cast<float> (numTicks - 1);
            const float angle = rotaryStartAngle + norm * (rotaryEndAngle - rotaryStartAngle);
            const bool active = (norm <= sliderPosProportional + 0.001f);

            const float sinA = std::sin (angle);
            const float cosA = -std::cos (angle);

            g.setColour (active ? AureliaColors::goldBright.withAlpha (0.85f)
                                : AureliaColors::goldHairline.withAlpha (0.22f));
            g.drawLine (centre.x + sinA * tickInnerR, centre.y + cosA * tickInnerR,
                        centre.x + sinA * tickOuterR, centre.y + cosA * tickOuterR,
                        (i % 2 == 0 && isHero) ? 1.4f : 1.0f);
        }

        // 2. Glowing champagne-gold arc track
        const float arcRadius   = radius - (isHero ? 9.5f : 7.0f);
        const float arcThickness = isHero ? 3.0f : 2.2f;

        juce::Path trackArc;
        trackArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius,
                                0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (juce::Colour (0xff1d2028));
        g.strokePath (trackArc, juce::PathStrokeType (arcThickness,
                                                      juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));

        if (sliderPosProportional > 0.001f)
        {
            juce::Path valueArc;
            valueArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius,
                                    0.0f, rotaryStartAngle, toAngle, true);

            // Soft champagne outer glow
            g.setColour (AureliaColors::goldBright.withAlpha (0.20f));
            g.strokePath (valueArc, juce::PathStrokeType (arcThickness + 4.5f,
                                                          juce::PathStrokeType::curved,
                                                          juce::PathStrokeType::rounded));

            // Crisp bright gold arc
            g.setColour (AureliaColors::goldBright);
            g.strokePath (valueArc, juce::PathStrokeType (arcThickness,
                                                          juce::PathStrokeType::curved,
                                                          juce::PathStrokeType::rounded));
        }

        // 3. Outer heavy knurled metallic black bezel + drop shadow
        const float bezelRadius = arcRadius - (isHero ? 5.5f : 4.0f);
        const auto bezelRect    = juce::Rectangle<float> (centre.x - bezelRadius,
                                                          centre.y - bezelRadius,
                                                          bezelRadius * 2.0f,
                                                          bezelRadius * 2.0f);

        // Shadow under hardware knob
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.fillEllipse (bezelRect.translated (0.0f, isHero ? 3.5f : 2.0f).expanded (1.5f));

        // Knurled rim body
        juce::ColourGradient bezelGrad (juce::Colour (0xff2b2e38), centre.x, bezelRect.getY(),
                                        juce::Colour (0xff090a0d), centre.x, bezelRect.getBottom(),
                                        false);
        g.setGradientFill (bezelGrad);
        g.fillEllipse (bezelRect);

        // Knurling notches around the black metallic rim
        const int knurlCount = isHero ? 36 : 24;
        for (int k = 0; k < knurlCount; ++k)
        {
            const float a = static_cast<float> (k) * juce::MathConstants<float>::twoPi
                          / static_cast<float> (knurlCount);
            const float sinA = std::sin (a);
            const float cosA = -std::cos (a);
            g.setColour (k % 2 == 0 ? juce::Colours::white.withAlpha (0.07f)
                                    : juce::Colours::black.withAlpha (0.55f));
            g.drawLine (centre.x + sinA * (bezelRadius - 3.2f), centre.y + cosA * (bezelRadius - 3.2f),
                        centre.x + sinA * (bezelRadius - 0.3f), centre.y + cosA * (bezelRadius - 0.3f),
                        1.0f);
        }

        // Fine hairline bezel rim
        g.setColour (AureliaColors::goldHairline.withAlpha (0.28f));
        g.drawEllipse (bezelRect.reduced (0.5f), 0.9f);

        // 4. Inner brushed-gold metallic cap
        const float capRadius = bezelRadius * (isHero ? 0.72f : 0.68f);
        const auto capRect    = juce::Rectangle<float> (centre.x - capRadius,
                                                        centre.y - capRadius,
                                                        capRadius * 2.0f,
                                                        capRadius * 2.0f);

        // Recessed shadow groove between black bezel and gold cap
        g.setColour (juce::Colours::black.withAlpha (0.75f));
        g.fillEllipse (capRect.expanded (1.6f));

        juce::ColourGradient goldCapGrad (AureliaColors::goldBright,
                                          capRect.getX(), capRect.getY(),
                                          AureliaColors::goldAntique,
                                          capRect.getRight(), capRect.getBottom(),
                                          true);
        goldCapGrad.addColour (0.45, AureliaColors::goldPrimary);
        g.setGradientFill (goldCapGrad);
        g.fillEllipse (capRect);

        // Subtle brushed concentric ring on cap
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.drawEllipse (capRect.reduced (0.8f), 1.0f);

        g.setColour (AureliaColors::goldAntique.withAlpha (0.55f));
        g.drawEllipse (capRect.reduced (capRadius * 0.25f), 0.7f);

        // 5. Crisp white/gold indicator notch line rotating with value
        juce::Path pointer;
        const float pointerLen   = capRadius * 0.76f;
        const float pointerStart = capRadius * 0.20f;
        const float pointerW     = isHero ? 2.6f : 2.0f;

        pointer.addRoundedRectangle (-pointerW * 0.5f, -pointerLen,
                                     pointerW, pointerLen - pointerStart,
                                     pointerW * 0.5f);

        const auto transform = juce::AffineTransform::rotation (toAngle).translated (centre.x, centre.y);

        // Subtle notch shadow
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillPath (pointer, transform.translated (0.0f, 1.0f));

        // Crisp ivory-white / bright gold indicator notch
        g.setColour (slider.isEnabled() ? juce::Colour (0xfffffdf4)
                                        : AureliaColors::mutedText);
        g.fillPath (pointer, transform);
    }

    juce::Label* createSliderTextBox (juce::Slider& slider) override
    {
        auto* label = juce::LookAndFeel_V4::createSliderTextBox (slider);
        label->setJustificationType (juce::Justification::centred);
        label->setFont (juce::Font (juce::FontOptions (11.5f, juce::Font::bold)));
        label->setColour (juce::Label::backgroundColourId, AureliaColors::panelInset);
        label->setColour (juce::Label::outlineColourId,    AureliaColors::goldHairline.withAlpha (0.30f));
        label->setColour (juce::Label::textColourId,       AureliaColors::goldBright);
        return label;
    }

    void drawComboBox (juce::Graphics& g, int width, int height, bool isButtonDown,
                       int, int, int, int, juce::ComboBox& box) override
    {
        const auto bounds = juce::Rectangle<float> (0.0f, 0.0f,
                                                    static_cast<float> (width),
                                                    static_cast<float> (height)).reduced (0.5f);
        const float corner = 4.0f;

        g.setColour (AureliaColors::panelInset);
        g.fillRoundedRectangle (bounds, corner);

        g.setColour (isButtonDown ? AureliaColors::goldPrimary
                                  : AureliaColors::goldHairline.withAlpha (0.45f));
        g.drawRoundedRectangle (bounds, corner, 1.0f);

        // Gold chevron arrow
        const float arrowX = static_cast<float> (width) - 16.0f;
        const float arrowY = static_cast<float> (height) * 0.5f;
        juce::Path arrow;
        arrow.startNewSubPath (arrowX - 4.5f, arrowY - 2.0f);
        arrow.lineTo (arrowX, arrowY + 2.5f);
        arrow.lineTo (arrowX + 4.5f, arrowY - 2.0f);

        g.setColour (box.isEnabled() ? AureliaColors::goldPrimary : AureliaColors::mutedText);
        g.strokePath (arrow, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 1, box.getWidth() - 28, box.getHeight() - 2);
        label.setFont (juce::Font (juce::FontOptions (12.5f, juce::Font::plain)));
    }

    void drawPopupMenuBackground (juce::Graphics& g, int width, int height) override
    {
        g.fillAll (AureliaColors::bgCharcoal);
        g.setColour (AureliaColors::goldHairline.withAlpha (0.5f));
        g.drawRect (0, 0, width, height, 1);
    }

    void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area,
                            bool isSeparator, bool isActive, bool isHighlighted,
                            bool isTicked, bool, const juce::String& text,
                            const juce::String&, const juce::Drawable*,
                            const juce::Colour*) override
    {
        if (isSeparator)
        {
            g.setColour (AureliaColors::goldHairline.withAlpha (0.25f));
            g.fillRect (area.reduced (6, 0).withHeight (1).withCentre (area.getCentre()));
            return;
        }

        auto r = area.reduced (3, 1);
        if (isHighlighted && isActive)
        {
            g.setColour (AureliaColors::goldPrimary.withAlpha (0.18f));
            g.fillRoundedRectangle (r.toFloat(), 3.0f);
            g.setColour (AureliaColors::goldHairline.withAlpha (0.45f));
            g.drawRoundedRectangle (r.toFloat(), 3.0f, 0.8f);
        }

        g.setColour (isTicked ? AureliaColors::goldBright
                              : (isHighlighted ? AureliaColors::ivoryText
                                               : AureliaColors::ivoryText.withAlpha (0.85f)));
        g.setFont (juce::Font (juce::FontOptions (12.5f, isTicked ? juce::Font::bold : juce::Font::plain)));

        auto textArea = r.reduced (10, 0);
        if (isTicked)
        {
            g.fillEllipse (static_cast<float> (textArea.getX()),
                           static_cast<float> (textArea.getCentreY()) - 2.5f, 5.0f, 5.0f);
        }
        g.drawFittedText (text, textArea.withTrimmedLeft (12),
                          juce::Justification::centredLeft, 1);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour&, bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override
    {
        const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
        const bool isOn   = button.getToggleState();

        juce::Colour fillColour = AureliaColors::panelSurface;
        if (isOn)
            fillColour = AureliaColors::goldAntique.withAlpha (0.34f);
        else if (shouldDrawButtonAsDown)
            fillColour = AureliaColors::panelSurface.brighter (0.12f);
        else if (shouldDrawButtonAsHighlighted)
            fillColour = AureliaColors::panelSurface.brighter (0.06f);

        g.setColour (fillColour);
        g.fillRoundedRectangle (bounds, 4.0f);

        const auto borderColour = isOn
            ? AureliaColors::goldBright.withAlpha (0.85f)
            : AureliaColors::goldHairline.withAlpha (shouldDrawButtonAsHighlighted ? 0.65f : 0.35f);

        g.setColour (borderColour);
        g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& button,
                         bool, bool) override
    {
        g.setFont (juce::Font (juce::FontOptions (11.5f, juce::Font::bold)));
        g.setColour (button.getToggleState() ? AureliaColors::goldBright
                                             : AureliaColors::ivoryText);
        g.drawFittedText (button.getButtonText(), button.getLocalBounds().reduced (4, 2),
                          juce::Justification::centred, 1);
    }
};
