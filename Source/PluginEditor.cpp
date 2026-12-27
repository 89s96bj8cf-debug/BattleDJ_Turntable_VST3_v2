#include "PluginEditor.h"

#include <cmath>

//==============================================================================
namespace
{
    // Matte charcoal body + brushed chrome + pastel lavender control vinyl palette.
    const juce::Colour kBodyColour       (0xFF181A1E);
    const juce::Colour kBodyTopColour    (0xFF1C1F24);
    const juce::Colour kBodyBottomColour (0xFF141619);
    const juce::Colour kPanelColour      (0xFF15171B);
    const juce::Colour kLineColour       (0xFF262B33);
    const juce::Colour kLineBright       (0xFF343B45);
    const juce::Colour kTextPrimary      (0xFFF1F5F9);
    const juce::Colour kTextMuted        (0xFF8C939C);
    const juce::Colour kTextDim          (0xFF6B7280);
    const juce::Colour kChromeLight      (0xFFD1D5DB);
    const juce::Colour kChromeMid        (0xFF9CA3AF);
    const juce::Colour kLavender         (0xFFC49AE8);
    const juce::Colour kLavenderDeep     (0xFFB380DE);
    const juce::Colour kLavenderSheen    (0xFFDFC2F7);
    const juce::Colour kGroovePurple     (0xFF9A6BC2);
    const juce::Colour kLabelBlack       (0xFF141518);
    const juce::Colour kCobalt           (0xFF2563EB);
    const juce::Colour kLedRed           (0xFFEF4444);

    // Pastel performance accents (8 hot cue pads, 6 pattern pads)
    const juce::uint32 kHotCueColours[8] =
    {
        0xFFF2D98D, 0xFFC49AE8, 0xFF9FE3C2, 0xFF9CC7F2,
        0xFFF4A9A0, 0xFFEFA6D0, 0xFFF5C08A, 0xFFC5E39A
    };
    const juce::uint32 kPatternColours[6] =
    {
        0xFFF2D98D, 0xFFC49AE8, 0xFF9FE3C2, 0xFF9CC7F2, 0xFFF4A9A0, 0xFFEFA6D0
    };

    // Shared editor geometry (920 x 580)
    namespace Layout
    {
        constexpr int rightX = 464;
        constexpr int rightW = 440;
        constexpr int knobSize = 38;
        constexpr int knobRow1Y = 100;
        constexpr int knobRow2Y = 176;
        constexpr float knobCentres[4] = { 519.0f, 629.0f, 739.0f, 849.0f };
    }

    juce::Font makeFont (float height, const juce::String& style = "Regular")
    {
        return juce::Font (juce::FontOptions().withHeight (height).withStyle (style));
    }

    juce::Rectangle<float> circleRect (float cx, float cy, float r) noexcept
    {
        return { cx - r, cy - r, r * 2.0f, r * 2.0f };
    }

    // Shared gate-curve geometry (must mirror BattleDJAudioProcessor::gateFromFader).
    float openHalfForSharpness (float sharpness) noexcept
    {
        return 0.06f + 0.44f * (1.0f - sharpness);
    }

    float rampForSharpness (float sharpness) noexcept
    {
        return 0.02f + 0.10f * (1.0f - sharpness);
    }

    juce::String formatSeconds (double seconds)
    {
        const int total = (int) std::lround (juce::jmax (0.0, seconds));
        return juce::String (total / 60) + ":" + juce::String (total % 60).paddedLeft ('0', 2);
    }
}

//==============================================================================
// BattleDJLookAndFeel
BattleDJLookAndFeel::BattleDJLookAndFeel()
{
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xFF1B1F25));
    setColour (juce::PopupMenu::textColourId, juce::Colour (0xFFE5E7EB));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xFF2A2F38));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colour (0xFFF8FAFC));
    setColour (juce::PopupMenu::headerTextColourId, kTextMuted);
}

void BattleDJLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                            float sliderPosProportional, float rotaryStartAngle,
                                            float rotaryEndAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
    const auto centre = bounds.getCentre();
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;

    const float ringR = radius - 2.0f;
    const float knobR = radius - 6.5f;
    const float angle = rotaryStartAngle + juce::jlimit (0.0f, 1.0f, sliderPosProportional)
                                            * (rotaryEndAngle - rotaryStartAngle);

    // outer arc track
    {
        juce::Path track;
        track.addCentredArc (centre.x, centre.y, ringR, ringR, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (juce::Colour (0xFF2B3038));
        g.strokePath (track, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // value arc (pastel lavender accent)
    if (sliderPosProportional > 0.002f)
    {
        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, ringR, ringR, 0.0f, rotaryStartAngle, angle, true);
        g.setColour (kLavender);
        g.strokePath (arc, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // optional detent ticks (used by the 4-position SPEED knob)
    const int detents = (int) slider.getProperties().getWithDefault ("detents", 0);
    if (detents > 1)
    {
        for (int i = 0; i < detents; ++i)
        {
            const float a = rotaryStartAngle + ((float) i / (float) (detents - 1)) * (rotaryEndAngle - rotaryStartAngle);
            const juce::Point<float> p1 (centre.x + std::sin (a) * (ringR - 4.2f), centre.y - std::cos (a) * (ringR - 4.2f));
            const juce::Point<float> p2 (centre.x + std::sin (a) * (ringR + 2.0f), centre.y - std::cos (a) * (ringR + 2.0f));
            g.setColour (juce::Colour (0xFF6B7280));
            g.drawLine (juce::Line<float> (p1, p2), 1.0f);
        }
    }

    // knob drop shadow
    g.setColour (juce::Colour (0x55000000));
    g.fillEllipse (circleRect (centre.x + 0.5f, centre.y + 1.8f, knobR));

    // knob body
    {
        juce::ColourGradient body (juce::Colour (0xFF3B424C), centre.x - knobR * 0.55f, centre.y - knobR * 0.65f,
                                   juce::Colour (0xFF1A1D22), centre.x + knobR * 0.55f, centre.y + knobR * 0.75f, false);
        g.setGradientFill (body);
        g.fillEllipse (circleRect (centre.x, centre.y, knobR));
        g.setColour (juce::Colour (0xFF4D5560));
        g.drawEllipse (circleRect (centre.x, centre.y, knobR), 1.0f);
    }

    // brushed top cap
    {
        g.setColour (juce::Colour (0xFF23272E));
        g.fillEllipse (circleRect (centre.x, centre.y, knobR * 0.68f));
        g.setColour (juce::Colour (0xFF3A414B));
        g.drawEllipse (circleRect (centre.x, centre.y, knobR * 0.68f), 0.8f);
    }

    // pointer
    {
        const float pInner = knobR * 0.22f;
        const float pOuter = knobR - 2.2f;
        juce::Path pointer;
        pointer.startNewSubPath (centre.x + std::sin (angle) * pInner, centre.y - std::cos (angle) * pInner);
        pointer.lineTo (centre.x + std::sin (angle) * pOuter, centre.y - std::cos (angle) * pOuter);
        g.setColour (kTextPrimary);
        g.strokePath (pointer, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const juce::Point<float> tip (centre.x + std::sin (angle) * (pOuter - 1.0f),
                                      centre.y - std::cos (angle) * (pOuter - 1.0f));
        g.setColour (kLavender);
        g.fillEllipse (circleRect (tip.x, tip.y, 1.8f));
    }
}

void BattleDJLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool isButtonDown,
                                        int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);

    g.setColour (juce::Colour (0x55000000));
    g.fillRoundedRectangle (bounds.translated (0.0f, 1.5f).reduced (0.5f), 5.0f);

    g.setColour (juce::Colour (0xFF1F2329));
    g.fillRoundedRectangle (bounds.reduced (0.5f), 5.0f);

    g.setColour ((isButtonDown || box.isMouseOver (true)) ? juce::Colour (0xFF4B5563) : kLineBright);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 5.0f, 1.0f);

    // chevron
    const float cx = (float) buttonX + (float) buttonW * 0.5f;
    const float cy = (float) buttonY + (float) buttonH * 0.5f;
    juce::Path chevron;
    chevron.startNewSubPath (cx - 4.0f, cy - 1.8f);
    chevron.lineTo (cx, cy + 2.4f);
    chevron.lineTo (cx + 4.0f, cy - 1.8f);
    g.setColour (kLavender);
    g.strokePath (chevron, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Font BattleDJLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return makeFont (10.5f, "Bold");
}

void BattleDJLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (11, 1, box.getWidth() - 34, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setColour (juce::Label::textColourId, juce::Colour (0xFFE5E7EB));
    label.setJustificationType (juce::Justification::centredLeft);
    label.setBorderSize (juce::BorderSize<int> (0));
}

void BattleDJLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (juce::Colour (0xFF1B1F25));
    g.setColour (juce::Colour (0xFF3A424E));
    g.drawRect (0, 0, width, height, 1);
}

juce::Font BattleDJLookAndFeel::getPopupMenuFont()
{
    return makeFont (11.5f);
}

void BattleDJLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area,
                                             bool isSeparator, bool isActive, bool isHighlighted, bool isTicked, bool hasSubMenu,
                                             const juce::String& text, const juce::String& shortcutKeyText,
                                             const juce::Drawable* icon, const juce::Colour* textColourToUse)
{
    juce::ignoreUnused (hasSubMenu, icon);

    if (isSeparator)
    {
        g.setColour (kLineBright);
        g.fillRect (area.reduced (10, 0).withHeight (1));
        return;
    }

    auto r = area.reduced (1);
    if (isHighlighted && isActive)
    {
        g.setColour (kLavender.withAlpha (0.16f));
        g.fillRoundedRectangle (r.toFloat().reduced (3.0f, 1.0f), 4.0f);
    }

    const juce::Colour base = textColourToUse != nullptr
                                  ? *textColourToUse
                                  : (isActive ? juce::Colour (0xFFE5E7EB) : kTextDim);
    g.setColour (isTicked ? kLavender : base);
    g.setFont (makeFont (11.5f, isTicked ? "Bold" : "Regular"));

    auto textArea = r.reduced (10, 0);
    if (isTicked)
    {
        g.fillEllipse ((float) textArea.getX(), (float) textArea.getCentreY() - 2.5f, 5.0f, 5.0f);
        textArea.removeFromLeft (12);
    }
    if (shortcutKeyText.isNotEmpty())
        g.drawFittedText (shortcutKeyText, textArea.removeFromRight (40), juce::Justification::centredRight, 1);

    g.drawFittedText (text, textArea, juce::Justification::centredLeft, 1);
}

//==============================================================================
// TurntableComponent
TurntableComponent::TurntableComponent (BattleDJAudioProcessor& p)
    : processor (p)
{
    motorParam = p.apvts.getRawParameterValue ("motorPlay");
    setInterceptsMouseClicks (true, false);
}

void TurntableComponent::flushManualRevolutions()
{
    // Hand this frame's revolutions to the audio thread. If the audio thread had
    // not yet picked up the previous hand-over, keep it and resend it next frame.
    const double total = pendingRevs + (double) carryRevs;
    pendingRevs = 0.0;
    if (std::abs (total) < 1.0e-9)
    {
        carryRevs = 0.0f;
        return;
    }

    const float handed = (float) total;
    const float unconsumed = processor.manualScratchDelta.exchange (handed, std::memory_order_acq_rel);
    carryRevs = (unconsumed != 0.0f) ? unconsumed : 0.0f;
}

void TurntableComponent::mouseDown (const juce::MouseEvent& e)
{
    const float dx = e.position.x - kCentreX;
    const float dy = e.position.y - kCentreY;
    if (dx * dx + dy * dy > kBezelRadius * kBezelRadius)
        return;

    dragging = true;
    lastAngle = std::atan2 (dy, dx);
    processor.manualPlatterHeld.store (true, std::memory_order_relaxed);
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void TurntableComponent::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;

    const float ang = std::atan2 (e.position.y - kCentreY, e.position.x - kCentreX);
    float delta = ang - lastAngle;
    delta = std::remainder (delta, juce::MathConstants<float>::twoPi); // wrap to [-pi, pi]
    lastAngle = ang;

    pendingRevs += (double) delta / (double) juce::MathConstants<float>::twoPi;
}

void TurntableComponent::mouseUp (const juce::MouseEvent&)
{
    dragging = false;
    processor.manualPlatterHeld.store (false, std::memory_order_relaxed);
    setMouseCursor (juce::MouseCursor::NormalCursor);
}

void TurntableComponent::mouseMove (const juce::MouseEvent& e)
{
    const float dx = e.position.x - kCentreX;
    const float dy = e.position.y - kCentreY;
    const bool over = dx * dx + dy * dy <= kBezelRadius * kBezelRadius;
    setMouseCursor (over ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void TurntableComponent::paint (juce::Graphics& g)
{
    using namespace juce;

    const float angle  = processor.platterAngle.load (std::memory_order_relaxed);
    const float motor  = juce::jlimit (0.0f, 1.0f, processor.motorSpeed.load (std::memory_order_relaxed));
    const float groove = juce::jlimit (0.0f, 1.0f, processor.groovePos.load (std::memory_order_relaxed));
    const bool  motorOn = motorParam != nullptr && motorParam->load() >= 0.5f;
    const float twoPi = juce::MathConstants<float>::twoPi;

    const float cx = kCentreX, cy = kCentreY;

    // ---- platter well + soft drop shadow ----
    g.setColour (juce::Colour (0x88000000));
    g.fillEllipse (circleRect (cx + 2.0f, cy + 8.0f, kBezelRadius + 5.0f));
    g.setColour (juce::Colour (0xFF0F1114));
    g.fillEllipse (circleRect (cx, cy, kBezelRadius + 3.2f));

    // ---- bright brushed chrome platter bezel ----
    {
        ColourGradient chrome (juce::Colour (0xFFF3F4F6), cx - 95.0f, cy - 115.0f,
                               juce::Colour (0xFF8C939C), cx + 105.0f, cy + 120.0f, false);
        chrome.addColour (0.30f, kChromeLight);
        chrome.addColour (0.66f, kChromeMid);
        chrome.addColour (0.86f, juce::Colour (0xFFC8CDD4));
        g.setGradientFill (chrome);
        g.fillEllipse (circleRect (cx, cy, kBezelRadius));
    }

    // lathe-turned concentric hairline rings on the chrome
    for (float r = kVinylRadius + 5.0f; r < kBezelRadius - 1.5f; r += 3.1f)
    {
        const int idx = (int) ((r - kVinylRadius) / 3.1f);
        g.setColour ((idx % 2 == 0) ? juce::Colour (0x2AFFFFFF) : juce::Colour (0x18111827));
        g.drawEllipse (circleRect (cx, cy, r), 0.9f);
    }

    // bezel rim highlight + outer edge
    g.setColour (juce::Colour (0x70FFFFFF));
    g.drawEllipse (circleRect (cx, cy, kBezelRadius - 1.2f), 1.4f);
    g.setColour (juce::Colour (0xFF6B7280));
    g.drawEllipse (circleRect (cx, cy, kBezelRadius), 1.2f);

    // ---- rotating strobe-dot ring on the chrome rim ----
    {
        const int numDots = 72;
        for (int i = 0; i < numDots; ++i)
        {
            const float a = angle + (float) i * twoPi / (float) numDots;
            const float sinA = std::sin (a), cosA = std::cos (a);

            if (i % 18 == 0)
            {
                const juce::Point<float> p1 (cx + sinA * (kStrobeRadius - 3.8f), cy - cosA * (kStrobeRadius - 3.8f));
                const juce::Point<float> p2 (cx + sinA * (kStrobeRadius + 3.8f), cy - cosA * (kStrobeRadius + 3.8f));
                g.setColour (juce::Colour (0xFF4B5563));
                g.drawLine (juce::Line<float> (p1, p2), 2.2f);
                g.setColour (juce::Colour (0x55FFFFFF));
                g.drawLine (juce::Line<float> (p1.translated (-0.6f, -0.6f), p2.translated (-0.6f, -0.6f)), 0.7f);
            }
            else
            {
                const float rx = cx + sinA * kStrobeRadius;
                const float ry = cy - cosA * kStrobeRadius;
                g.setColour (juce::Colour (0xFF565E6A));
                g.fillEllipse (rx - 1.25f, ry - 1.25f, 2.5f, 2.5f);
                g.setColour (juce::Colour (0x66FFFFFF));
                g.fillEllipse (rx - 1.8f, ry - 1.95f, 1.1f, 1.1f);
            }
        }
    }

    // inner lip shadow between bezel and vinyl
    g.setColour (juce::Colour (0x66000000));
    g.drawEllipse (circleRect (cx, cy, kVinylRadius + 2.4f), 3.2f);

    // ---- pastel lavender / light purple control vinyl ----
    {
        g.setColour (juce::Colour (0xFF8F5FBD));
        g.fillEllipse (circleRect (cx, cy, kVinylRadius + 0.6f));

        ColourGradient vinyl (juce::Colour (0xFFD3B0F4), cx - 28.0f, cy - 36.0f,
                              juce::Colour (0xFFA56FD2), cx + 86.0f, cy + 100.0f, true);
        vinyl.addColour (0.40f, kLavender);
        vinyl.addColour (0.78f, kLavenderDeep);
        g.setGradientFill (vinyl);
        g.fillEllipse (circleRect (cx, cy, kVinylRadius));

        g.saveState();
        {
            Path clip;
            clip.addEllipse (circleRect (cx, cy, kVinylRadius));
            g.reduceClipRegion (clip);
        }

        // fixed soft sheen sweep
        {
            ColourGradient sheen (juce::Colour (0x00FFFFFF), cx - 95.0f, cy - 100.0f,
                                  juce::Colour (0x00FFFFFF), cx + 85.0f, cy + 95.0f, false);
            sheen.addColour (0.00f, juce::Colour (0x3ADFC2F7));
            sheen.addColour (0.38f, juce::Colour (0x00DFC2F7));
            sheen.addColour (0.68f, juce::Colour (0x00FFFFFF));
            sheen.addColour (1.00f, juce::Colour (0x14FFFFFF));
            g.setGradientFill (sheen);
            g.fillRect (circleRect (cx, cy, kVinylRadius + 2.0f));
        }

        // subtle lilac sheen arc that rotates with the record
        {
            Path sheenArc;
            const float arcMid = kVinylRadius * 0.72f;
            const float arcThick = kVinylRadius * 0.44f;
            sheenArc.addCentredArc (cx, cy, arcMid, arcMid, 0.0f, angle - 2.65f, angle - 2.10f, true);
            g.setColour (juce::Colour (0x30DFC2F7));
            g.strokePath (sheenArc, PathStrokeType (arcThick, PathStrokeType::curved, PathStrokeType::butt));
        }

        // concentric grooves (darker purple) + fine lilac highlight edges
        for (float r = kLabelRadius + 5.0f; r <= kVinylRadius - 3.5f; r += 2.3f)
        {
            const int gi = (int) ((r - kLabelRadius) / 2.3f);
            g.setColour (kGroovePurple.withAlpha (0.50f));
            g.drawEllipse (circleRect (cx, cy, r), 0.85f);
            if (gi % 2 == 0)
            {
                g.setColour (kLavenderSheen.withAlpha (0.22f));
                g.drawEllipse (circleRect (cx, cy, r + 0.85f), 0.6f);
            }
        }

        // track-gap bands
        for (float r : { 66.0f, 88.0f, 108.0f })
        {
            g.setColour (kGroovePurple.withAlpha (0.62f));
            g.drawEllipse (circleRect (cx, cy, r), 1.5f);
        }

        g.restoreState();

        // vinyl outer edge highlight
        g.setColour (juce::Colour (0x55FFFFFF));
        g.drawEllipse (circleRect (cx, cy, kVinylRadius - 0.7f), 1.0f);
    }

    // ---- cobalt blue cue-tape strip, rotating with the record ----
    {
        const float tapeAngle = angle - 0.52f;
        g.saveState();
        g.addTransform (AffineTransform::rotation (tapeAngle, cx, cy));

        const Rectangle<float> strip (cx + kLabelRadius + 4.0f, cy - 5.5f, kVinylRadius - kLabelRadius - 8.0f, 11.0f);
        g.setColour (juce::Colour (0x33000000));
        g.fillRoundedRectangle (strip.translated (0.0f, 1.5f), 2.0f);
        g.setColour (kCobalt);
        g.fillRoundedRectangle (strip, 2.0f);
        g.setColour (juce::Colour (0x55FFFFFF));
        g.fillRoundedRectangle (strip.reduced (2.0f, 3.2f), 1.0f);
        g.setColour (juce::Colour (0xFF1D4ED8));
        g.drawRoundedRectangle (strip.reduced (0.4f), 2.0f, 0.8f);
        g.restoreState();
    }

    // ---- matte black centre label (rotates with the record) ----
    {
        g.setColour (juce::Colour (0x66000000));
        g.fillEllipse (circleRect (cx, cy + 1.5f, kLabelRadius));

        g.setGradientFill (ColourGradient (juce::Colour (0xFF1C1E22), cx, cy,
                                           juce::Colour (0xFF0C0D0F), cx + kLabelRadius, cy, true));
        g.fillEllipse (circleRect (cx, cy, kLabelRadius));
        g.setColour (juce::Colour (0xFF000000));
        g.drawEllipse (circleRect (cx, cy, kLabelRadius), 1.0f);
        g.setColour (kLavender.withAlpha (0.45f));
        g.drawEllipse (circleRect (cx, cy, kLabelRadius - 3.0f), 0.9f);

        g.saveState();
        g.addTransform (AffineTransform::rotation (angle, cx, cy));

        g.setColour (juce::Colour (0xFFF8FAFC));
        g.setFont (makeFont (12.5f, "Bold"));
        g.drawFittedText ("BATTLE DJ", Rectangle<int> ((int) cx - 40, (int) cy - 19, 80, 14), Justification::centred, 1);

        g.setColour (kLavender.withAlpha (0.55f));
        g.fillRect (Rectangle<float> (cx - 15.0f, cy - 2.5f, 30.0f, 1.0f));

        g.setColour (kLavender);
        g.setFont (makeFont (8.5f, "Bold"));
        g.drawFittedText ("DECK B  ·  45 RPM", Rectangle<int> ((int) cx - 36, (int) cy + 9, 72, 10), Justification::centred, 1);

        g.setColour (kTextMuted);
        g.setFont (makeFont (5.5f, "Regular"));
        g.drawFittedText ("HAEDAM AUDIO", Rectangle<int> ((int) cx - 34, (int) cy + 22, 68, 8), Justification::centred, 1);

        g.restoreState();
    }

    // ---- chrome spindle ----
    {
        g.setColour (juce::Colour (0x55000000));
        g.fillEllipse (circleRect (cx + 0.5f, cy + 1.8f, 7.4f));
        g.setGradientFill (ColourGradient (juce::Colour (0xFFF9FAFB), cx - 3.0f, cy - 3.5f,
                                           juce::Colour (0xFF9CA3AF), cx + 4.0f, cy + 4.5f, false));
        g.fillEllipse (circleRect (cx, cy, 7.0f));
        g.setColour (juce::Colour (0xFF6B7280));
        g.drawEllipse (circleRect (cx, cy, 7.0f), 0.9f);
        g.setColour (juce::Colour (0xFF4B5563));
        g.fillEllipse (circleRect (cx, cy, 2.1f));
        g.setColour (juce::Colour (0x99FFFFFF));
        g.fillEllipse (cx - 4.6f, cy - 4.8f, 2.6f, 2.0f);
    }

    // ---- classic red strobe / power LED near the platter edge ----
    {
        const float lx = kLedX, ly = kLedY;
        const float intensity = 0.22f + 0.78f * (motorOn ? motor : 0.0f);

        g.setColour (juce::Colour (0xFF262A31));
        g.fillEllipse (circleRect (lx, ly, 8.5f));
        g.setColour (juce::Colour (0xFF3D434D));
        g.drawEllipse (circleRect (lx, ly, 8.5f), 1.0f);

        if (intensity > 0.24f)
        {
            ColourGradient glow (kLedRed.withAlpha (0.55f * intensity), lx, ly,
                                 kLedRed.withAlpha (0.0f), lx + 24.0f, ly, true);
            g.setGradientFill (glow);
            g.fillEllipse (circleRect (lx, ly, 24.0f));
        }

        ColourGradient dome (juce::Colour (0xFFFCA5A5).withAlpha (0.30f + 0.70f * intensity), lx - 1.5f, ly - 1.8f,
                             juce::Colour (0xFFB91C1C).withAlpha (0.40f + 0.55f * intensity), lx + 2.5f, ly + 2.8f, false);
        g.setGradientFill (dome);
        g.fillEllipse (circleRect (lx, ly, 4.2f));
        g.setColour (juce::Colour (0xCCFFFFFF).withAlpha (0.20f + 0.55f * intensity));
        g.fillEllipse (lx - 2.2f, ly - 2.4f, 1.7f, 1.3f);

        g.setColour (kTextMuted);
        g.setFont (makeFont (6.5f, "Bold"));
        g.drawFittedText ("STROBE", Rectangle<int> ((int) lx - 14, (int) ly + 10, 44, 9), Justification::centredLeft, 1);
    }

    // ---- pivoted S-shaped tonearm with counterweight + headshell tracking the groove ----
    {
        const juce::Point<float> pivot { kPivotX, kPivotY };
        const juce::Point<float> toCentre { cx - pivot.x, cy - pivot.y };
        const float pivotToCentre = std::sqrt (toCentre.x * toCentre.x + toCentre.y * toCentre.y);
        const juce::Point<float> u { toCentre.x / pivotToCentre, toCentre.y / pivotToCentre };   // toward platter centre
        const juce::Point<float> nrm { -u.y, u.x };                                             // perpendicular

        // groove radius sweeps from the outer track (122 px) to the inner track (78 px)
        const float grooveRadius = 122.0f - 44.0f * groove;
        const float armLen = pivotToCentre - grooveRadius;
        const juce::Point<float> stylus { pivot.x + u.x * armLen, pivot.y + u.y * armLen };
        const juce::Point<float> headBase { pivot.x + u.x * (armLen - 16.0f), pivot.y + u.y * (armLen - 16.0f) };

        // counterweight + rear stub behind the pivot
        {
            const juce::Point<float> stubEnd { pivot.x - u.x * 40.0f, pivot.y - u.y * 40.0f };
            g.setColour (juce::Colour (0xFF3D434D));
            g.drawLine (juce::Line<float> (pivot, stubEnd), 5.5f);
            g.setColour (kChromeMid);
            g.drawLine (juce::Line<float> (pivot, stubEnd), 2.2f);

            const juce::Point<float> wc { pivot.x - u.x * 22.0f, pivot.y - u.y * 22.0f };
            g.setColour (juce::Colour (0x55000000));
            g.fillEllipse (circleRect (wc.x + 1.5f, wc.y + 2.0f, 11.0f));
            g.setGradientFill (ColourGradient (juce::Colour (0xFF4B5563), wc.x - 5.0f, wc.y - 6.0f,
                                               juce::Colour (0xFF191C20), wc.x + 6.0f, wc.y + 7.0f, false));
            g.fillEllipse (circleRect (wc.x, wc.y, 11.0f));
            g.setColour (kTextMuted);
            g.drawEllipse (circleRect (wc.x, wc.y, 11.0f), 1.0f);
            g.setColour (juce::Colour (0x33FFFFFF));
            g.drawEllipse (circleRect (wc.x, wc.y, 7.2f), 1.0f);
        }

        // S-shaped arm tube (shadow, dark edge, chrome body, highlight)
        Path arm;
        {
            const juce::Point<float> c1 { pivot.x + u.x * (armLen * 0.30f) + nrm.x * 9.0f,
                                          pivot.y + u.y * (armLen * 0.30f) + nrm.y * 9.0f };
            const juce::Point<float> c2 { pivot.x + u.x * (armLen * 0.68f) - nrm.x * 8.0f,
                                          pivot.y + u.y * (armLen * 0.68f) - nrm.y * 8.0f };
            arm.startNewSubPath (pivot.x, pivot.y);
            arm.cubicTo (c1.x, c1.y, c2.x, c2.y, headBase.x, headBase.y);
        }
        {
            Path shadow = arm;
            shadow.applyTransform (AffineTransform::translation (1.5f, 3.0f));
            g.setColour (juce::Colour (0x55000000));
            g.strokePath (shadow, PathStrokeType (5.5f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        g.setColour (juce::Colour (0xFF4B5563));
        g.strokePath (arm, PathStrokeType (5.4f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (kChromeLight);
        g.strokePath (arm, PathStrokeType (3.4f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (juce::Colour (0xFFF3F4F6));
        g.strokePath (arm, PathStrokeType (1.1f, PathStrokeType::curved, PathStrokeType::rounded));

        // headshell + cartridge, aligned with the arm tube
        {
            const float armAngle = std::atan2 (headBase.y - pivot.y, headBase.x - pivot.x);
            g.saveState();
            g.addTransform (AffineTransform::rotation (armAngle, stylus.x, stylus.y));

            g.setColour (juce::Colour (0x55000000));
            g.fillRoundedRectangle (Rectangle<float> (stylus.x - 23.0f, stylus.y - 4.0f, 30.0f, 13.0f), 2.5f);
            g.setColour (juce::Colour (0xFF23272D));
            g.fillRoundedRectangle (Rectangle<float> (stylus.x - 25.0f, stylus.y - 7.0f, 30.0f, 13.0f), 2.5f);
            g.setColour (kChromeMid);
            g.drawRoundedRectangle (Rectangle<float> (stylus.x - 25.0f, stylus.y - 7.0f, 30.0f, 13.0f), 2.5f, 0.9f);

            g.setColour (juce::Colour (0xFF0F1114));
            g.fillRoundedRectangle (Rectangle<float> (stylus.x - 14.0f, stylus.y - 5.0f, 12.0f, 9.0f), 1.5f);
            g.setColour (juce::Colour (0xFF4B5563));
            g.drawRoundedRectangle (Rectangle<float> (stylus.x - 14.0f, stylus.y - 5.0f, 12.0f, 9.0f), 1.5f, 0.7f);

            g.setColour (juce::Colour (0xFFC8CDD4));
            g.drawLine (juce::Line<float> (stylus.x - 22.0f, stylus.y - 7.0f, stylus.x - 28.0f, stylus.y - 11.0f), 1.6f);

            g.setColour (kChromeMid);
            g.fillEllipse (stylus.x - 20.5f, stylus.y - 1.6f, 2.2f, 2.2f);
            g.fillEllipse (stylus.x - 8.0f, stylus.y - 1.6f, 2.2f, 2.2f);

            g.setColour (kTextPrimary);
            g.fillEllipse (stylus.x - 2.6f, stylus.y - 1.4f, 2.8f, 2.8f);
            g.restoreState();
        }

        // arm rest + cue lever (lower right)
        {
            g.setColour (juce::Colour (0x55000000));
            g.fillRoundedRectangle (344.0f, 386.0f, 13.0f, 30.0f, 4.0f);
            g.setGradientFill (ColourGradient (kChromeLight, 345.0f, 383.0f, juce::Colour (0xFF6B7280), 358.0f, 416.0f, false));
            g.fillRoundedRectangle (345.0f, 383.0f, 11.0f, 30.0f, 4.0f);
            g.setColour (juce::Colour (0xFF1F2329));
            g.fillRoundedRectangle (338.0f, 378.0f, 25.0f, 8.0f, 3.0f);
            g.setColour (kTextMuted);
            g.drawRoundedRectangle (338.0f, 378.0f, 25.0f, 8.0f, 3.0f, 0.8f);

            g.setColour (juce::Colour (0xFF23272D));
            g.fillRoundedRectangle (372.0f, 392.0f, 30.0f, 9.0f, 4.0f);
            g.setColour (kTextMuted);
            g.drawRoundedRectangle (372.0f, 392.0f, 30.0f, 9.0f, 4.0f, 0.9f);
            g.setColour (kLavender);
            g.fillEllipse (395.5f, 394.2f, 4.6f, 4.6f);
        }

        // pivot base (drawn last so it sits over the arm root)
        {
            g.setColour (juce::Colour (0x55000000));
            g.fillEllipse (circleRect (pivot.x + 1.5f, pivot.y + 2.5f, 17.0f));
            g.setGradientFill (ColourGradient (juce::Colour (0xFFE5E7EB), pivot.x - 10.0f, pivot.y - 12.0f,
                                               juce::Colour (0xFF7B828C), pivot.x + 11.0f, pivot.y + 12.0f, false));
            g.fillEllipse (circleRect (pivot.x, pivot.y, 17.0f));
            g.setColour (juce::Colour (0xFF6B7280));
            g.drawEllipse (circleRect (pivot.x, pivot.y, 17.0f), 1.0f);
            g.setColour (juce::Colour (0xFF23272D));
            g.fillEllipse (circleRect (pivot.x, pivot.y, 9.5f));
            g.setGradientFill (ColourGradient (juce::Colour (0xFFE5E7EB), pivot.x - 3.0f, pivot.y - 3.5f,
                                               kChromeMid, pivot.x + 3.5f, pivot.y + 4.0f, false));
            g.fillEllipse (circleRect (pivot.x, pivot.y, 5.0f));
            g.setColour (juce::Colour (0xFF4B5563));
            g.fillEllipse (circleRect (pivot.x, pivot.y, 1.6f));
        }
    }

    // ---- deck caption ----
    g.setColour (kTextDim);
    g.setFont (makeFont (7.0f, "Bold"));
    g.drawFittedText ("DECK B · DIRECT DRIVE · 33 1/3 RPM", Rectangle<int> (232, 426, 188, 10), Justification::centredRight, 1);
}

//==============================================================================
// StartStopButton
StartStopButton::StartStopButton (BattleDJAudioProcessor& p)
    : juce::Button ("startStop"), processor (p)
{
    setClickingTogglesState (true);
    setWantsKeyboardFocus (false);
}

void StartStopButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto b = getLocalBounds().toFloat();
    const bool on = getToggleState();
    const float motor = juce::jlimit (0.0f, 1.0f, processor.motorSpeed.load (std::memory_order_relaxed));
    const float rad = b.getHeight() * 0.5f;

    g.setColour (juce::Colour (0x66000000));
    g.fillRoundedRectangle (b.translated (0.0f, 1.5f).reduced (0.5f), rad);

    juce::ColourGradient bg (down ? juce::Colour (0xFF191C21) : juce::Colour (0xFF2A2F37), 0.0f, b.getY(),
                             down ? juce::Colour (0xFF242931) : juce::Colour (0xFF1B1E23), 0.0f, b.getBottom(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (b.reduced (0.5f), rad);

    g.setColour (highlighted ? juce::Colour (0xFF5B6472) : juce::Colour (0xFF3D444E));
    g.drawRoundedRectangle (b.reduced (0.5f), rad, 1.0f);

    // blue LED
    const float lx = b.getX() + 19.0f, ly = b.getCentreY();
    if (on || motor > 0.02f)
    {
        const float lit = 0.30f + 0.70f * motor;
        juce::ColourGradient glow (kCobalt.withAlpha (0.50f * lit), lx, ly, kCobalt.withAlpha (0.0f), lx + 12.0f, ly, true);
        g.setGradientFill (glow);
        g.fillEllipse (circleRect (lx, ly, 12.0f));

        g.setColour (juce::Colour (0xFF3B82F6));
        g.fillEllipse (circleRect (lx, ly, 3.6f));
        g.setColour (juce::Colour (0xAAFFFFFF));
        g.fillEllipse (lx - 2.2f, ly - 2.4f, 1.9f, 1.5f);
    }
    else
    {
        g.setColour (juce::Colour (0xFF343B45));
        g.fillEllipse (circleRect (lx, ly, 3.6f));
    }
    g.setColour (juce::Colour (0xFF2A3038));
    g.drawEllipse (circleRect (lx, ly, 4.7f), 0.9f);

    g.setColour (on ? kTextPrimary : juce::Colour (0xFF9CA3AF));
    g.setFont (makeFont (8.2f, "Bold"));
    g.drawFittedText ("DECK B  MOTOR", getLocalBounds().withTrimmedLeft (30).withTrimmedRight (6), juce::Justification::centred, 1);
}

//==============================================================================
// ChoiceSegComponent
ChoiceSegComponent::ChoiceSegComponent (juce::AudioProcessorValueTreeState& state,
                                        const juce::String& parameterID,
                                        const juce::StringArray& segmentLabels,
                                        juce::Colour accentColour,
                                        juce::Colour accentColourAlt)
    : apvts (state), paramId (parameterID), labels (segmentLabels), accent (accentColour), accentAlt (accentColourAlt)
{
    param = state.getRawParameterValue (parameterID);
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

int ChoiceSegComponent::getSelectedIndex() const
{
    const int n = labels.size();
    if (param == nullptr || n <= 0)
        return 0;
    return juce::jlimit (0, n - 1, (int) std::lround (param->load()));
}

void ChoiceSegComponent::mouseDown (const juce::MouseEvent& e)
{
    const int n = labels.size();
    if (n <= 0)
        return;

    const float segW = ((float) getWidth() - 4.0f) / (float) n;
    const int idx = juce::jlimit (0, n - 1, (int) std::floor ((e.position.x - 2.0f) / segW));

    if (auto* p = apvts.getParameter (paramId))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) idx));
        p->endChangeGesture();
    }
    repaint();
}

void ChoiceSegComponent::mouseMove (const juce::MouseEvent& e)
{
    const int n = labels.size();
    if (n <= 0)
        return;
    const float segW = ((float) getWidth() - 4.0f) / (float) n;
    const int idx = juce::jlimit (0, n - 1, (int) std::floor ((e.position.x - 2.0f) / segW));
    if (idx != hoverSegment)
    {
        hoverSegment = idx;
        repaint();
    }
}

void ChoiceSegComponent::mouseExit (const juce::MouseEvent&)
{
    if (hoverSegment != -1)
    {
        hoverSegment = -1;
        repaint();
    }
}

void ChoiceSegComponent::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float rad = b.getHeight() * 0.5f;

    g.setColour (juce::Colour (0x66000000));
    g.fillRoundedRectangle (b.translated (0.0f, 1.5f).reduced (0.5f), rad);

    g.setColour (juce::Colour (0xFF1A1D22));
    g.fillRoundedRectangle (b.reduced (0.5f), rad);
    g.setColour (kLineBright);
    g.drawRoundedRectangle (b.reduced (0.5f), rad, 1.0f);

    const int n = labels.size();
    if (n <= 0)
        return;

    const float innerPad = 2.0f;
    const float segW = (b.getWidth() - innerPad * 2.0f) / (float) n;
    const float innerH = b.getHeight() - innerPad * 2.0f;
    const float innerRad = innerH * 0.5f;
    const int sel = getSelectedIndex();

    for (int i = 0; i < n; ++i)
    {
        const juce::Rectangle<float> seg (b.getX() + innerPad + segW * (float) i, b.getY() + innerPad, segW, innerH);
        const bool active = (i == sel);
        const bool hot = (i == hoverSegment);
        const juce::Colour segAccent = (n >= 3 && i == 1) ? accentAlt : accent;

        if (active)
        {
            g.setColour (segAccent.withAlpha (0.22f));
            g.fillRoundedRectangle (seg.reduced (0.5f), innerRad);
            g.setColour (segAccent.withAlpha (0.88f));
            g.drawRoundedRectangle (seg.reduced (0.5f), innerRad, 1.1f);
        }
        else if (hot)
        {
            g.setColour (juce::Colour (0x14FFFFFF));
            g.fillRoundedRectangle (seg.reduced (1.5f), innerRad);
        }

        g.setColour (active ? juce::Colour (0xFFF8FAFC) : (hot ? juce::Colour (0xFFC5CCD6) : kTextMuted));
        g.setFont (makeFont (segW > 78.0f ? 7.4f : 6.6f, "Bold"));
        g.drawFittedText (labels[i], seg.toNearestInt(), juce::Justification::centred, 1, 0.62f);
    }
}

//==============================================================================
// CaptureButton
CaptureButton::CaptureButton (BattleDJAudioProcessor& p)
    : juce::Button ("captureLive"), processor (p)
{
    setClickingTogglesState (true);
    setWantsKeyboardFocus (false);
}

void CaptureButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    juce::ignoreUnused (down);

    const auto b = getLocalBounds().toFloat();
    const bool armed = getToggleState();
    const float progress = juce::jlimit (0.0f, 1.0f, processor.captureProgress.load (std::memory_order_relaxed));
    const bool capturing = processor.capturing.load (std::memory_order_relaxed);
    const bool full = armed && ! capturing && progress >= 0.999f;
    const float rad = 6.0f;

    g.setColour (juce::Colour (0x55000000));
    g.fillRoundedRectangle (b.translated (0.0f, 1.5f).reduced (0.5f), rad);

    g.setColour (armed ? juce::Colour (0xFF241B1D) : juce::Colour (0xFF1F2329));
    g.fillRoundedRectangle (b.reduced (0.5f), rad);
    g.setColour (armed ? juce::Colour (0xFF7F2A2A) : (highlighted ? juce::Colour (0xFF4B5563) : kLineBright));
    g.drawRoundedRectangle (b.reduced (0.5f), rad, 1.0f);

    // record LED
    const float lx = b.getX() + 13.0f, ly = b.getCentreY();
    const float litAmt = capturing ? 1.0f : (armed ? 0.62f : 0.0f);
    if (litAmt > 0.0f)
    {
        juce::ColourGradient glow (kLedRed.withAlpha (0.55f * litAmt), lx, ly, kLedRed.withAlpha (0.0f), lx + 10.0f, ly, true);
        g.setGradientFill (glow);
        g.fillEllipse (circleRect (lx, ly, 10.0f));

        g.setColour (kLedRed);
        g.fillEllipse (circleRect (lx, ly, 3.0f));
        g.setColour (juce::Colour (0x99FFFFFF));
        g.fillEllipse (lx - 1.8f, ly - 2.0f, 1.6f, 1.3f);
    }
    else
    {
        g.setColour (juce::Colour (0xFF343B45));
        g.fillEllipse (circleRect (lx, ly, 3.0f));
    }
    g.setColour (juce::Colour (0xFF2A3038));
    g.drawEllipse (circleRect (lx, ly, 4.0f), 0.9f);

    const juce::String text = capturing ? "REC…" : (full ? "LIVE FULL" : "CAPTURE");
    g.setColour (armed ? kTextPrimary : juce::Colour (0xFF9CA3AF));
    g.setFont (makeFont (7.6f, "Bold"));
    g.drawFittedText (text, getLocalBounds().withTrimmedLeft (22).withTrimmedRight (4), juce::Justification::centred, 1, 0.7f);

    if (armed && progress > 0.0f)
    {
        const float barW = (b.getWidth() - 12.0f) * progress;
        g.setColour (kLedRed.withAlpha (0.85f));
        g.fillRoundedRectangle (b.getX() + 6.0f, b.getBottom() - 3.2f, barW, 1.6f, 0.8f);
    }
}

//==============================================================================
// ParamToggleButton
ParamToggleButton::ParamToggleButton (const juce::String& buttonName, const juce::String& buttonLabel, juce::Colour accentColour)
    : juce::Button (buttonName), label (buttonLabel), accent (accentColour)
{
    setClickingTogglesState (true);
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void ParamToggleButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto b = getLocalBounds().toFloat();
    const bool on = getToggleState();
    const float rad = 6.0f;

    if (on)
    {
        g.setColour (accent.withAlpha (0.20f));
        g.drawRoundedRectangle (b.reduced (1.0f), rad + 1.0f, 2.4f);
    }

    g.setColour (juce::Colour (0x55000000));
    g.fillRoundedRectangle (b.translated (0.0f, 1.5f).reduced (0.5f), rad);

    g.setColour (on ? accent.withAlpha (0.18f) : (down ? juce::Colour (0xFF1A1D22) : juce::Colour (0xFF1F2329)));
    g.fillRoundedRectangle (b.reduced (0.5f), rad);
    g.setColour (on ? accent.withAlpha (0.95f) : (highlighted ? juce::Colour (0xFF4B5563) : kLineBright));
    g.drawRoundedRectangle (b.reduced (0.5f), rad, on ? 1.3f : 1.0f);

    // LED
    const float lx = b.getX() + 11.0f, ly = b.getCentreY();
    if (on)
    {
        g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.55f), lx, ly, accent.withAlpha (0.0f), lx + 10.0f, ly, true));
        g.fillEllipse (circleRect (lx, ly, 10.0f));
        g.setColour (accent);
        g.fillEllipse (circleRect (lx, ly, 3.0f));
        g.setColour (juce::Colour (0x99FFFFFF));
        g.fillEllipse (lx - 1.8f, ly - 2.0f, 1.6f, 1.3f);
    }
    else
    {
        g.setColour (juce::Colour (0xFF343B45));
        g.fillEllipse (circleRect (lx, ly, 3.0f));
    }
    g.setColour (juce::Colour (0xFF2A3038));
    g.drawEllipse (circleRect (lx, ly, 4.0f), 0.9f);

    g.setColour (on ? kTextPrimary : juce::Colour (0xFFA9B0BB));
    g.setFont (makeFont (7.4f, "Bold"));
    g.drawFittedText (label, getLocalBounds().withTrimmedLeft (20).withTrimmedRight (4), juce::Justification::centred, 1, 0.66f);
}

//==============================================================================
// ChipButton
ChipButton::ChipButton (const juce::String& buttonLabel, juce::Colour accentColour, bool primaryStyle)
    : juce::Button (buttonLabel), label (buttonLabel), accent (accentColour), primary (primaryStyle)
{
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void ChipButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto b = getLocalBounds().toFloat();
    const float rad = 6.0f;
    const bool on = getToggleState();

    g.setColour (juce::Colour (0x55000000));
    g.fillRoundedRectangle (b.translated (0.0f, 1.5f).reduced (0.5f), rad);

    if (primary)
    {
        const float a = on ? 0.88f : (down ? 0.72f : (highlighted ? 0.58f : 0.46f));
        g.setColour (accent.withAlpha (a));
        g.fillRoundedRectangle (b.reduced (0.5f), rad);
        g.setColour (accent.brighter (0.35f).withAlpha (0.95f));
        g.drawRoundedRectangle (b.reduced (0.5f), rad, 1.0f);
        g.setColour (juce::Colour (0xFF101216));
    }
    else
    {
        g.setColour (on ? accent.withAlpha (0.20f) : (down ? juce::Colour (0xFF1A1D22) : juce::Colour (0xFF1F2329)));
        g.fillRoundedRectangle (b.reduced (0.5f), rad);
        g.setColour (on ? accent.withAlpha (0.95f) : (highlighted ? accent.withAlpha (0.85f) : juce::Colour (0xFF3D444E)));
        g.drawRoundedRectangle (b.reduced (0.5f), rad, on ? 1.3f : 1.0f);
        g.setColour (on ? kTextPrimary : juce::Colour (0xFFD5DAE1));
    }

    g.setFont (makeFont (7.8f, "Bold"));
    g.drawFittedText (label, getLocalBounds().reduced (4, 0), juce::Justification::centred, 1, 0.7f);
}

//==============================================================================
// PatternPadButton
PatternPadButton::PatternPadButton (int padIndex, const juce::String& padName, juce::Colour padAccent)
    : juce::Button ("patternPad" + juce::String (padIndex)), index (padIndex), label (padName), accent (padAccent)
{
    setClickingTogglesState (false);
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void PatternPadButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto b = getLocalBounds().toFloat();
    const bool active = getToggleState();
    const float rad = 5.0f;

    if (active)
    {
        g.setColour (accent.withAlpha (0.20f));
        g.drawRoundedRectangle (b.reduced (1.0f), rad + 1.0f, 2.4f);
    }

    g.setColour (juce::Colour (0x55000000));
    g.fillRoundedRectangle (b.translated (0.0f, 1.5f).reduced (0.5f), rad);

    juce::ColourGradient bg = active
        ? juce::ColourGradient (accent.withAlpha (0.36f), b.getX(), b.getY(),
                                accent.withAlpha (0.12f), b.getX(), b.getBottom(), false)
        : juce::ColourGradient (down ? juce::Colour (0xFF1A1D22) : juce::Colour (0xFF262A32), b.getX(), b.getY(),
                                down ? juce::Colour (0xFF22262D) : juce::Colour (0xFF1B1E23), b.getX(), b.getBottom(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (b.reduced (0.5f), rad);

    g.setColour (active ? accent.withAlpha (0.95f) : (highlighted ? juce::Colour (0xFF4B5563) : kLineBright));
    g.drawRoundedRectangle (b.reduced (0.5f), rad, active ? 1.3f : 1.0f);

    // pad number (top-left)
    g.setColour (active ? kTextPrimary.withAlpha (0.75f) : kTextDim);
    g.setFont (makeFont (5.4f, "Bold"));
    g.drawFittedText (juce::String (index + 1).paddedLeft ('0', 2),
                      getLocalBounds().reduced (6, 3).withHeight (7), juce::Justification::topLeft, 1);

    // LED dot (top-right)
    const float dx = b.getRight() - 9.0f, dy = b.getY() + 8.0f;
    if (active)
    {
        g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.55f), dx, dy, accent.withAlpha (0.0f), dx + 8.0f, dy, true));
        g.fillEllipse (circleRect (dx, dy, 8.0f));
        g.setColour (accent);
        g.fillEllipse (circleRect (dx, dy, 2.3f));
    }
    else
    {
        g.setColour (juce::Colour (0xFF3A414C));
        g.fillEllipse (circleRect (dx, dy, 2.1f));
    }

    // pad name
    g.setColour (active ? juce::Colour (0xFFFFFFFF) : juce::Colour (0xFFA9B0BB));
    g.setFont (makeFont (7.5f, "Bold"));
    g.drawFittedText (label, getLocalBounds().withTrimmedTop (7).withTrimmedBottom (2).withTrimmedLeft (4).withTrimmedRight (4),
                      juce::Justification::centred, 1, 0.60f);
}

//==============================================================================
// HotCuePadComponent
HotCuePadComponent::HotCuePadComponent (BattleDJAudioProcessor& p, int padIndex, juce::Colour padAccent)
    : processor (p), index (padIndex), accent (padAccent)
{
    setInterceptsMouseClicks (true, false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void HotCuePadComponent::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || e.mods.isRightButtonDown())
    {
        processor.setHotCueFromDeckBPosition (index);
        processor.setCueArmed.store (false, std::memory_order_relaxed);
        repaint();
        return;
    }

    if (processor.setCueArmed.load (std::memory_order_relaxed))
    {
        processor.setHotCueFromDeckBPosition (index);
        processor.setCueArmed.store (false, std::memory_order_relaxed);
        repaint();
        return;
    }

    mouseHeld = true;
    processor.uiHoldMask.fetch_or (1u << index, std::memory_order_acq_rel);
    repaint();
}

void HotCuePadComponent::mouseUp (const juce::MouseEvent&)
{
    if (mouseHeld)
    {
        mouseHeld = false;
        processor.uiHoldMask.fetch_and (~(1u << index), std::memory_order_acq_rel);
        repaint();
    }
}

void HotCuePadComponent::mouseEnter (const juce::MouseEvent&)
{
    hover = true;
    repaint();
}

void HotCuePadComponent::mouseExit (const juce::MouseEvent&)
{
    hover = false;
    repaint();
}

void HotCuePadComponent::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float rad = 5.0f;

    const bool isSet = processor.isHotCueSet (index);
    const bool held = (processor.uiHoldMask.load (std::memory_order_relaxed) & (1u << index)) != 0u
                      || processor.activeHotCue.load (std::memory_order_relaxed) == index;
    const bool anchored = processor.anchorCueIndex.load (std::memory_order_relaxed) == index;
    const bool armed = processor.setCueArmed.load (std::memory_order_relaxed);

    if (held)
    {
        g.setColour (accent.withAlpha (0.22f));
        g.drawRoundedRectangle (b.reduced (1.0f), rad + 1.0f, 2.6f);
    }

    g.setColour (juce::Colour (0x55000000));
    g.fillRoundedRectangle (b.translated (0.0f, 1.5f).reduced (0.5f), rad);

    juce::ColourGradient bg = held
        ? juce::ColourGradient (accent.withAlpha (0.42f), b.getX(), b.getY(), accent.withAlpha (0.13f), b.getX(), b.getBottom(), false)
        : juce::ColourGradient (hover ? juce::Colour (0xFF282D35) : juce::Colour (0xFF22262D), b.getX(), b.getY(),
                                juce::Colour (0xFF191C21), b.getX(), b.getBottom(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (b.reduced (0.5f), rad);

    const juce::Colour border = held ? accent.withAlpha (0.95f)
                               : (anchored ? accent.withAlpha (0.72f)
                               : (armed ? juce::Colour (0xFFE5E7EB).withAlpha (0.55f)
                               : (hover ? juce::Colour (0xFF4B5563) : kLineBright)));
    g.setColour (border);
    g.drawRoundedRectangle (b.reduced (0.5f), rad, (held || anchored) ? 1.3f : 1.0f);

    // top row: C1 .. C8 + MIDI note number
    g.setColour (held ? juce::Colour (0xFFFFFFFF) : accent);
    g.setFont (makeFont (7.6f, "Bold"));
    g.drawFittedText ("C" + juce::String (index + 1),
                      getLocalBounds().reduced (6, 3).withHeight (8), juce::Justification::centredLeft, 1);

    g.setColour (kTextDim);
    g.setFont (makeFont (5.6f, "Bold"));
    g.drawFittedText (juce::String (BattleDJAudioProcessor::kFirstMidiCueNote + index),
                      getLocalBounds().reduced (6, 4).withHeight (8), juce::Justification::centredRight, 1);

    // cue name
    const juce::String name = isSet ? processor.getHotCueName (index).toUpperCase() : juce::String ("EMPTY");
    g.setColour (isSet ? (held ? juce::Colour (0xFFFFFFFF) : juce::Colour (0xFFC9CFD8)) : kTextDim);
    g.setFont (makeFont (isSet ? 7.2f : 6.4f, "Bold"));
    g.drawFittedText (name, getLocalBounds().withTrimmedTop (10).withTrimmedBottom (3).withTrimmedLeft (5).withTrimmedRight (5),
                      juce::Justification::centred, 1, 0.62f);

    // anchored marker (small accent bar on the left edge)
    if (anchored)
    {
        g.setColour (accent);
        g.fillRoundedRectangle (b.getX() + 1.5f, b.getY() + 5.0f, 2.0f, b.getHeight() - 10.0f, 1.0f);
    }
}

//==============================================================================
// CrossfaderComponent
CrossfaderComponent::CrossfaderComponent (BattleDJAudioProcessor& p)
    : processor (p)
{
    sharpnessParam = p.apvts.getRawParameterValue ("cutSharpness");
    setInterceptsMouseClicks (true, false);
}

void CrossfaderComponent::updateFromMousePosition (float x)
{
    const float left = 18.0f;
    const float right = (float) getWidth() - 18.0f;
    const float capW = 26.0f;
    const float travel = juce::jmax (1.0f, (right - left) - capW);
    const float pos = juce::jlimit (0.0f, 1.0f, (x - left - capW * 0.5f) / travel);

    processor.faderPos.store (pos, std::memory_order_relaxed);
    processor.manualFaderOverride.store (true, std::memory_order_relaxed);
    repaint();
}

void CrossfaderComponent::mouseDown (const juce::MouseEvent& e)
{
    dragging = true;
    updateFromMousePosition (e.position.x);
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void CrossfaderComponent::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging)
        updateFromMousePosition (e.position.x);
}

void CrossfaderComponent::mouseUp (const juce::MouseEvent&)
{
    dragging = false;
    processor.manualFaderOverride.store (false, std::memory_order_relaxed);
    setMouseCursor (juce::MouseCursor::NormalCursor);
}

void CrossfaderComponent::paint (juce::Graphics& g)
{
    using namespace juce;

    const float w = (float) getWidth();
    const float h = (float) getHeight();
    const float pos = juce::jlimit (0.0f, 1.0f, processor.faderPos.load (std::memory_order_relaxed));
    const float sharp = sharpnessParam != nullptr ? juce::jlimit (0.0f, 1.0f, sharpnessParam->load()) : 0.45f;
    const bool cutting = processor.activeCutLed.load (std::memory_order_relaxed) > 0.5f;

    const float left = 18.0f, right = w - 18.0f;
    const float capW = 26.0f, capH = 34.0f;
    const float travel = (right - left) - capW;
    const float slotY = 42.0f, slotH = 8.0f;

    // recessed mixer plate
    g.setColour (kPanelColour);
    g.fillRoundedRectangle (0.0f, 0.0f, w, h, 8.0f);
    g.setColour (kLineColour);
    g.drawRoundedRectangle (0.5f, 0.5f, w - 1.0f, h - 1.0f, 8.0f, 1.0f);

    // ---- LED row (cobalt blue cut LEDs) ----
    const float ledY = 14.0f;
    auto drawLed = [&g] (float x, float y, juce::Colour col, bool lit)
    {
        if (lit)
        {
            g.setGradientFill (juce::ColourGradient (col.withAlpha (0.55f), x, y, col.withAlpha (0.0f), x + 13.0f, y, true));
            g.fillEllipse (circleRect (x, y, 13.0f));
        }
        g.setColour (lit ? col : juce::Colour (0xFF2B3340));
        g.fillEllipse (circleRect (x, y, 3.3f));
        if (lit)
        {
            g.setColour (juce::Colour (0x99FFFFFF));
            g.fillEllipse (x - 1.9f, y - 2.2f, 1.8f, 1.5f);
        }
        g.setColour (juce::Colour (0xFF3A414C));
        g.drawEllipse (circleRect (x, y, 3.9f), 0.7f);
    };

    const bool leftCut  = cutting && pos < 0.5f;
    const bool rightCut = cutting && pos >= 0.5f;
    drawLed (left + 5.0f, ledY, kCobalt, leftCut);
    drawLed (right - 5.0f, ledY, kCobalt, rightCut);

    g.setFont (makeFont (7.0f, "Bold"));
    g.setColour (kTextMuted);
    g.drawFittedText ("CUT DECK B", Rectangle<int> ((int) left + 13, (int) ledY - 5, 60, 10), Justification::centredLeft, 1);
    g.drawFittedText ("CUT DECK B", Rectangle<int> ((int) right - 73, (int) ledY - 5, 60, 10), Justification::centredRight, 1);

    g.setColour (cutting ? kLavender : juce::Colour (0xFF5F6672));
    g.drawFittedText (cutting ? "CUT" : "OPEN", Rectangle<int> ((int) (w * 0.5f - 24), (int) ledY - 5, 48, 10), Justification::centred, 1);

    // ---- slot ----
    g.setColour (juce::Colour (0xFF0C0E11));
    g.fillRoundedRectangle (left - 4.0f, slotY - 3.0f, (right - left) + 8.0f, slotH + 6.0f, 7.0f);
    g.setColour (juce::Colour (0xFF2A3038));
    g.drawRoundedRectangle (left - 4.0f, slotY - 3.0f, (right - left) + 8.0f, slotH + 6.0f, 7.0f, 0.8f);
    g.setColour (juce::Colour (0xFF07080A));
    g.fillRect (left, slotY + 2.0f, right - left, 2.0f);

    // scale ticks around the slot
    for (int i = 0; i <= 10; ++i)
    {
        const float tx = left + capW * 0.5f + (float) i / 10.0f * travel;
        const bool major = (i == 0 || i == 5 || i == 10);
        const float len = major ? 4.5f : 2.5f;
        g.setColour (major ? juce::Colour (0xFF7C8593) : juce::Colour (0xFF3B424D));
        g.drawLine (tx, slotY - 9.0f, tx, slotY - 9.0f + len, 1.0f);
        g.drawLine (tx, slotY + slotH + 4.0f, tx, slotY + slotH + 4.0f + len, 1.0f);
    }

    // cut-threshold markers (where the gate starts opening for the current Cut knob)
    if (sharp > 0.02f)
    {
        const float thresh = openHalfForSharpness (sharp) + rampForSharpness (sharp); // |pos - 0.5|
        if (thresh < 0.5f)
        {
            for (int side = 0; side < 2; ++side)
            {
                const float p = side == 0 ? 0.5f - thresh : 0.5f + thresh;
                const float tx = left + capW * 0.5f + p * travel;
                g.setColour (kLavender.withAlpha (0.85f));
                juce::Path tri;
                tri.addTriangle (tx - 3.0f, slotY - 13.0f, tx + 3.0f, slotY - 13.0f, tx, slotY - 8.0f);
                g.fillPath (tri);
            }
        }
    }

    // ---- silver battle fader cap ----
    {
        const float capX = left + pos * travel;
        const float capY = slotY + slotH * 0.5f - capH * 0.5f;

        g.setColour (juce::Colour (0x66000000));
        g.fillRoundedRectangle (capX + 1.5f, capY + 3.0f, capW, capH, 5.0f);

        juce::ColourGradient silver (juce::Colour (0xFFF9FAFB), capX, capY,
                                     juce::Colour (0xFFB6BCC5), capX, capY + capH, false);
        silver.addColour (0.24f, juce::Colour (0xFFF3F4F6));
        silver.addColour (0.50f, kChromeLight);
        silver.addColour (0.78f, kChromeMid);
        silver.addColour (1.00f, juce::Colour (0xFFDDE1E7));
        g.setGradientFill (silver);
        g.fillRoundedRectangle (capX, capY, capW, capH, 5.0f);

        // grip ribs
        g.setColour (juce::Colour (0xFF6B7280));
        g.fillRect (capX + 3.0f, capY + capH * 0.5f - 2.0f, capW - 6.0f, 4.0f);
        g.setColour (kCobalt);
        g.fillRect (capX + 4.0f, capY + capH * 0.5f - 0.8f, capW - 8.0f, 1.6f);

        for (int i = 0; i < 3; ++i)
        {
            g.setColour (juce::Colour (0xFF8C939C));
            const float topY = capY + 6.0f + (float) i * 2.4f;
            const float botY = capY + capH - 10.8f + (float) i * 2.4f;
            g.drawLine (capX + 7.0f, topY, capX + capW - 7.0f, topY, 0.8f);
            g.drawLine (capX + 7.0f, botY, capX + capW - 7.0f, botY, 0.8f);
        }

        g.setColour (juce::Colour (0xFFE5E7EB));
        g.drawRoundedRectangle (capX + 0.5f, capY + 0.5f, capW - 1.0f, capH - 1.0f, 5.0f, 1.0f);
    }
}

//==============================================================================
// BattleDJAudioProcessorEditor
BattleDJAudioProcessorEditor::BattleDJAudioProcessorEditor (BattleDJAudioProcessor& p)
    : AudioProcessorEditor (&p),
      audioProcessor (p),
      turntable (p),
      startStopButton (p),
      crossfader (p),
      deckASourceSeg (p.apvts, "deckAMode", juce::StringArray { "LIVE PASS", "LOADED TRACK" }, kLavender, kLavender),
      deckBSourceSeg (p.apvts, "deckBSource", juce::StringArray { "AHH FORMANT", "LIVE CAPTURE", "LOADED FILE" }, kLavender, juce::Colour (0xFF9CC7F2)),
      captureButton (p),
      beatMuteButton ("beatMute", "BEAT MUTE", juce::Colour (0xFFF4A9A0)),
      tapeBrakeButton ("tapeBrake", "TAPE BRAKE 240ms", kLavender),
      echoOutButton ("echoOut", "ECHO OUT 1/8", juce::Colour (0xFF9FE3C2)),
      loadAudioButton ("LOAD AUDIO", kLavender, true),
      loadJsonButton ("LOAD JSON", juce::Colour (0xFF9CC7F2), false),
      setCueButton ("SET CUE", kLavender, false)
{
    setLookAndFeel (&lookAndFeel);
    setOpaque (true);

    patternParam   = audioProcessor.apvts.getRawParameterValue ("pattern");
    motorParam     = audioProcessor.apvts.getRawParameterValue ("motorPlay");
    deckAModeParam = audioProcessor.apvts.getRawParameterValue ("deckAMode");
    deckBSourceParam = audioProcessor.apvts.getRawParameterValue ("deckBSource");
    beatMuteParam  = audioProcessor.apvts.getRawParameterValue ("beatMute");
    tapeBrakeParam = audioProcessor.apvts.getRawParameterValue ("tapeBrake");
    echoOutParam   = audioProcessor.apvts.getRawParameterValue ("echoOut");

    addAndMakeVisible (turntable);

    // Deck B motor
    addAndMakeVisible (startStopButton);
    motorAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        audioProcessor.apvts, "motorPlay", startStopButton);

    // Deck A / Deck B source selectors
    addAndMakeVisible (deckASourceSeg);
    addAndMakeVisible (deckBSourceSeg);

    // Capture live buffer
    addAndMakeVisible (captureButton);
    captureAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        audioProcessor.apvts, "captureLive", captureButton);

    // Deck A: BEAT MUTE / TAPE BRAKE ; Deck B: ECHO OUT
    addAndMakeVisible (beatMuteButton);
    beatMuteAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        audioProcessor.apvts, "beatMute", beatMuteButton);

    addAndMakeVisible (tapeBrakeButton);
    tapeBrakeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        audioProcessor.apvts, "tapeBrake", tapeBrakeButton);

    addAndMakeVisible (echoOutButton);
    echoOutAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        audioProcessor.apvts, "echoOut", echoOutButton);

    // File / blueprint / set cue buttons
    addAndMakeVisible (loadAudioButton);
    loadAudioButton.onClick = [this]() { openAudioFileChooser(); };

    addAndMakeVisible (loadJsonButton);
    loadJsonButton.onClick = [this]() { openBlueprintFileChooser(); };

    addAndMakeVisible (setCueButton);
    setCueButton.onClick = [this]()
    {
        const bool armed = ! audioProcessor.setCueArmed.load (std::memory_order_relaxed);
        audioProcessor.setCueArmed.store (armed, std::memory_order_relaxed);
        setCueButton.setToggleState (armed, juce::dontSendNotification);
        audioProcessor.setStatusMessage (armed ? "SET CUE: click a pad (or right-click any pad) to store the Deck B position"
                                               : "Ready · hold C1–C8 (MIDI 36–43) to stab");
        repaint();
    };

    // Scratch pattern performance pads (6 human-groove patterns, no 64th/128th rolls)
    static const char* padNames[BattleDJAudioProcessor::kNumPatterns] =
        { "MANUAL", "BABY", "CHIRP", "TRANSFORM", "1-CLICK FLARE", "ORBIT" };

    for (int i = 0; i < BattleDJAudioProcessor::kNumPatterns; ++i)
    {
        patternPads[(size_t) i] = std::make_unique<PatternPadButton> (i, padNames[i], juce::Colour (kPatternColours[i]));
        auto* pad = patternPads[(size_t) i].get();
        pad->onClick = [this, i]()
        {
            if (auto* param = audioProcessor.apvts.getParameter ("pattern"))
                param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
            for (int k = 0; k < BattleDJAudioProcessor::kNumPatterns; ++k)
                patternPads[(size_t) k]->setToggleState (k == i, juce::dontSendNotification);
        };
        addAndMakeVisible (pad);
    }

    // 8 Hot Cue pads (C1..C8, MIDI notes 36..43)
    for (int i = 0; i < BattleDJAudioProcessor::kNumHotCues; ++i)
    {
        hotCuePads[(size_t) i] = std::make_unique<HotCuePadComponent> (audioProcessor, i, juce::Colour (kHotCueColours[i]));
        addAndMakeVisible (hotCuePads[(size_t) i].get());
    }

    // Factory preset selector (also exposed as native VST3 programs)
    for (int i = 0; i < BattleDJAudioProcessor::kNumPresets; ++i)
        presetBox.addItem (BattleDJAudioProcessor::getPresetName (i), i + 1);
    presetBox.setSelectedItemIndex (audioProcessor.getCurrentProgram(), juce::dontSendNotification);
    presetBox.setColour (juce::ComboBox::textColourId, juce::Colour (0xFFE5E7EB));
    presetBox.onChange = [this]()
    {
        const int idx = presetBox.getSelectedItemIndex();
        if (idx >= 0)
            audioProcessor.setCurrentProgram (idx);
    };
    addAndMakeVisible (presetBox);

    // Crossfader + knobs
    addAndMakeVisible (crossfader);

    auto setupKnob = [this] (juce::Slider& knob, bool isSpeed)
    {
        knob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        knob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        knob.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                  juce::MathConstants<float>::pi * 2.75f, true);
        knob.setMouseDragSensitivity (140);
        knob.setWantsKeyboardFocus (false);
        if (isSpeed)
            knob.getProperties().set ("detents", 4);
        addAndMakeVisible (knob);
    };

    setupKnob (depthKnob, false);
    setupKnob (cutKnob, false);
    setupKnob (crackleKnob, false);
    setupKnob (speedKnob, true);
    setupKnob (hpfKnob, false);
    setupKnob (duckKnob, false);
    setupKnob (echoKnob, false);
    setupKnob (gainKnob, false);

    depthAttachment   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "depthSec", depthKnob);
    cutAttachment     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "cutSharpness", cutKnob);
    crackleAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "vinylCrackle", crackleKnob);
    speedAttachment   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "speedDiv", speedKnob);
    hpfAttachment     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "hpfSweep", hpfKnob);
    duckAttachment    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "duckDepth", duckKnob);
    echoAttachment    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "echoMix", echoKnob);
    gainAttachment    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "outputGainDb", gainKnob);

    if (audioProcessor.getStatusMessage().isEmpty())
        audioProcessor.setStatusMessage ("Ready · hold C1–C8 (MIDI 36–43) to stab · right-click a pad to set");

    setSize (920, 580);
    startTimerHz (60);
}

BattleDJAudioProcessorEditor::~BattleDJAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BattleDJAudioProcessorEditor::openAudioFileChooser()
{
    if (fileChooser != nullptr)
        return;

    juce::Component::SafePointer<BattleDJAudioProcessorEditor> safeThis (this);

    fileChooser = std::make_unique<juce::FileChooser> ("LOAD AUDIO — WAV / AIFF / FLAC / MP3 / OGG",
                                                       juce::File(),
                                                       "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safeThis] (const juce::FileChooser& fc)
        {
            if (safeThis == nullptr)
                return;

            const juce::File f = fc.getResult();
            safeThis->fileChooser.reset();

            if (f.existsAsFile())
            {
                juce::String err;
                if (! safeThis->audioProcessor.loadAudioFile (f, err))
                    safeThis->audioProcessor.setStatusMessage ("LOAD AUDIO failed: " + err);
                safeThis->repaint();
            }
        });
}

void BattleDJAudioProcessorEditor::openBlueprintFileChooser()
{
    if (fileChooser != nullptr)
        return;

    juce::Component::SafePointer<BattleDJAudioProcessorEditor> safeThis (this);

    fileChooser = std::make_unique<juce::FileChooser> ("LOAD JSON — BattleDJ routine blueprint",
                                                       juce::File(),
                                                       "*.json");
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safeThis] (const juce::FileChooser& fc)
        {
            if (safeThis == nullptr)
                return;

            const juce::File f = fc.getResult();
            safeThis->fileChooser.reset();

            if (f.existsAsFile())
            {
                juce::String err;
                if (! safeThis->audioProcessor.importBlueprintFile (f, err))
                    safeThis->audioProcessor.setStatusMessage ("LOAD JSON failed: " + err);
                for (auto& pad : safeThis->hotCuePads)
                    if (pad != nullptr)
                        pad->repaint();
                safeThis->repaint();
            }
        });
}

void BattleDJAudioProcessorEditor::resized()
{
    turntable.setBounds (16, 62, 432, 442);
    startStopButton.setBounds (46, 466, 124, 28);

    presetBox.setBounds (696, 22, 208, 26);

    // ---- file row (LOAD AUDIO / LOAD JSON) ----
    loadAudioButton.setBounds (Layout::rightX, 60, 132, 26);
    loadJsonButton.setBounds (Layout::rightX + 140, 60, 112, 26);

    // ---- knob rows (4 + 4) ----
    juce::Slider* row1[4] = { &depthKnob, &cutKnob, &crackleKnob, &speedKnob };
    for (int i = 0; i < 4; ++i)
        row1[i]->setBounds (juce::roundToInt (Layout::knobCentres[i] - (float) Layout::knobSize * 0.5f),
                            Layout::knobRow1Y, Layout::knobSize, Layout::knobSize);

    juce::Slider* row2[4] = { &hpfKnob, &duckKnob, &echoKnob, &gainKnob };
    for (int i = 0; i < 4; ++i)
        row2[i]->setBounds (juce::roundToInt (Layout::knobCentres[i] - (float) Layout::knobSize * 0.5f),
                            Layout::knobRow2Y, Layout::knobSize, Layout::knobSize);

    // ---- Deck B source row ----
    deckBSourceSeg.setBounds (Layout::rightX, 242, 236, 26);
    captureButton.setBounds (Layout::rightX + 244, 242, 88, 26);
    echoOutButton.setBounds (Layout::rightX + 340, 242, 100, 26);

    // ---- Deck A controls row ----
    deckASourceSeg.setBounds (Layout::rightX, 272, 168, 26);
    beatMuteButton.setBounds (Layout::rightX + 176, 272, 108, 26);
    tapeBrakeButton.setBounds (Layout::rightX + 292, 272, 148, 26);

    // ---- pattern pads (6 in a row) ----
    for (int i = 0; i < BattleDJAudioProcessor::kNumPatterns; ++i)
        patternPads[(size_t) i]->setBounds (Layout::rightX + i * 74, 316, 70, 26);

    // ---- hot cue pads (4 x 2) ----
    for (int i = 0; i < BattleDJAudioProcessor::kNumHotCues; ++i)
    {
        const int col = i % 4;
        const int row = i / 4;
        hotCuePads[(size_t) i]->setBounds (Layout::rightX + col * 112, 360 + row * 30, 104, 28);
    }

    setCueButton.setBounds (Layout::rightX + 384, 345, 56, 14);

    // ---- crossfader ----
    crossfader.setBounds (Layout::rightX, 436, Layout::rightW, 76);
}

void BattleDJAudioProcessorEditor::paint (juce::Graphics& g)
{
    using namespace juce;

    // ---- matte charcoal deck body ----
    {
        ColourGradient bg (kBodyTopColour, 0.0f, 0.0f, kBodyBottomColour, 0.0f, (float) getHeight(), false);
        bg.addColour (0.35f, kBodyColour);
        g.setGradientFill (bg);
        g.fillRect (getLocalBounds());
    }
    g.setColour (juce::Colour (0xFF2A2E35));
    g.drawRect (getLocalBounds(), 1);

    // ---- top bar ----
    {
        // mini lavender vinyl mark
        const float ix = 28.0f, iy = 27.0f;
        g.setColour (kLavender);
        g.fillEllipse (circleRect (ix, iy, 8.0f));
        g.setColour (kGroovePurple);
        g.drawEllipse (circleRect (ix, iy, 5.5f), 0.9f);
        g.setColour (kLabelBlack);
        g.fillEllipse (circleRect (ix, iy, 3.0f));
        g.setColour (juce::Colour (0xFFE5E7EB));
        g.fillEllipse (circleRect (ix, iy, 1.0f));

        g.setColour (kTextPrimary);
        g.setFont (makeFont (18.0f, "Bold"));
        g.drawFittedText ("BATTLE DJ", 44, 8, 200, 22, Justification::centredLeft, 1);

        // version pill
        g.setColour (kLavender.withAlpha (0.18f));
        g.fillRoundedRectangle (152.0f, 13.0f, 34.0f, 14.0f, 7.0f);
        g.setColour (kLavender);
        g.setFont (makeFont (7.6f, "Bold"));
        g.drawFittedText ("V2", 152, 13, 34, 14, Justification::centred, 1);

        g.setColour (kTextMuted);
        g.setFont (makeFont (8.0f, "Bold"));
        g.drawFittedText ("2-DECK BATTLE TURNTABLE  ·  VST3", 44, 30, 360, 12, Justification::centredLeft, 1);

        g.setFont (makeFont (7.0f, "Bold"));
        g.drawFittedText ("PRESET", 697, 10, 120, 10, Justification::centredLeft, 1);
        g.drawFittedText ("6 FACTORY", 804, 10, 100, 10, Justification::centredRight, 1);
    }

    // divider under top bar
    g.setColour (kLineColour);
    g.fillRect (0, 54, getWidth(), 1);
    g.setColour (juce::Colour (0xFF1E2127));
    g.fillRect (0, 55, getWidth(), 1);

    // ---- file row caption / loaded track name ----
    {
        const String loaded = audioProcessor.getLoadedFileName();
        g.setColour (loaded.isNotEmpty() ? kTextMuted : kTextDim);
        g.setFont (makeFont (7.2f, "Bold"));
        const String label = loaded.isNotEmpty()
            ? (loaded + "  ·  " + formatSeconds (audioProcessor.getLoadedDurationSec()))
            : String ("NO FILE LOADED YET");
        g.drawFittedText (label, Layout::rightX + 260, 62, Layout::rightW - 260, 22, Justification::centredRight, 1, 0.7f);
    }

    // ---- section headers ----
    g.setColour (kLavender.withAlpha (0.85f));
    g.setFont (makeFont (7.4f, "Bold"));
    g.drawFittedText ("DECK B · SCRATCH ENGINE", Layout::rightX, 89, 240, 10, Justification::centredLeft, 1);
    g.setColour (juce::Colour (0xFF5F6672));
    g.setFont (makeFont (6.8f, "Regular"));
    g.drawFittedText ("HERMITE 4-PT · FORWARD / REVERSE", Layout::rightX + 200, 89, Layout::rightW - 200, 10, Justification::centredRight, 1);

    g.setColour (kLavender.withAlpha (0.85f));
    g.setFont (makeFont (7.4f, "Bold"));
    g.drawFittedText ("DECK A · GROOVE & MIX", Layout::rightX, 164, 240, 10, Justification::centredLeft, 1);
    g.setColour (juce::Colour (0xFF5F6672));
    g.setFont (makeFont (6.8f, "Regular"));
    g.drawFittedText ("TAPE BRAKE 240 ms · HPF 38 Hz → 3.6 kHz · ECHO 1/8", Layout::rightX + 150, 164, Layout::rightW - 150, 10, Justification::centredRight, 1);

    // ---- knob captions + live value readouts ----
    {
        static const char* captions1[4] = { "DEPTH", "CUT", "CRACKLE", "SPEED" };
        static const char* paramIds1[4] = { "depthSec", "cutSharpness", "vinylCrackle", "speedDiv" };
        static const char* captions2[4] = { "DECK A HPF", "BEAT DUCK", "ECHO 1/8", "MASTER GAIN" };
        static const char* paramIds2[4] = { "hpfSweep", "duckDepth", "echoMix", "outputGainDb" };

        for (int i = 0; i < 4; ++i)
        {
            const int cx = roundToInt (Layout::knobCentres[i]);

            g.setColour (juce::Colour (0xFF9CA3AF));
            g.setFont (makeFont (7.4f, "Bold"));
            g.drawFittedText (captions1[i], cx - 44, Layout::knobRow1Y + Layout::knobSize + 2, 88, 10, Justification::centred, 1, 0.75f);

            String v1;
            if (auto* param = audioProcessor.apvts.getParameter (paramIds1[i]))
                v1 = param->getCurrentValueAsText();
            g.setColour (kLavender);
            g.setFont (makeFont (7.4f, "Regular"));
            g.drawFittedText (v1, cx - 44, Layout::knobRow1Y + Layout::knobSize + 12, 88, 10, Justification::centred, 1, 0.75f);

            g.setColour (juce::Colour (0xFF9CA3AF));
            g.setFont (makeFont (7.4f, "Bold"));
            g.drawFittedText (captions2[i], cx - 44, Layout::knobRow2Y + Layout::knobSize + 2, 88, 10, Justification::centred, 1, 0.75f);

            String v2;
            if (auto* param = audioProcessor.apvts.getParameter (paramIds2[i]))
                v2 = param->getCurrentValueAsText();
            g.setColour (kLavender);
            g.setFont (makeFont (7.4f, "Regular"));
            g.drawFittedText (v2, cx - 44, Layout::knobRow2Y + Layout::knobSize + 12, 88, 10, Justification::centred, 1, 0.75f);
        }
    }

    // ---- pattern pads header ----
    g.setColour (kTextMuted);
    g.setFont (makeFont (7.4f, "Bold"));
    g.drawFittedText ("SCRATCH PATTERN", Layout::rightX, 303, 160, 10, Justification::centredLeft, 1);
    g.setColour (juce::Colour (0xFF5F6672));
    g.setFont (makeFont (6.8f, "Regular"));
    g.drawFittedText ("8TH · TRIPLET · 16TH ONLY — NO ZIPPER ROLLS", Layout::rightX + 130, 303, Layout::rightW - 130, 10, Justification::centredRight, 1);

    // ---- hot cue header ----
    g.setColour (kTextMuted);
    g.setFont (makeFont (7.4f, "Bold"));
    g.drawFittedText ("HOT CUES  ·  MIDI 36–43 = C1–C8", Layout::rightX, 348, 250, 10, Justification::centredLeft, 1);
    g.setColour (juce::Colour (0xFF5F6672));
    g.setFont (makeFont (6.8f, "Regular"));
    g.drawFittedText ("HOLD = STAB  ·  RIGHT-CLICK = SET", Layout::rightX + 200, 348, 180, 10, Justification::centredRight, 1);

    // ---- crossfader header ----
    g.setColour (kTextMuted);
    g.setFont (makeFont (7.4f, "Bold"));
    g.drawFittedText ("BATTLE CROSSFADER  (DECK B CUT)", Layout::rightX, 425, 240, 10, Justification::centredLeft, 1);
    g.setColour (juce::Colour (0xFF5F6672));
    g.setFont (makeFont (6.8f, "Regular"));
    g.drawFittedText ("DRAG TO CUT", Layout::rightX + 280, 425, Layout::rightW - 280, 10, Justification::centredRight, 1);

    // ---- quick start panel ----
    {
        const Rectangle<float> panel ((float) Layout::rightX, 517.0f, (float) Layout::rightW, 55.0f);
        g.setColour (juce::Colour (0xFF14161A));
        g.fillRoundedRectangle (panel, 8.0f);
        g.setColour (kLineColour);
        g.drawRoundedRectangle (panel.reduced (0.5f), 8.0f, 1.0f);

        g.setColour (kTextMuted);
        g.setFont (makeFont (7.2f, "Bold"));
        g.drawFittedText ("QUICK START", Layout::rightX + 12, 521, 140, 10, Justification::centredLeft, 1);

        struct Tip { const char* key; const char* text; };
        static const Tip tips[] =
        {
            { "CUE",  "Hold C1–C8 (or MIDI 36–43) = hot-cue stab · right-click / SET CUE = store" },
            { "LOAD", "LOAD AUDIO + LOAD JSON → BPM & 8 hot cues from your routine blueprint" },
            { "MIX",  "HPF / DUCK / BRAKE on Deck A · 1/8 ECHO-OUT on Deck B" },
        };

        for (int i = 0; i < 3; ++i)
        {
            const float y = 532.0f + (float) i * 12.5f;

            g.setColour (juce::Colour (0xFF232830));
            g.fillRoundedRectangle ((float) Layout::rightX + 12.0f, y, 40.0f, 11.0f, 3.0f);
            g.setColour (kLavender);
            g.setFont (makeFont (6.0f, "Bold"));
            g.drawFittedText (tips[i].key, Layout::rightX + 12, (int) y, 40, 11, Justification::centred, 1);

            g.setColour (juce::Colour (0xFFB4BBC6));
            g.setFont (makeFont (7.0f, "Regular"));
            g.drawFittedText (tips[i].text, Layout::rightX + 58, (int) y - 1, Layout::rightW - 68, 13, Justification::centredLeft, 1, 0.78f);
        }
    }

    // ---- blueprint / loaded track status panel (left bottom) ----
    {
        const Rectangle<float> panel (16.0f, 510.0f, 432.0f, 62.0f);
        g.setColour (juce::Colour (0xFF14161A));
        g.fillRoundedRectangle (panel, 8.0f);
        g.setColour (kLineColour);
        g.drawRoundedRectangle (panel.reduced (0.5f), 8.0f, 1.0f);

        g.setColour (kTextMuted);
        g.setFont (makeFont (7.2f, "Bold"));
        g.drawFittedText ("BLUEPRINT  /  LOADED TRACK", 28, 514, 220, 10, Justification::centredLeft, 1);
        g.setColour (juce::Colour (0xFF5F6672));
        g.setFont (makeFont (6.6f, "Regular"));
        g.drawFittedText ("2-DECK EDITION  ·  VST3 v2.0.0", 240, 514, 192, 10, Justification::centredRight, 1);

        // line 1: loaded track
        const String loaded = audioProcessor.getLoadedFileName();
        g.setColour (loaded.isNotEmpty() ? juce::Colour (0xFFD5DAE1) : kTextDim);
        g.setFont (makeFont (7.6f, "Bold"));
        const String line1 = loaded.isNotEmpty()
            ? ("TRACK  " + loaded + "   ·   " + formatSeconds (audioProcessor.getLoadedDurationSec()) + "   ·   Deck A + B")
            : String ("TRACK  (none)   ·   LOAD AUDIO: WAV / AIFF / FLAC / MP3 / OGG");
        g.drawFittedText (line1, 28, 526, 408, 11, Justification::centredLeft, 1, 0.72f);

        // line 2: blueprint + BPM
        const String bp = audioProcessor.getBlueprintLabel();
        int cueCount = 0;
        for (int i = 0; i < BattleDJAudioProcessor::kNumHotCues; ++i)
            if (audioProcessor.isHotCueSet (i))
                ++cueCount;

        const String bpmText = String (audioProcessor.currentBpm.load (std::memory_order_relaxed), 1) + " BPM";
        g.setColour (bp.isNotEmpty() ? juce::Colour (0xFFD5DAE1) : kTextDim);
        g.setFont (makeFont (7.6f, "Bold"));
        const String line2 = bp.isNotEmpty()
            ? ("BLUEPRINT  " + bp + "   ·   " + String (cueCount) + "/8 CUES   ·   " + bpmText)
            : String ("BLUEPRINT  (none)   ·   LOAD JSON: bpm + 8 hot cues   ·   ") + bpmText;
        g.drawFittedText (line2, 28, 539, 408, 11, Justification::centredLeft, 1, 0.72f);

        // line 3: status message
        g.setColour (kLavender.withAlpha (0.92f));
        g.setFont (makeFont (7.3f, "Regular"));
        g.drawFittedText (audioProcessor.getStatusMessage(), 28, 553, 408, 13, Justification::centredLeft, 1, 0.72f);
    }
}

void BattleDJAudioProcessorEditor::timerCallback()
{
    // push manually accumulated vinyl revolutions to the audio thread (60 Hz)
    turntable.flushManualRevolutions();

    turntable.repaint();
    crossfader.repaint();

    // keep the pattern pads in sync with the APVTS parameter (presets, host automation, ...)
    const int pattern = patternParam != nullptr
                            ? juce::jlimit (0, BattleDJAudioProcessor::kNumPatterns - 1,
                                            (int) std::lround (patternParam->load()))
                            : 0;
    if (pattern != lastPatternIndex)
    {
        lastPatternIndex = pattern;
        for (int i = 0; i < BattleDJAudioProcessor::kNumPatterns; ++i)
        {
            patternPads[(size_t) i]->setToggleState (i == pattern, juce::dontSendNotification);
            patternPads[(size_t) i]->repaint();
        }
    }

    // keep the preset ComboBox in sync with native program changes from the host
    const int preset = audioProcessor.getCurrentProgram();
    if (preset != lastPresetIndex)
    {
        lastPresetIndex = preset;
        if (presetBox.getSelectedItemIndex() != preset)
            presetBox.setSelectedItemIndex (preset, juce::dontSendNotification);
    }

    // source segment selectors follow the APVTS parameters
    const int am = deckAModeParam != nullptr ? (int) std::lround (deckAModeParam->load()) : 0;
    if (am != lastDeckAMode)
    {
        lastDeckAMode = am;
        deckASourceSeg.refresh();
    }

    const int bs = deckBSourceParam != nullptr ? (int) std::lround (deckBSourceParam->load()) : 0;
    if (bs != lastDeckBSource)
    {
        lastDeckBSource = bs;
        deckBSourceSeg.refresh();
    }

    // capture button repaints only while the live buffer is filling
    const bool capturing = audioProcessor.capturing.load (std::memory_order_relaxed);
    const float progress = audioProcessor.captureProgress.load (std::memory_order_relaxed);
    if (capturing != lastCapturing || std::abs (progress - lastCaptureProgress) > 0.004f)
    {
        lastCapturing = capturing;
        lastCaptureProgress = progress;
        captureButton.repaint();
    }

    // motor button (LED fades with the motor brake inertia)
    const bool motorOn = motorParam != nullptr && motorParam->load() >= 0.5f;
    const float motorSpd = audioProcessor.motorSpeed.load (std::memory_order_relaxed);
    if (motorOn != lastMotorOn || std::abs (motorSpd - lastMotorSpeed) > 0.01f)
    {
        lastMotorOn = motorOn;
        lastMotorSpeed = motorSpd;
        startStopButton.repaint();
    }

    // hot cue pads: repaint when a MIDI note / blueprint jump changes the active or anchored cue
    const int activeCue = audioProcessor.activeHotCue.load (std::memory_order_relaxed);
    const int anchorCue = audioProcessor.anchorCueIndex.load (std::memory_order_relaxed);
    if (activeCue != lastActiveCue || anchorCue != lastAnchorCue)
    {
        lastActiveCue = activeCue;
        lastAnchorCue = anchorCue;
        for (auto& pad : hotCuePads)
            pad->repaint();
    }

    // SET CUE armed state (a pad click can disarm it)
    const bool armed = audioProcessor.setCueArmed.load (std::memory_order_relaxed);
    if (armed != lastSetArmed)
    {
        lastSetArmed = armed;
        setCueButton.setToggleState (armed, juce::dontSendNotification);
        for (auto& pad : hotCuePads)
            pad->repaint();
    }

    // library / status changes (file load, JSON import, cue set, host state restore)
    const int ver = audioProcessor.libraryVersion.load (std::memory_order_relaxed);
    if (ver != lastLibraryVersion)
    {
        lastLibraryVersion = ver;
        for (auto& pad : hotCuePads)
            pad->repaint();
        repaint();
    }

    // slow full repaint for the knob value readouts (~10 Hz)
    if (++slowRepaintCounter >= 6)
    {
        slowRepaintCounter = 0;
        repaint();
    }
}
