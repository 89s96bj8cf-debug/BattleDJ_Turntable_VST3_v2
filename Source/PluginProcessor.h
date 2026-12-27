#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

//==============================================================================
/**
    Blueprint JSON data (parsed from a routine JSON such as Zombie_BattleDJ_Routine.json).
    Pure POD data — exposed so the parser can be unit tested without an editor.
*/
struct BattleDJHotCueBlueprint
{
    bool         valid   = false;
    double       timeSec = 0.0;
    juce::String name;
};

struct BattleDJBlueprint
{
    bool                 ok          = false;
    juce::String         error;
    bool                 hasBpm      = false;
    double               bpm         = 0.0;
    bool                 hasDrop     = false;
    double               dropSec     = 0.0;
    BattleDJHotCueBlueprint cues[8];
    int                  numCuesValid = 0;
};

//==============================================================================
/** A decoded + resampled audio file shared by Deck A and Deck B. */
struct BattleDJLoadedAudio
{
    std::vector<float> L, R;
    std::int64_t len = 0;
    double durationSec = 0.0;
    double sampleRate = 44100.0;   // rate the samples in L / R are authored for
};

//==============================================================================
/**
    BattleDJ Turntable v2 — true 2-Deck battle turntable scratch processor.

    Signal flow (real-time, no heap allocations inside processBlock):

      Deck A (Groove / Main)
        live input pass-through  OR  loaded audio file playback
          -> tape brake (240 ms slowdown, live path reads back a rolling ring buffer)
          -> resonant high-pass filter sweep (38 Hz .. 3.6 kHz, Q 1.05)
          -> beat mute / duck (host-BPM-synced "&" 16th, depth 0..100 %)
      Deck B (Scratch)
        source: built-in "Ahh~" formant | live capture buffer (2.5 s) | loaded audio file
          -> 4-point Hermite (Catmull-Rom) forward/reverse scratch engine
             (Manual / Baby / Chirp / Transform / 1-Click Flare / Orbit — 8th, triplet, 16th only)
          -> 8 Hot Cues (C1..C8, MIDI notes 36..43): jump anchor + hold-to-stab playback
          -> vinyl crackle / wear
          -> battle crossfader gate (click-free 1.2 ms ramp)
          -> 1/8-note feedback echo-out (host-BPM synced)
      Sum -> master output gain
*/
class BattleDJAudioProcessor final : public juce::AudioProcessor
{
public:
    //==========================================================================
    static constexpr int    kNumPatterns       = 6;     // Manual, Baby, Chirp, Transform, 1-Click Flare, Orbit
    static constexpr int    kNumPresets        = 6;     // built-in factory presets / VST3 programs
    static constexpr int    kNumSpeedDivs      = 4;     // 1/4, 1/8, 1/16, 1/8T
    static constexpr int    kNumHotCues        = 8;     // C1..C8
    static constexpr int    kFirstMidiCueNote  = 36;    // C1 = MIDI note 36 .. G1 = 43
    static constexpr double kMaxBufferSeconds  = 2.5;   // live capture buffer length (seconds)
    static constexpr double kMaxLoadedSeconds  = 600.0; // maximum loaded audio file length (seconds)
    static constexpr double kRingSeconds       = 6.0;   // Deck A live ring buffer (tape brake)
    static constexpr double kEchoMaxSeconds    = 3.0;   // max echo delay line (1/8 note @ 40 BPM = 0.75 s)
    static constexpr double kSecondsPerRev     = 1.8;   // one platter revolution (33 1/3 RPM)
    static constexpr double kTapeBrakeSeconds  = 0.240; // spec: smooth 240 ms tape brake
    static constexpr double kHpfMinHz          = 38.0;
    static constexpr double kHpfMaxHz          = 3600.0;
    static constexpr double kHpfQ              = 1.05;

    //==========================================================================
    BattleDJAudioProcessor();
    ~BattleDJAudioProcessor() override;

    //==========================================================================
    // AudioProcessor overrides
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "BattleDJ Turntable v2"; }

    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    //==========================================================================
    // Built-in factory presets, exposed as native VST3 programs
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    /** Returns the fixed factory preset name for an index (0 .. kNumPresets-1). */
    static const char* getPresetName (int index) noexcept;

    //==========================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    // Parameters (APVTS)
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    //==========================================================================
    // File loading (message thread only)
    /** Loads a WAV / AIFF / FLAC / MP3 / OGG file into both decks' shared "Loaded File" slot. */
    bool loadAudioFile (const juce::File& file, juce::String& errorOut);

    /** Parses a routine blueprint JSON and applies BPM + all 8 hot cue names / timestamps. */
    bool importBlueprintFile (const juce::File& file, juce::String& errorOut);

    /** Safe lightweight JSON blueprint parser (juce::JSON::parse based). */
    static BattleDJBlueprint parseBlueprintJson (const juce::String& jsonText);

    //==========================================================================
    // Hot cue helpers (message thread)
    void setHotCueFromDeckBPosition (int index);
    void clearHotCue (int index);
    juce::String getHotCueName (int index) const;
    bool   isHotCueSet (int index) const;
    double getHotCueSec (int index) const;

    juce::String getLoadedFileName() const    { return loadedName; }
    double       getLoadedDurationSec() const { return loadedDurationSec; }
    juce::String getBlueprintLabel() const    { return blueprintLabel; }
    juce::String getStatusMessage() const     { return statusMessage; }
    void         setStatusMessage (const juce::String& text) { statusMessage = text; }

    //==========================================================================
    // Shared UI <-> audio thread state (all lock-free atomics)
    // --- written by the editor, read by the audio thread ---
    std::atomic<float>    manualScratchDelta  { 0.0f };   // revolutions accumulated over the last 1/60 s UI frame
    std::atomic<bool>     manualFaderOverride { false };  // true while the crossfader cap is being dragged
    std::atomic<bool>     manualPlatterHeld   { false };  // true while the vinyl is being held with the mouse
    std::atomic<uint32_t> uiHoldMask          { 0 };      // bit i = hot cue pad i held with the mouse
    std::atomic<bool>     setCueArmed         { false };  // "SET" mode: next pad click stores the current Deck B position

    // --- written by the audio thread, read by the editor ---
    std::atomic<float> platterAngle   { 0.0f };        // platter rotation, radians [0, 2*pi)
    std::atomic<float> faderPos       { 0.5f };        // crossfader cap position [0, 1] (0.5 = centre/open)
    std::atomic<float> activeCutLed   { 0.0f };        // 1.0 while the crossfader is cutting Deck B (gate closed)
    std::atomic<float> groovePos      { 0.0f };        // 0..1 position inside the Deck B source (drives the tonearm)
    std::atomic<float> motorSpeed     { 1.0f };        // 0..1 Deck B motor speed with start/brake inertia
    std::atomic<float> captureProgress{ 0.0f };        // 0..1 live-capture buffer fill
    std::atomic<bool>  capturing      { false };       // true while the live buffer is recording input
    std::atomic<int>   activeHotCue   { -1 };          // hot cue currently held / stabbing (-1 = none)
    std::atomic<int>   anchorCueIndex { -1 };          // hot cue the Deck B scratch anchor sits on (-1 = none)
    std::atomic<float> currentBpm     { 140.0f };      // active tempo (host BPM or manual BPM)
    std::atomic<float> hpfCutoffHz    { 38.0f };       // Deck A HPF cutoff actually applied
    std::atomic<float> deckBPositionSec { 0.0f };      // current Deck B source position in seconds
    std::atomic<float> deckAPositionSec { 0.0f };      // current Deck A loaded-track position in seconds
    std::atomic<int>   libraryVersion { 0 };           // bumped on every file / JSON / hot cue edit (UI refresh)

private:
    using LoadedAudio = BattleDJLoadedAudio;

    // RBJ 2nd-order high-pass biquad (coefficients can be updated without clearing state).
    struct HighPassBiquad
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;

        void setCoefficients (double freqHz, double q, double sampleRate) noexcept;
        void reset() noexcept { z1 = 0.0; z2 = 0.0; }
        double process (double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    //==========================================================================
    // Cached raw parameter pointers (owned by the APVTS; valid for processor lifetime)
    std::atomic<float>* pDeckAMode     = nullptr;
    std::atomic<float>* pDeckAHpf      = nullptr;
    std::atomic<float>* pBeatMute      = nullptr;
    std::atomic<float>* pDuckDepth     = nullptr;
    std::atomic<float>* pTapeBrake     = nullptr;
    std::atomic<float>* pDeckBSource   = nullptr;
    std::atomic<float>* pPattern       = nullptr;
    std::atomic<float>* pSpeedDiv      = nullptr;
    std::atomic<float>* pDepthSec      = nullptr;
    std::atomic<float>* pCutSharpness  = nullptr;
    std::atomic<float>* pVinylCrackle  = nullptr;
    std::atomic<float>* pMotorPlay     = nullptr;
    std::atomic<float>* pCaptureLive   = nullptr;
    std::atomic<float>* pEchoOut       = nullptr;
    std::atomic<float>* pEchoMix       = nullptr;
    std::atomic<float>* pOutputGainDb  = nullptr;
    std::atomic<float>* pManualBpm     = nullptr;
    std::atomic<float>* pSyncToHost    = nullptr;

    std::atomic<int> currentProgram { 0 };

    //==========================================================================
    // Buffers (allocated in prepareToPlay only — never touched for allocation in processBlock)
    double sr = 44100.0;
    int    bufferLen = 0;              // kMaxBufferSeconds in samples
    double samplesPerRev = kSecondsPerRev * 44100.0;

    std::vector<float> ahhL, ahhR;     // rendered "Ahh~" vocal formant loop (2.5 s)
    std::vector<float> liveL, liveR;   // captured live input (one-shot, up to 2.5 s)
    int  ahhLen = 0;
    int  liveFilled = 0;
    int  liveWritePos = 0;
    bool capturePrev = false;
    double renderedAtSampleRate = 0.0;

    // Deck A live ring buffer (tape brake reads back from here)
    std::vector<float> ringL, ringR;
    int ringLen = 0;
    int ringWrite = 0;

    // Echo-out delay lines (Deck B, 1/8 note)
    std::vector<float> echoL, echoR;
    int echoLen = 0;
    int echoWrite = 0;

    //==========================================================================
    // Loaded track shared between the message thread and the audio thread
    juce::SpinLock loadedLock;
    std::shared_ptr<LoadedAudio> loadedTrack;                             // published (guarded by loadedLock)
    std::vector<std::shared_ptr<LoadedAudio>> loadedHistory;              // keeps old buffers alive (no free on audio thread)
    std::shared_ptr<LoadedAudio> audioLoaded;                             // audio-thread local reference

    // Message-thread metadata (also read by the editor on the message thread)
    juce::String loadedName, loadedPath, blueprintLabel, statusMessage;
    double loadedDurationSec = 0.0;

    // Hot cues: seconds relative to the Deck B source start (negative = unset)
    std::atomic<double> hotCueSec[kNumHotCues];
    juce::String        hotCueName[kNumHotCues];
    std::atomic<int>    pendingCueJump { -1 };

    //==========================================================================
    // Deck B scratch state (audio thread only)
    const float* lastBSrcPtr = nullptr;
    int   lastBSrcMode = -1;
    int   lastBSrcLen = -1;
    const float* lastALoadedPtr = nullptr;

    double playhead = 0.0;
    double anchor = 0.0;
    double patternBeat = 0.0;
    double manualOffset = 0.0;
    double manualVelocity = 0.0;
    double manualActivity = 0.0;
    double motorSpeedSmoothed = 1.0;
    double patternWeight = 1.0;
    double blockBpmSmoothed = 140.0;

    // Hot cue hold / stab state
    bool   cueHeld = false;
    int    cueHeldIndex = -1;
    double cuePos = 0.0;
    uint32_t holdMask = 0;
    uint32_t prevUiMask = 0;

    // Deck A state (audio thread only)
    int    prevAMode = -1;
    double aPlayhead = 0.0;
    double aSpeed = 1.0;
    double brakeElapsed = 0.0;
    bool   brakePrev = false;
    bool   liveBrakeActive = false;
    double brakeReadPos = 0.0;
    float  brakeMixSm = 0.0f;
    double internalBeat = 0.0;
    float  duckSm = 0.0f;
    double hpfCutSm = kHpfMinHz;
    double hpfLastApplied = -1.0;
    HighPassBiquad hpfL, hpfR;

    // Echo smoothing
    double echoDelaySm = 0.0;
    float  echoWetSm = 0.0f;

    // DC blockers (Deck B scratch)
    float bDcX1L = 0.0f, bDcY1L = 0.0f, bDcX1R = 0.0f, bDcY1R = 0.0f;

    // Smoothed controls (audio thread)
    float faderPosSmoothed = 0.5f;
    float gateSmoothed = 1.0f;
    float gainSmoothed = 1.0f;

    // Crackle / wear generator state
    std::uint32_t rngState = 0x9E3779B9u;
    float popEnv = 0.0f;
    float popSign = 1.0f;
    float popDecay = 0.999f;

    // Smoothing coefficients (recomputed in prepareToPlay for the active sample rate)
    float  faderCoeff = 0.01f;         // 10 ms cap smoothing
    float  gateCoeff = 0.05f;          // 1.2 ms click-free crossfader ramp
    float  gainCoeff = 0.01f;          // 15 ms gain smoothing
    float  manualVelCoeff = 0.05f;     // 12 ms manual velocity smoothing
    double offsetDecay = 0.999;        // 40 ms return to the pattern path
    double patternWeightCoeff = 0.01;  // 15 ms pattern grab / release glide
    double motorAccelCoeff = 0.0001;   // 180 ms motor spin-up
    double motorBrakeCoeff = 0.0001;   // 300 ms brake (tape-stop) inertia
    float  duckCoeff = 0.02f;          // 1.2 ms beat-mute ramp
    double aSpeedReturnCoeff = 0.0001; // 120 ms return after a tape brake
    float  brakeMixCoeff = 0.004f;     // 6 ms live <-> brake-buffer crossfade
    float  echoWetCoeff = 0.003f;      // 10 ms echo wet smoothing
    double dcR = 0.9985;               // ~12 Hz one-pole DC blocker

    //==========================================================================
    // Helpers
    float  nextNoise() noexcept;
    static float hermite (const float* buf, int len, double pos) noexcept;
    static float easeInOut (float x) noexcept;
    static float shapeForPattern (int pattern, double phase) noexcept;
    static float faderForPattern (int pattern, double phase) noexcept;
    static float gateFromFader (float pos, float sharpness) noexcept;
    static double hpfCutoffForAmount (double amount) noexcept;

    void renderAhhFormantLoop();
    void applyPreset (int index);
    void setParamPlain (const char* paramID, float plainValue);
    void resetDeckBTransport (bool toFirstCue) noexcept;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BattleDJAudioProcessor)
};
