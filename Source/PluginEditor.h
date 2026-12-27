#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include <array>
#include <atomic>
#include <memory>
#include <vector>

#include "PluginProcessor.h"

//==============================================================================
/** Shared minimal pro-audio look: rotary knobs, preset combo box and popup menu. */
class BattleDJLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    BattleDJLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
    juce::Font getPopupMenuFont() override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area,
                            bool isSeparator, bool isActive, bool isHighlighted, bool isTicked, bool hasSubMenu,
                            const juce::String& text, const juce::String& shortcutKeyText,
                            const juce::Drawable* icon, const juce::Colour* textColourToUse) override;
};

//==============================================================================
/**
    SL-1200 inspired turntable deck (Deck B — Scratch):
      - brushed chrome platter bezel + rotating strobe-dot ring
      - pastel lavender control vinyl with concentric grooves, sheen and rotating cue-tape strip
      - matte black centre label (BATTLE DJ v2 / 45 RPM) + chrome spindle
      - pivoted S-shaped tonearm with counterweight & headshell tracking the groove position
      - classic red strobe / power LED near the platter edge
    The vinyl can be grabbed and dragged directly to scratch (real velocity, forward + reverse).
*/
class TurntableComponent final : public juce::Component
{
public:
    explicit TurntableComponent (BattleDJAudioProcessor&);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

    /** Pushes accumulated drag revolutions into the processor (called by the editor timer at 60 Hz). */
    void flushManualRevolutions();

private:
    static constexpr float kCentreX      = 172.0f;
    static constexpr float kCentreY      = 232.0f;
    static constexpr float kBezelRadius  = 146.0f;
    static constexpr float kStrobeRadius = 137.0f;
    static constexpr float kVinylRadius  = 127.0f;
    static constexpr float kLabelRadius  = 43.0f;
    static constexpr float kPivotX       = 386.0f;
    static constexpr float kPivotY       = 100.0f;
    static constexpr float kLedX         = 296.0f;
    static constexpr float kLedY         = 356.0f;

    BattleDJAudioProcessor& processor;
    std::atomic<float>* motorParam = nullptr;
    bool dragging = false;
    float lastAngle = 0.0f;
    double pendingRevs = 0.0;
    float carryRevs = 0.0f;   // hand-over that the audio thread had not consumed yet

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TurntableComponent)
};

//==============================================================================
/** Clickable START / STOP motor switch with blue LED indicator (attached to motorPlay). */
class StartStopButton final : public juce::Button
{
public:
    explicit StartStopButton (BattleDJAudioProcessor&);

    void paintButton (juce::Graphics&, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

private:
    BattleDJAudioProcessor& processor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StartStopButton)
};

//==============================================================================
/** Segmented selector bound directly to an APVTS choice parameter (Deck A / Deck B source). */
class ChoiceSegComponent final : public juce::Component
{
public:
    ChoiceSegComponent (juce::AudioProcessorValueTreeState& state,
                        const juce::String& parameterID,
                        const juce::StringArray& segmentLabels,
                        juce::Colour accentColour,
                        juce::Colour accentColourAlt);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    int getSelectedIndex() const;
    void refresh() { repaint(); }

private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::String paramId;
    std::atomic<float>* param = nullptr;
    juce::StringArray labels;
    juce::Colour accent;
    juce::Colour accentAlt;
    int hoverSegment = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChoiceSegComponent)
};

//==============================================================================
/** CAPTURE LIVE button with red record LED and buffer-fill progress line (attached to captureLive). */
class CaptureButton final : public juce::Button
{
public:
    explicit CaptureButton (BattleDJAudioProcessor&);

    void paintButton (juce::Graphics&, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

private:
    BattleDJAudioProcessor& processor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CaptureButton)
};

//==============================================================================
/** LED toggle chip bound to a boolean APVTS parameter (BEAT MUTE / TAPE BRAKE / ECHO OUT). */
class ParamToggleButton final : public juce::Button
{
public:
    ParamToggleButton (const juce::String& buttonName, const juce::String& buttonLabel, juce::Colour accentColour);

    void paintButton (juce::Graphics&, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

private:
    juce::String label;
    juce::Colour accent;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParamToggleButton)
};

//==============================================================================
/** Flat tool chip button (LOAD AUDIO / LOAD JSON / SET CUE). */
class ChipButton final : public juce::Button
{
public:
    ChipButton (const juce::String& buttonLabel, juce::Colour accentColour, bool primaryStyle = false);

    void paintButton (juce::Graphics&, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

private:
    juce::String label;
    juce::Colour accent;
    bool primary;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChipButton)
};

//==============================================================================
/** DJ-mixer performance pad: dark tactile button with a soft pastel glow when it is the active pattern. */
class PatternPadButton final : public juce::Button
{
public:
    PatternPadButton (int padIndex, const juce::String& padName, juce::Colour padAccent);

    void paintButton (juce::Graphics&, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    int getPadIndex() const noexcept { return index; }

private:
    int index;
    juce::String label;
    juce::Colour accent;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatternPadButton)
};

//==============================================================================
/** 8 Hot Cue pads C1..C8 (MIDI notes 36..43): click/hold = jump & stab, right-click or SET = store. */
class HotCuePadComponent final : public juce::Component
{
public:
    HotCuePadComponent (BattleDJAudioProcessor&, int padIndex, juce::Colour padAccent);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    int getPadIndex() const noexcept { return index; }

private:
    BattleDJAudioProcessor& processor;
    int index;
    juce::Colour accent;
    bool hover = false;
    bool mouseHeld = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HotCuePadComponent)
};

//==============================================================================
/** Horizontal battle crossfader: recessed slot, silver cap, cut-threshold ticks and blue cut LEDs. */
class CrossfaderComponent final : public juce::Component
{
public:
    explicit CrossfaderComponent (BattleDJAudioProcessor&);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void updateFromMousePosition (float x);

    BattleDJAudioProcessor& processor;
    std::atomic<float>* sharpnessParam = nullptr;
    bool dragging = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CrossfaderComponent)
};

//==============================================================================
/** 920 x 580 2-Deck SL-1200 style editor. */
class BattleDJAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                           private juce::Timer
{
public:
    explicit BattleDJAudioProcessorEditor (BattleDJAudioProcessor&);
    ~BattleDJAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void openAudioFileChooser();
    void openBlueprintFileChooser();

    BattleDJAudioProcessor& audioProcessor;
    BattleDJLookAndFeel lookAndFeel;

    TurntableComponent  turntable;
    StartStopButton     startStopButton;
    CrossfaderComponent crossfader;

    ChoiceSegComponent  deckASourceSeg;
    ChoiceSegComponent  deckBSourceSeg;
    CaptureButton       captureButton;
    ParamToggleButton   beatMuteButton;
    ParamToggleButton   tapeBrakeButton;
    ParamToggleButton   echoOutButton;
    ChipButton          loadAudioButton;
    ChipButton          loadJsonButton;
    ChipButton          setCueButton;

    std::array<std::unique_ptr<PatternPadButton>, BattleDJAudioProcessor::kNumPatterns> patternPads;
    std::array<std::unique_ptr<HotCuePadComponent>, BattleDJAudioProcessor::kNumHotCues> hotCuePads;

    juce::ComboBox presetBox;

    juce::Slider depthKnob, cutKnob, crackleKnob, speedKnob;
    juce::Slider hpfKnob, duckKnob, echoKnob, gainKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> depthAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> cutAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> crackleAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> speedAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> hpfAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> duckAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> echoAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> gainAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> motorAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> captureAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> beatMuteAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> tapeBrakeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> echoOutAttachment;

    std::unique_ptr<juce::FileChooser> fileChooser;

    std::atomic<float>* patternParam = nullptr;
    std::atomic<float>* motorParam = nullptr;
    std::atomic<float>* deckAModeParam = nullptr;
    std::atomic<float>* deckBSourceParam = nullptr;
    std::atomic<float>* beatMuteParam = nullptr;
    std::atomic<float>* tapeBrakeParam = nullptr;
    std::atomic<float>* echoOutParam = nullptr;

    int   lastPatternIndex = -1;
    int   lastPresetIndex = -1;
    int   lastActiveCue = -2;
    int   lastAnchorCue = -2;
    int   lastLibraryVersion = -1;
    int   lastDeckAMode = -1;
    int   lastDeckBSource = -1;
    bool  lastCapturing = false;
    float lastCaptureProgress = -1.0f;
    bool  lastMotorOn = true;
    float lastMotorSpeed = -1.0f;
    bool  lastSetArmed = false;
    int   slowRepaintCounter = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BattleDJAudioProcessorEditor)
};
