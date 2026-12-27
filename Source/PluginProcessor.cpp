#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>

//==============================================================================
namespace
{
    // Factory presets. Order matches getNumPrograms() / the preset ComboBox.
    // pattern: 0 Manual, 1 Baby, 2 Chirp, 3 Transform, 4 1-Click Flare, 5 Orbit
    // speedDiv: 0 = 1/4, 1 = 1/8, 2 = 1/16, 3 = 1/8T
    struct PresetSpec
    {
        const char* name;
        int   pattern;
        int   speedDiv;
        float depthSec;
        float cutSharpness;
        float crackle;
        bool  motorPlay;
        float hpfSweep;     // 0 = 38 Hz (open) .. 1 = 3.6 kHz
        bool  beatMute;
        float duckDepth;
        bool  tapeBrake;
        bool  echoOut;
        float echoMix;
    };

    const PresetSpec kPresets[] =
    {
        { "Zombie Groove Tease",     1, 1, 0.35f, 0.70f, 0.15f, true,  0.00f, true,  0.58f, false, true,  0.30f },
        { "Back-Half Scratch Break", 5, 3, 0.28f, 0.85f, 0.05f, true,  0.35f, false, 0.58f, false, true,  0.45f },
        { "90s Boom Bap Chirp",      2, 1, 0.28f, 0.85f, 0.38f, true,  0.00f, false, 0.58f, false, false, 0.35f },
        { "Clean 1-Click Flare",     4, 1, 0.22f, 0.96f, 0.00f, true,  0.00f, false, 0.58f, false, false, 0.30f },
        { "Tape Stop Echo-Out",      0, 1, 0.55f, 0.15f, 0.15f, false, 0.00f, false, 0.58f, true,  true,  0.45f },
        { "Clean Manual Scratch",    0, 1, 0.30f, 0.95f, 0.00f, true,  0.00f, false, 0.58f, false, false, 0.30f },
    };

    constexpr int kPresetCount = (int) (sizeof (kPresets) / sizeof (kPresets[0]));
    static_assert (kPresetCount == BattleDJAudioProcessor::kNumPresets, "Preset table size mismatch");

    // RBJ band-pass biquad (transposed direct form II, double precision for the render pass).
    struct BandPassBiquad
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;

        void set (double freqHz, double q, double sampleRate) noexcept
        {
            const double w0 = 2.0 * juce::MathConstants<double>::pi * freqHz / sampleRate;
            const double alpha = std::sin (w0) / (2.0 * q);
            const double a0 = 1.0 + alpha;
            b0 = alpha / a0;
            b1 = 0.0;
            b2 = -alpha / a0;
            a1 = (-2.0 * std::cos (w0)) / a0;
            a2 = (1.0 - alpha) / a0;
            z1 = z2 = 0.0;
        }

        double process (double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    // Tries to read a numeric value from a juce::var (number, or numeric string).
    bool readNumber (const juce::var& v, double& out) noexcept
    {
        if (v.isDouble() || v.isInt() || v.isInt64())
        {
            out = (double) v;
            return true;
        }

        if (v.isString())
        {
            const juce::String s = v.toString().trim();
            if (s.isNotEmpty() && s.containsOnly ("0123456789.-+eE"))
            {
                out = s.getDoubleValue();
                return true;
            }
        }

        return false;
    }
}

//==============================================================================
// Parameters
juce::AudioProcessorValueTreeState::ParameterLayout BattleDJAudioProcessor::createParameterLayout()
{
    using namespace juce;

    const StringArray deckAModeChoices { "Live Pass", "Loaded Track" };
    const StringArray deckBSourceChoices { "Ahh Formant", "Live Capture", "Loaded File" };
    const StringArray patternChoices { "Manual", "Baby", "Chirp", "Transform", "1-Click Flare", "Orbit" };
    const StringArray speedChoices   { "1/4", "1/8", "1/16", "1/8T" };

    std::vector<std::unique_ptr<RangedAudioParameter>> params;
    params.reserve (18);

    // ---- Deck A (Groove / Main) ----
    params.push_back (std::make_unique<AudioParameterChoice> (
        ParameterID { "deckAMode", 1 }, "Deck A Source", deckAModeChoices, 0));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "hpfSweep", 1 }, "Deck A HPF Sweep",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f,
        AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int)
            {
                const int hz = (int) std::lround (hpfCutoffForAmount ((double) v));
                return hz >= 1000 ? String (hz / 1000.0, 2) + " kHz" : String (hz) + " Hz";
            })));

    params.push_back (std::make_unique<AudioParameterBool> (
        ParameterID { "beatMute", 1 }, "Deck A Beat Mute", false));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "duckDepth", 1 }, "Deck A Duck Depth",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.58f,
        AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));

    params.push_back (std::make_unique<AudioParameterBool> (
        ParameterID { "tapeBrake", 1 }, "Deck A Tape Brake (240 ms)", false));

    // ---- Deck B (Scratch) ----
    params.push_back (std::make_unique<AudioParameterChoice> (
        ParameterID { "deckBSource", 1 }, "Deck B Source", deckBSourceChoices, 0));

    params.push_back (std::make_unique<AudioParameterChoice> (
        ParameterID { "pattern", 1 }, "Scratch Pattern", patternChoices, 1));

    params.push_back (std::make_unique<AudioParameterChoice> (
        ParameterID { "speedDiv", 1 }, "Speed Division", speedChoices, 1));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "depthSec", 1 }, "Scratch Depth",
        NormalisableRange<float> (0.05f, 1.0f, 0.001f, 0.62f), 0.35f,
        AudioParameterFloatAttributes()
            .withLabel ("s")
            .withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " s"; })));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "cutSharpness", 1 }, "Cut Sharpness",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.45f,
        AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "vinylCrackle", 1 }, "Vinyl Crackle",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.20f,
        AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));

    params.push_back (std::make_unique<AudioParameterBool> (
        ParameterID { "motorPlay", 1 }, "Motor Start / Stop", true));

    params.push_back (std::make_unique<AudioParameterBool> (
        ParameterID { "captureLive", 1 }, "Capture Live Buffer", false));

    params.push_back (std::make_unique<AudioParameterBool> (
        ParameterID { "echoOut", 1 }, "Deck B 1/8 Echo-Out", false));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "echoMix", 1 }, "Echo-Out Mix",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.45f,
        AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));

    // ---- Master / Tempo ----
    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "outputGainDb", 1 }, "Output Gain",
        NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes()
            .withLabel ("dB")
            .withStringFromValueFunction ([] (float v, int) { return (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; })));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "manualBpm", 1 }, "Manual BPM",
        NormalisableRange<float> (40.0f, 220.0f, 0.1f), 140.0f,
        AudioParameterFloatAttributes()
            .withLabel ("BPM")
            .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " BPM"; })));

    params.push_back (std::make_unique<AudioParameterBool> (
        ParameterID { "syncToHost", 1 }, "Sync To Host BPM", true));

    return { params.begin(), params.end() };
}

//==============================================================================
BattleDJAudioProcessor::BattleDJAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BattleDJStateV2", createParameterLayout())
{
    pDeckAMode    = apvts.getRawParameterValue ("deckAMode");
    pDeckAHpf     = apvts.getRawParameterValue ("hpfSweep");
    pBeatMute     = apvts.getRawParameterValue ("beatMute");
    pDuckDepth    = apvts.getRawParameterValue ("duckDepth");
    pTapeBrake    = apvts.getRawParameterValue ("tapeBrake");
    pDeckBSource  = apvts.getRawParameterValue ("deckBSource");
    pPattern      = apvts.getRawParameterValue ("pattern");
    pSpeedDiv     = apvts.getRawParameterValue ("speedDiv");
    pDepthSec     = apvts.getRawParameterValue ("depthSec");
    pCutSharpness = apvts.getRawParameterValue ("cutSharpness");
    pVinylCrackle = apvts.getRawParameterValue ("vinylCrackle");
    pMotorPlay    = apvts.getRawParameterValue ("motorPlay");
    pCaptureLive  = apvts.getRawParameterValue ("captureLive");
    pEchoOut      = apvts.getRawParameterValue ("echoOut");
    pEchoMix      = apvts.getRawParameterValue ("echoMix");
    pOutputGainDb = apvts.getRawParameterValue ("outputGainDb");
    pManualBpm    = apvts.getRawParameterValue ("manualBpm");
    pSyncToHost   = apvts.getRawParameterValue ("syncToHost");

    for (auto& cue : hotCueSec)
        cue.store (-1.0, std::memory_order_relaxed);
}

BattleDJAudioProcessor::~BattleDJAudioProcessor() = default;

//==============================================================================
// Programs (factory presets)
const char* BattleDJAudioProcessor::getPresetName (int index) noexcept
{
    if (index < 0 || index >= kPresetCount)
        return "";
    return kPresets[index].name;
}

int BattleDJAudioProcessor::getNumPrograms()
{
    return kNumPresets;
}

int BattleDJAudioProcessor::getCurrentProgram()
{
    return currentProgram.load (std::memory_order_relaxed);
}

const juce::String BattleDJAudioProcessor::getProgramName (int index)
{
    if (index < 0 || index >= kPresetCount)
        return {};
    return juce::String (kPresets[index].name);
}

void BattleDJAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
    juce::ignoreUnused (index, newName);
}

void BattleDJAudioProcessor::setParamPlain (const char* paramID, float plainValue)
{
    if (auto* param = apvts.getParameter (paramID))
        param->setValueNotifyingHost (param->convertTo0to1 (plainValue));
}

void BattleDJAudioProcessor::applyPreset (int index)
{
    if (index < 0 || index >= kPresetCount)
        return;

    const auto& p = kPresets[index];

    setParamPlain ("deckBSource",  0.0f);              // every preset is instantly audible with the Ahh voice
    setParamPlain ("deckAMode",    0.0f);              // Deck A = clean live pass-through
    setParamPlain ("pattern",      (float) p.pattern);
    setParamPlain ("speedDiv",     (float) p.speedDiv);
    setParamPlain ("depthSec",     p.depthSec);
    setParamPlain ("cutSharpness", p.cutSharpness);
    setParamPlain ("vinylCrackle", p.crackle);
    setParamPlain ("motorPlay",    p.motorPlay ? 1.0f : 0.0f);
    setParamPlain ("captureLive",  0.0f);
    setParamPlain ("hpfSweep",     p.hpfSweep);
    setParamPlain ("beatMute",     p.beatMute ? 1.0f : 0.0f);
    setParamPlain ("duckDepth",    p.duckDepth);
    setParamPlain ("tapeBrake",    p.tapeBrake ? 1.0f : 0.0f);
    setParamPlain ("echoOut",      p.echoOut ? 1.0f : 0.0f);
    setParamPlain ("echoMix",      p.echoMix);
    setParamPlain ("outputGainDb", 0.0f);

    // Manual scratch presets use the hand-driven crossfader: open it so the preset is instantly audible
    // (automated patterns write their own fader position every block).
    if (p.pattern == 0)
        faderPos.store (0.5f, std::memory_order_relaxed);
}

void BattleDJAudioProcessor::setCurrentProgram (int index)
{
    if (index < 0 || index >= kPresetCount)
        return;

    currentProgram.store (index, std::memory_order_relaxed);
    applyPreset (index);
}

//==============================================================================
// Lifecycle
void BattleDJAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused (samplesPerBlock);

    sr = juce::jmax (8000.0, sampleRate);
    bufferLen = (int) std::ceil (kMaxBufferSeconds * sr);
    samplesPerRev = kSecondsPerRev * sr;

    if ((int) ahhL.size() < bufferLen)
    {
        ahhL.assign ((size_t) bufferLen, 0.0f);
        ahhR.assign ((size_t) bufferLen, 0.0f);
    }
    if ((int) liveL.size() < bufferLen)
    {
        liveL.assign ((size_t) bufferLen, 0.0f);
        liveR.assign ((size_t) bufferLen, 0.0f);
    }
    ahhLen = bufferLen;

    if (std::abs (renderedAtSampleRate - sr) > 1.0e-6)
    {
        renderAhhFormantLoop();
        renderedAtSampleRate = sr;
    }

    // Deck A live ring buffer
    ringLen = (int) std::ceil (kRingSeconds * sr);
    if ((int) ringL.size() != ringLen)
    {
        ringL.assign ((size_t) ringLen, 0.0f);
        ringR.assign ((size_t) ringLen, 0.0f);
    }
    ringWrite = 0;

    // Echo delay lines
    echoLen = (int) std::ceil (kEchoMaxSeconds * sr);
    if ((int) echoL.size() != echoLen)
    {
        echoL.assign ((size_t) echoLen, 0.0f);
        echoR.assign ((size_t) echoLen, 0.0f);
    }
    echoWrite = 0;

    // Grab the currently published loaded track for this audio stream.
    // If the host changed the project sample rate after the file was loaded, resample it so
    // pitch and hot cue timestamps stay exact. (prepareToPlay is not the real-time thread.)
    {
        const juce::SpinLock::ScopedLockType lock (loadedLock);
        if (loadedTrack != nullptr && std::abs (loadedTrack->sampleRate - sr) > 1.0 && loadedTrack->len > 1)
        {
            const double ratio = loadedTrack->sampleRate / sr;
            const std::int64_t newLen = juce::jmax ((std::int64_t) 1, (std::int64_t) std::floor ((double) loadedTrack->len / ratio));
            auto resampled = std::make_shared<LoadedAudio>();
            resampled->len = newLen;
            resampled->sampleRate = sr;
            resampled->durationSec = (double) newLen / sr;
            resampled->L.resize ((size_t) newLen);
            resampled->R.resize ((size_t) newLen);
            const int srcLenI = (int) loadedTrack->len;
            const float* sL = loadedTrack->L.data();
            const float* sR = loadedTrack->R.data();
            for (std::int64_t k = 0; k < newLen; ++k)
            {
                const double pos = (double) k * ratio;
                resampled->L[(size_t) k] = hermite (sL, srcLenI, pos);
                resampled->R[(size_t) k] = hermite (sR, srcLenI, pos);
            }
            loadedHistory.push_back (loadedTrack);
            if (loadedHistory.size() > 2)
                loadedHistory.erase (loadedHistory.begin());
            loadedTrack = resampled;
            loadedDurationSec = resampled->durationSec;
        }
        audioLoaded = loadedTrack;
    }
    lastALoadedPtr = nullptr;

    liveFilled = 0;
    liveWritePos = 0;
    capturePrev = false;
    capturing.store (false, std::memory_order_relaxed);
    captureProgress.store (0.0f, std::memory_order_relaxed);

    // Smoothing time constants
    faderCoeff          = (float) (1.0 - std::exp (-1.0 / (0.010 * sr)));   // 10 ms
    gateCoeff           = (float) (1.0 - std::exp (-1.0 / (0.0012 * sr)));  // 1.2 ms click-free ramp
    gainCoeff           = (float) (1.0 - std::exp (-1.0 / (0.015 * sr)));   // 15 ms
    manualVelCoeff      = (float) (1.0 - std::exp (-1.0 / (0.012 * sr)));   // 12 ms
    offsetDecay         = std::exp (-1.0 / (0.040 * sr));                   // 40 ms return to the pattern path
    patternWeightCoeff  = 1.0 - std::exp (-1.0 / (0.015 * sr));             // 15 ms pattern grab / release glide
    motorAccelCoeff     = 1.0 - std::exp (-1.0 / (0.180 * sr));             // 180 ms spin-up
    motorBrakeCoeff     = 1.0 - std::exp (-1.0 / (0.300 * sr));             // 300 ms tape-stop brake
    popDecay            = (float) std::exp (-1.0 / (0.0006 * sr));          // 0.6 ms click
    duckCoeff           = (float) (1.0 - std::exp (-1.0 / (0.0012 * sr)));  // 1.2 ms beat-mute ramp
    aSpeedReturnCoeff   = 1.0 - std::exp (-1.0 / (0.120 * sr));             // 120 ms return after tape brake
    brakeMixCoeff       = (float) (1.0 - std::exp (-1.0 / (0.006 * sr)));   // 6 ms crossfade
    echoWetCoeff        = (float) (1.0 - std::exp (-1.0 / (0.010 * sr)));   // 10 ms echo wet smoothing
    dcR                 = 1.0 - (2.0 * juce::MathConstants<double>::pi * 12.0 / sr);

    // Reset audio-thread state
    resetDeckBTransport (false);
    playhead = 0.0;
    anchor = 0.0;
    lastBSrcPtr = nullptr;
    lastBSrcMode = -1;
    lastBSrcLen = -1;
    prevUiMask = uiHoldMask.load (std::memory_order_acquire);
    blockBpmSmoothed = (pManualBpm != nullptr) ? (double) juce::jlimit (40.0f, 220.0f, pManualBpm->load()) : 140.0;
    currentBpm.store ((float) blockBpmSmoothed, std::memory_order_relaxed);

    faderPosSmoothed = juce::jlimit (0.0f, 1.0f, faderPos.load (std::memory_order_relaxed));
    gateSmoothed = gateFromFader (faderPosSmoothed, pCutSharpness != nullptr ? pCutSharpness->load() : 0.45f);
    gainSmoothed = juce::Decibels::decibelsToGain (pOutputGainDb != nullptr ? pOutputGainDb->load() : 0.0f);
    motorSpeedSmoothed = (pMotorPlay != nullptr && pMotorPlay->load() < 0.5f) ? 0.0 : 1.0;
    patternWeight = 1.0;
    manualVelocity = 0.0;
    manualActivity = 0.0;
    manualScratchDelta.store (0.0f, std::memory_order_relaxed);
    motorSpeed.store ((float) motorSpeedSmoothed, std::memory_order_relaxed);
    platterAngle.store (0.0f, std::memory_order_relaxed);
    groovePos.store (0.0f, std::memory_order_relaxed);
    activeHotCue.store (-1, std::memory_order_relaxed);
    anchorCueIndex.store (-1, std::memory_order_relaxed);

    // Deck A reset
    prevAMode = -1;
    aPlayhead = 0.0;
    aSpeed = 1.0;
    brakeElapsed = 0.0;
    brakePrev = false;
    liveBrakeActive = false;
    brakeReadPos = 0.0;
    brakeMixSm = 0.0f;
    internalBeat = 0.0;
    duckSm = 0.0f;
    deckAPositionSec.store (0.0f, std::memory_order_relaxed);
    deckBPositionSec.store (0.0f, std::memory_order_relaxed);

    // HPF reset
    hpfCutSm = hpfCutoffForAmount (pDeckAHpf != nullptr ? (double) pDeckAHpf->load() : 0.0);
    hpfLastApplied = -1.0;
    hpfL.reset();
    hpfR.reset();
    hpfCutoffHz.store ((float) hpfCutSm, std::memory_order_relaxed);

    // Echo reset
    echoDelaySm = juce::jlimit (2.0, (double) (echoLen - 2), (60.0 / blockBpmSmoothed) * 0.5 * sr);
    echoWetSm = 0.0f;
    std::fill (echoL.begin(), echoL.end(), 0.0f);
    std::fill (echoR.begin(), echoR.end(), 0.0f);
    std::fill (ringL.begin(), ringL.end(), 0.0f);
    std::fill (ringR.begin(), ringR.end(), 0.0f);
    echoWrite = 0;
    ringWrite = 0;

    // DC blockers
    bDcX1L = bDcY1L = bDcX1R = bDcY1R = 0.0f;
    popEnv = 0.0f;
}

void BattleDJAudioProcessor::releaseResources()
{
}

bool BattleDJAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();

    if (in.isDisabled() || out.isDisabled())
        return false;
    if (in.size() > 2 || out.size() > 2)
        return false;

    return out == juce::AudioChannelSet::stereo()
        || out == juce::AudioChannelSet::mono();
}

void BattleDJAudioProcessor::resetDeckBTransport (bool resetPatternClock) noexcept
{
    if (resetPatternClock)
        patternBeat = 0.0;
    manualOffset = 0.0;
    manualVelocity = 0.0;
    manualActivity = 0.0;
    cueHeld = false;
    cueHeldIndex = -1;
    cuePos = 0.0;
    holdMask = 0;
    patternWeight = 1.0;
    activeHotCue.store (-1, std::memory_order_relaxed);
    anchorCueIndex.store (-1, std::memory_order_relaxed);
}

//==============================================================================
// DSP helpers
float BattleDJAudioProcessor::nextNoise() noexcept
{
    rngState ^= rngState << 13;
    rngState ^= rngState >> 17;
    rngState ^= rngState << 5;
    return (float) (rngState & 0xFFFFFFu) / (float) 0x1000000u;
}

float BattleDJAudioProcessor::hermite (const float* buf, int len, double pos) noexcept
{
    if (buf == nullptr || len <= 0)
        return 0.0f;

    // Wrap into [0, len) first so arbitrarily large forward / reverse travel stays safe.
    double p = std::fmod (pos, (double) len);
    if (p < 0.0)
        p += (double) len;

    const double fl = std::floor (p);
    const double frac = p - fl;
    const int i = (int) fl;

    int i0 = i - 1; if (i0 < 0) i0 += len;
    int i1 = i;
    int i2 = i + 1; if (i2 >= len) i2 -= len;
    int i3 = i + 2; if (i3 >= len) i3 -= len;

    const float xm1 = buf[(size_t) i0];
    const float x0  = buf[(size_t) i1];
    const float x1  = buf[(size_t) i2];
    const float x2  = buf[(size_t) i3];

    // 4-point Hermite cubic (Catmull-Rom slopes)
    const float c = (x1 - xm1) * 0.5f;
    const float v = x0 - x1;
    const float w = c + v;
    const float a = w + v + (x2 - x0) * 0.5f;
    const float b = w + a;
    const float t = (float) frac;

    return (((a * t - b) * t + c) * t + x0);
}

float BattleDJAudioProcessor::easeInOut (float x) noexcept
{
    x = juce::jlimit (0.0f, 1.0f, x);
    return x * x * (3.0f - 2.0f * x);
}

float BattleDJAudioProcessor::shapeForPattern (int pattern, double phase) noexcept
{
    const float p = (float) phase;
    const float twoPi = juce::MathConstants<float>::twoPi;

    switch (pattern)
    {
        case 1: // Baby — forward stroke then pull back, fader stays open
            return 0.5f - 0.5f * std::cos (twoPi * p);

        case 2: // Chirp — forward stroke with sound, silent return
            if (p < 0.52f)
                return easeInOut (p / 0.52f);
            return 1.0f - easeInOut ((p - 0.52f) / 0.48f);

        case 3: // Transform — steady forward sweep, chopped by the fader (2 chunky pulses / cycle)
            return p;

        case 4: // 1-Click Flare — forward / back stroke with a single short fader click
            return 0.5f - 0.5f * std::cos (twoPi * p);

        case 5: // Orbit — wide sweep across the anchor (forward then reverse)
            return -std::cos (twoPi * p);

        default:
            return 0.0f;
    }
}

float BattleDJAudioProcessor::faderForPattern (int pattern, double phase) noexcept
{
    const float p = (float) phase;

    switch (pattern)
    {
        case 1: // Baby — fader wide open
            return 0.5f;

        case 2: // Chirp — open on the forward stroke, cut on the return
            return p < 0.52f ? 0.5f : 0.03f;

        case 3: // Transform — 2 chunky fader pulses per cycle (16th chops at 1/8 division)
            return p < 0.50f ? 0.5f : 0.03f;

        case 4: // 1-Click Flare — open stroke, one short click, open again, closed pull-back
        {
            if (p < 0.22f)
                return 0.5f;
            if (p < 0.32f)
                return 0.03f;
            if (p < 0.52f)
                return 0.5f;
            return 0.03f;
        }

        case 5: // Orbit — open while moving forward, cut on the reverse
            return p < 0.50f ? 0.5f : 0.03f;

        default:
            return 0.5f;
    }
}

float BattleDJAudioProcessor::gateFromFader (float pos, float sharpness) noexcept
{
    // Centre (0.5) = fully open, edges = cut.
    // sharpness 0.0  -> wide, gentle curve (never hard cuts)
    // sharpness 1.0  -> razor battle curve (open only around the centre detent)
    const float openHalf = 0.06f + 0.44f * (1.0f - sharpness);
    const float ramp     = 0.02f + 0.10f * (1.0f - sharpness);
    const float dist     = std::abs (pos - 0.5f);
    return juce::jlimit (0.0f, 1.0f, (openHalf + ramp - dist) / ramp);
}

double BattleDJAudioProcessor::hpfCutoffForAmount (double amount) noexcept
{
    const double a = juce::jlimit (0.0, 1.0, amount);
    return kHpfMinHz * std::pow (kHpfMaxHz / kHpfMinHz, a);
}

void BattleDJAudioProcessor::HighPassBiquad::setCoefficients (double freqHz, double q, double sampleRate) noexcept
{
    const double clamped = juce::jlimit (10.0, sampleRate * 0.45, freqHz);
    const double w0   = 2.0 * juce::MathConstants<double>::pi * clamped / sampleRate;
    const double cosW = std::cos (w0);
    const double alpha = std::sin (w0) / (2.0 * juce::jmax (0.1, q));
    const double a0   = 1.0 + alpha;

    b0 = ((1.0 + cosW) * 0.5) / a0;
    b1 = (-(1.0 + cosW)) / a0;
    b2 = ((1.0 + cosW) * 0.5) / a0;
    a1 = (-2.0 * cosW) / a0;
    a2 = (1.0 - alpha) / a0;
}

//==============================================================================
// Built-in "Ahh~" vocal formant synth, rendered once into a seamless 2.5 s loop.
// Saw / glottal source -> three resonant band-pass formants (~730 / 1090 / 2440 Hz)
// plus a low body resonance, light breath noise and soft saturation.
void BattleDJAudioProcessor::renderAhhFormantLoop()
{
    const int n = bufferLen;
    if (n <= 0)
        return;

    std::vector<float> tl ((size_t) n), tr ((size_t) n);

    BandPassBiquad f1L, f2L, f3L, bodyL;
    BandPassBiquad f1R, f2R, f3R, bodyR;

    f1L.set (730.0,  5.5, sr);
    f2L.set (1090.0, 7.5, sr);
    f3L.set (2440.0, 9.0, sr);
    bodyL.set (190.0, 1.4, sr);

    f1R.set (738.0,  5.5, sr);
    f2R.set (1100.0, 7.5, sr);
    f3R.set (2460.0, 9.0, sr);
    bodyR.set (190.0, 1.4, sr);

    const double loopSeconds = (double) n / sr;
    const double twoPi = juce::MathConstants<double>::pi * 2.0;

    std::uint32_t noiseState = 0xA53C9E17u;
    auto noise01 = [&noiseState]() noexcept
    {
        noiseState ^= noiseState << 13;
        noiseState ^= noiseState >> 17;
        noiseState ^= noiseState << 5;
        return (double) (noiseState & 0xFFFFFFu) / (double) 0x1000000u;
    };

    double phaseL = 0.0;
    double phaseR = 0.0;
    float peak = 1.0e-6f;

    for (int i = 0; i < n; ++i)
    {
        const double t = (double) i / sr;

        // Slow one-per-loop pitch contour + vibrato -> expressive human "ahh~"
        const double slowLfo = std::sin (twoPi * t / loopSeconds);
        const double vibrato = std::sin (twoPi * 5.2 * t) * (0.55 + 0.45 * std::sin (twoPi * t / loopSeconds + 0.6));
        const double contour = 1.0 + 0.085 * slowLfo + 0.016 * vibrato;
        const double f0 = 126.0 * contour;

        // Amplitude phrase, periodic over the loop
        const double amp = 0.80 + 0.20 * std::sin (twoPi * t / loopSeconds - 1.2);

        phaseL += f0 / sr;
        if (phaseL >= 1.0) phaseL -= 1.0;
        phaseR += (f0 * 1.003) / sr;
        if (phaseR >= 1.0) phaseR -= 1.0;

        const double sawL = 2.0 * phaseL - 1.0;
        const double sawR = 2.0 * phaseR - 1.0;

        const double breathL = (noise01() - 0.5) * 0.35 * (0.7 + 0.3 * slowLfo);
        const double breathR = (noise01() - 0.5) * 0.35 * (0.7 + 0.3 * slowLfo);

        const double l = (1.00 * f1L.process (sawL)
                        + 0.72 * f2L.process (sawL)
                        + 0.34 * f3L.process (sawL)
                        + 0.55 * bodyL.process (sawL)
                        + 0.90 * f3L.process (breathL)) * amp;

        const double r = (1.00 * f1R.process (sawR)
                        + 0.72 * f2R.process (sawR)
                        + 0.34 * f3R.process (sawR)
                        + 0.55 * bodyR.process (sawR)
                        + 0.90 * f3R.process (breathR)) * amp;

        const float fl = (float) std::tanh (l * 1.35);
        const float fr = (float) std::tanh (r * 1.35);
        tl[(size_t) i] = fl;
        tr[(size_t) i] = fr;
        peak = juce::jmax (peak, std::abs (fl), std::abs (fr));
    }

    // Normalise to a comfortable scratch-record level
    const float norm = 0.82f / peak;
    for (int i = 0; i < n; ++i)
    {
        tl[(size_t) i] *= norm;
        tr[(size_t) i] *= norm;
    }

    // Seamless loop: crossfade the last 90 ms into the first 90 ms
    const int fade = juce::jmin (n / 4, (int) (0.09 * sr));
    if (fade > 1)
    {
        for (int k = 0; k < fade; ++k)
        {
            const float a = (float) (k + 1) / (float) fade;
            const int idx = n - fade + k;
            tl[(size_t) idx] = tl[(size_t) idx] * (1.0f - a) + tl[(size_t) k] * a;
            tr[(size_t) idx] = tr[(size_t) idx] * (1.0f - a) + tr[(size_t) k] * a;
        }
    }

    for (int i = 0; i < n; ++i)
    {
        ahhL[(size_t) i] = tl[(size_t) i];
        ahhR[(size_t) i] = tr[(size_t) i];
    }
}

//==============================================================================
// Real-time processing — NO heap allocations in here.
void BattleDJAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    for (int ch = 2; ch < numChannels; ++ch)
        buffer.clear (ch, 0, numSamples);

    if (numChannels <= 0 || numSamples <= 0)
        return;

    if (bufferLen <= 0 || ahhLen <= 0 || sr <= 0.0 || ringLen <= 0 || echoLen <= 0)
    {
        buffer.clear();
        return;
    }

    // ---- parameter snapshot (all lock-free atomic loads) -------------------
    const int   aMode       = pDeckAMode    != nullptr ? juce::jlimit (0, 1, (int) std::lround (pDeckAMode->load()))                    : 0;
    const float hpfAmount   = pDeckAHpf     != nullptr ? juce::jlimit (0.0f, 1.0f, pDeckAHpf->load())                                    : 0.0f;
    const bool  beatMuteOn  = pBeatMute     != nullptr && pBeatMute->load() >= 0.5f;
    const float duckDepth   = pDuckDepth    != nullptr ? juce::jlimit (0.0f, 1.0f, pDuckDepth->load())                                   : 0.58f;
    const bool  brakeOn     = pTapeBrake    != nullptr && pTapeBrake->load() >= 0.5f;
    const int   bSrc        = pDeckBSource  != nullptr ? juce::jlimit (0, 2, (int) std::lround (pDeckBSource->load()))                   : 0;
    const int   patternIdx  = pPattern      != nullptr ? juce::jlimit (0, kNumPatterns - 1, (int) std::lround (pPattern->load()))         : 1;
    const int   speedDivIdx = pSpeedDiv     != nullptr ? juce::jlimit (0, kNumSpeedDivs - 1, (int) std::lround (pSpeedDiv->load()))       : 1;
    const float depthSec    = pDepthSec     != nullptr ? juce::jlimit (0.05f, 1.0f, pDepthSec->load())                                   : 0.35f;
    const float sharpness   = pCutSharpness != nullptr ? juce::jlimit (0.0f, 1.0f, pCutSharpness->load())                                : 0.45f;
    const float crackleAmt  = pVinylCrackle != nullptr ? juce::jlimit (0.0f, 1.0f, pVinylCrackle->load())                                : 0.20f;
    const bool  motorOn     = pMotorPlay    != nullptr ? pMotorPlay->load() >= 0.5f                                                     : true;
    const bool  captureOn   = pCaptureLive  != nullptr ? pCaptureLive->load() >= 0.5f                                                   : false;
    const bool  echoOn      = pEchoOut      != nullptr && pEchoOut->load() >= 0.5f;
    const float echoMix     = pEchoMix      != nullptr ? juce::jlimit (0.0f, 1.0f, pEchoMix->load())                                     : 0.45f;
    const float gainDb      = pOutputGainDb != nullptr ? juce::jlimit (-24.0f, 12.0f, pOutputGainDb->load())                             : 0.0f;
    const float manualBpm   = pManualBpm    != nullptr ? juce::jlimit (40.0f, 220.0f, pManualBpm->load())                                : 140.0f;
    const bool  syncHost    = pSyncToHost   != nullptr && pSyncToHost->load() >= 0.5f;
    const bool  faderOverride = manualFaderOverride.load (std::memory_order_relaxed);

    float* outL = buffer.getWritePointer (0);
    float* outR = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;
    const float* inL = outL;
    const float* inR = numChannels > 1 ? outR : outL;

    // ---- host tempo / transport ---------------------------------------------
    double hostBpm = 0.0;
    double hostPpq = 0.0;
    bool   haveHostPpq = false;
    bool   hostPlaying = true;
    if (auto* playHead = getPlayHead())
    {
        if (const auto pos = playHead->getPosition())
        {
            if (const auto b = pos->getBpm())
            {
                if (*b > 20.0 && *b < 400.0)
                    hostBpm = *b;
            }
            if (const auto ppq = pos->getPpqPosition())
            {
                hostPpq = *ppq;
                haveHostPpq = true;
            }
            hostPlaying = pos->getIsPlaying();
        }
    }

    double targetBpm = (syncHost && hostBpm > 20.0) ? hostBpm : (double) manualBpm;
    targetBpm = juce::jlimit (40.0, 220.0, targetBpm);
    blockBpmSmoothed += (targetBpm - blockBpmSmoothed) * 0.15;
    const double bpmNow = blockBpmSmoothed;
    const double bps = bpmNow / 60.0;
    const double dt = 1.0 / sr;
    currentBpm.store ((float) bpmNow, std::memory_order_relaxed);

    const bool useHostBeat = haveHostPpq && hostPlaying;

    // ---- published loaded track (lock-free try-lock handover) ---------------
    std::shared_ptr<LoadedAudio> loaded;
    {
        const juce::SpinLock::ScopedTryLockType lock (loadedLock);
        if (lock.isLocked())
        {
            loaded = loadedTrack;
            audioLoaded = loaded;
        }
        else
        {
            loaded = audioLoaded;
        }
    }

    // ---- live capture: one-shot into the 2.5 s buffer, restarted on rising edge ----
    if (captureOn && ! capturePrev)
    {
        liveWritePos = 0;
        liveFilled = 0;
    }
    capturePrev = captureOn;

    if (captureOn && liveFilled < bufferLen)
    {
        const int toCopy = juce::jmin (numSamples, bufferLen - liveFilled);
        for (int k = 0; k < toCopy; ++k)
        {
            liveL[(size_t) (liveWritePos + k)] = inL[k];
            liveR[(size_t) (liveWritePos + k)] = inR[k];
        }
        liveWritePos += toCopy;
        liveFilled += toCopy;
    }

    const bool capturingNow = captureOn && liveFilled < bufferLen;
    capturing.store (capturingNow, std::memory_order_relaxed);
    captureProgress.store ((float) liveFilled / (float) bufferLen, std::memory_order_relaxed);

    // ---- Deck B source selection -------------------------------------------
    const float* bSrcL = nullptr;
    const float* bSrcR = nullptr;
    int bLen = 0;

    if (bSrc == 0)
    {
        bSrcL = ahhL.data();
        bSrcR = ahhR.data();
        bLen = ahhLen;
    }
    else if (bSrc == 1)
    {
        if (liveFilled > 64)
        {
            bSrcL = liveL.data();
            bSrcR = liveR.data();
            bLen = liveFilled;
        }
    }
    else
    {
        if (loaded && loaded->len > 1)
        {
            bSrcL = loaded->L.data();
            bSrcR = loaded->R.data();
            bLen = (int) loaded->len;
        }
    }

    // Deck A loaded-track trigger reset
    if (aMode != prevAMode)
    {
        prevAMode = aMode;
        if (aMode == 1)
            aPlayhead = 0.0;
    }
    if (aMode == 1 && loaded)
    {
        if (loaded->L.data() != lastALoadedPtr)
        {
            lastALoadedPtr = loaded->L.data();
            aPlayhead = 0.0;
        }
    }

    auto cueSampleFor = [this, bLen] (int idx) -> double
    {
        if (idx < 0 || idx >= kNumHotCues || bLen <= 0)
            return 0.0;
        const double sec = hotCueSec[idx].load (std::memory_order_relaxed);
        if (sec < 0.0)
            return 0.0;
        return juce::jlimit (0.0, (double) (bLen - 1), sec * sr);
    };

    // ---- Deck B source change -> reset transport & anchor --------------------
    const bool srcChanged = (bSrc != lastBSrcMode) || (bSrcL != lastBSrcPtr) || (! capturingNow && bLen != lastBSrcLen);
    if (srcChanged)
    {
        lastBSrcMode = bSrc;
        lastBSrcPtr = bSrcL;
        lastBSrcLen = bLen;
        resetDeckBTransport (true);
        playhead = 0.0;
        anchor = 0.0;
        if (bLen > 0)
        {
            const double sec0 = hotCueSec[0].load (std::memory_order_relaxed);
            if (sec0 >= 0.0)
            {
                const double cs = cueSampleFor (0);
                playhead = cs; anchor = cs; cuePos = cs;
                anchorCueIndex.store (0, std::memory_order_relaxed);
            }
            else
            {
                const double cs = 0.12 * (double) bLen;
                playhead = cs; anchor = cs; cuePos = cs;
            }
        }
        prevUiMask = uiHoldMask.load (std::memory_order_acquire);
    }

    // ---- pending blueprint cue jump (from JSON import, message thread) -------
    if (bLen > 0)
    {
        const int jump = pendingCueJump.exchange (-1, std::memory_order_relaxed);
        if (jump >= 0 && jump < kNumHotCues)
        {
            const double sec = hotCueSec[jump].load (std::memory_order_relaxed);
            if (sec >= 0.0)
            {
                const double cs = cueSampleFor (jump);
                playhead = cs; anchor = cs; cuePos = cs;
                manualOffset = 0.0; patternBeat = 0.0;
                anchorCueIndex.store (jump, std::memory_order_relaxed);
            }
        }
    }

    // ---- hot cue events (UI pad holds at sample 0, MIDI notes sample-accurate) ----
    struct CueEvent { int sample; int index; bool down; };
    CueEvent cueEvents[64];
    int numCueEvents = 0;

    const uint32_t uiMask = uiHoldMask.load (std::memory_order_acquire);
    const uint32_t uiPressed = uiMask & ~prevUiMask;
    const uint32_t uiReleased = prevUiMask & ~uiMask;
    prevUiMask = uiMask;

    for (int k = 0; k < kNumHotCues; ++k)
    {
        if ((uiReleased & (1u << k)) != 0u && numCueEvents < 64)
            cueEvents[numCueEvents++] = CueEvent { 0, k, false };
    }
    for (int k = 0; k < kNumHotCues; ++k)
    {
        if ((uiPressed & (1u << k)) != 0u && numCueEvents < 64)
            cueEvents[numCueEvents++] = CueEvent { 0, k, true };
    }

    for (const juce::MidiMessageMetadata metadata : midiMessages)
    {
        const juce::MidiMessage m = metadata.getMessage();
        if (m.isNoteOnOrOff())
        {
            const int note = m.getNoteNumber();
            if (note >= kFirstMidiCueNote && note < kFirstMidiCueNote + kNumHotCues && numCueEvents < 64)
            {
                const bool down = m.isNoteOn() && m.getVelocity() > 0;
                cueEvents[numCueEvents++] = CueEvent { juce::jlimit (0, numSamples - 1, metadata.samplePosition),
                                                       note - kFirstMidiCueNote, down };
            }
        }
    }

    auto applyCueDown = [&] (int idx)
    {
        if (bLen <= 0 || idx < 0 || idx >= kNumHotCues)
            return;

        holdMask |= (1u << idx);
        const double cs = cueSampleFor (idx);
        anchor = cs;
        cuePos = cs;
        playhead = cs;
        manualOffset = 0.0;
        patternBeat = 0.0;
        cueHeld = true;
        cueHeldIndex = idx;
        activeHotCue.store (idx, std::memory_order_relaxed);
        anchorCueIndex.store (idx, std::memory_order_relaxed);
    };

    auto applyCueUp = [&] (int idx)
    {
        holdMask &= ~(1u << idx);
        if (holdMask == 0u)
        {
            cueHeld = false;
            cueHeldIndex = -1;
            activeHotCue.store (-1, std::memory_order_relaxed);
            if (patternIdx == 0)
                playhead = cuePos;
        }
        else if (cueHeld && cueHeldIndex == idx)
        {
            for (int k = 0; k < kNumHotCues; ++k)
            {
                if ((holdMask & (1u << k)) != 0u)
                {
                    applyCueDown (k);
                    break;
                }
            }
        }
    };

    // ---- per-block control values -------------------------------------------
    static const double cycleBeatsTable[kNumSpeedDivs] = { 1.0, 0.5, 0.25, 1.0 / 3.0 };
    const double cycleBeats = cycleBeatsTable[speedDivIdx];

    const double depthSamplesFull = (double) depthSec * sr;
    const float  targetGain = juce::Decibels::decibelsToGain (gainDb);

    // Deck A HPF (smoothed cutoff, coefficients updated per block without resetting state)
    const double hpfTargetHz = hpfCutoffForAmount ((double) hpfAmount);
    const double hpfBlockCoeff = 1.0 - std::exp (-(double) numSamples / (0.030 * sr));
    hpfCutSm += (hpfTargetHz - hpfCutSm) * hpfBlockCoeff;
    if (std::abs (hpfCutSm - hpfLastApplied) > hpfCutSm * 0.001 + 0.001)
    {
        hpfL.setCoefficients (hpfCutSm, kHpfQ, sr);
        hpfR.setCoefficients (hpfCutSm, kHpfQ, sr);
        hpfLastApplied = hpfCutSm;
    }
    hpfCutoffHz.store ((float) hpfCutSm, std::memory_order_relaxed);

    // Echo-out delay time: 1/8 note at the active tempo
    const double echoTargetDelay = juce::jlimit (2.0, (double) (echoLen - 2), (60.0 / bpmNow) * 0.5 * sr);
    const double echoDelayCoeff = 1.0 - std::exp (-(double) numSamples / (0.150 * sr));
    echoDelaySm += (echoTargetDelay - echoDelaySm) * echoDelayCoeff;
    echoDelaySm = juce::jlimit (2.0, (double) (echoLen - 2), echoDelaySm);
    const float echoFb = juce::jmin (0.15f + 0.70f * echoMix, 0.90f);
    const float echoWetTarget = echoOn ? echoMix : 0.0f;

    // ---- manual scratch input from the editor (revolutions per 1/60 s frame) ----
    const float revDelta = manualScratchDelta.exchange (0.0f, std::memory_order_relaxed);
    const bool  platterHeld = manualPlatterHeld.load (std::memory_order_relaxed);
    const float manualFader = juce::jlimit (0.0f, 1.0f, faderPos.load (std::memory_order_relaxed));
    if (platterHeld || std::abs (revDelta) > 1.0e-7f)
        manualActivity = juce::jmax (manualActivity, 0.22);
    const double manualVelTarget = juce::jlimit (-12.0, 12.0, (double) revDelta * 60.0); // rev / s

    double beatClock = useHostBeat ? hostPpq : internalBeat;
    double lastWrappedPos = 0.0;
    float  lastGateTarget = 1.0f;
    int    evIdx = 0;

    const double aTrackLen = (aMode == 1 && loaded && loaded->len > 1) ? (double) loaded->len : 0.0;
    const double aTrackLenD = aTrackLen > 0.0 ? aTrackLen : 1.0;

    // ---- per-sample loop -----------------------------------------------------
    for (int i = 0; i < numSamples; ++i)
    {
        // hot cue events due at (or before) this sample
        while (evIdx < numCueEvents && cueEvents[evIdx].sample <= i)
        {
            if (cueEvents[evIdx].down)
                applyCueDown (cueEvents[evIdx].index);
            else
                applyCueUp (cueEvents[evIdx].index);
            ++evIdx;
        }

        // ---------- beat clock + beat mute / duck (Deck A) ----------
        const double beatFrac = beatClock - std::floor (beatClock);
        const bool duckOn = beatMuteOn && beatFrac >= 0.5 && beatFrac < 0.75;
        duckSm += ((duckOn ? 1.0f : 0.0f) - duckSm) * duckCoeff;
        const float aDuckGain = 1.0f - duckDepth * duckSm;
        beatClock += bps * dt;

        // ---------- Deck A: tape brake speed ----------
        if (brakeOn)
        {
            if (! brakePrev)
                brakeElapsed = 0.0;
            brakePrev = true;
            const double t = juce::jlimit (0.0, 1.0, brakeElapsed / (kTapeBrakeSeconds * sr));
            aSpeed = std::pow (1.0 - t, 1.7);
            brakeElapsed += 1.0;
        }
        else
        {
            brakePrev = false;
            aSpeed += (1.0 - aSpeed) * aSpeedReturnCoeff;
            if (aSpeed > 0.9999)
                aSpeed = 1.0;
        }
        const float aMoveGain = juce::jlimit (0.0f, 1.0f, (float) (aSpeed * 40.0));

        // ---------- Deck A source ----------
        float aL = 0.0f;
        float aR = 0.0f;

        if (aMode == 1)
        {
            // Loaded Track playback (looped over the whole file)
            if (aTrackLen > 0.0)
            {
                aPlayhead += aSpeed;
                if (aPlayhead >= aTrackLenD)
                    aPlayhead = std::fmod (aPlayhead, aTrackLenD);
                if (aPlayhead < 0.0)
                    aPlayhead += aTrackLenD;
                aL = hermite (loaded->L.data(), (int) loaded->len, aPlayhead) * aMoveGain;
                aR = hermite (loaded->R.data(), (int) loaded->len, aPlayhead) * aMoveGain;
            }
        }
        else
        {
            // Live Pass: clean pass-through; tape brake reads a rolling ring buffer back slower
            const float inLi = inL[i];
            const float inRi = inR[i];

            ringL[(size_t) ringWrite] = inLi;
            ringR[(size_t) ringWrite] = inRi;
            const int writeIdx = ringWrite;
            ringWrite = (ringWrite + 1 >= ringLen) ? 0 : ringWrite + 1;

            if (brakeOn && ! liveBrakeActive)
            {
                liveBrakeActive = true;
                brakeReadPos = (double) writeIdx;
            }

            float ringValL = 0.0f;
            float ringValR = 0.0f;
            if (liveBrakeActive)
            {
                brakeReadPos += aSpeed;
                if (brakeReadPos >= (double) ringLen)
                    brakeReadPos -= (double) ringLen;
                const int r0 = (int) brakeReadPos;
                const float rFr = (float) (brakeReadPos - (double) r0);
                const int r1 = (r0 + 1 >= ringLen) ? 0 : r0 + 1;
                ringValL = (ringL[(size_t) r0] + (ringL[(size_t) r1] - ringL[(size_t) r0]) * rFr) * aMoveGain;
                ringValR = (ringR[(size_t) r0] + (ringR[(size_t) r1] - ringR[(size_t) r0]) * rFr) * aMoveGain;
            }

            const float brakeMixTarget = liveBrakeActive ? 1.0f : 0.0f;
            brakeMixSm += (brakeMixTarget - brakeMixSm) * brakeMixCoeff;
            if (brakeMixSm < 0.0005f && ! liveBrakeActive)
                brakeMixSm = 0.0f;

            aL = inLi * (1.0f - brakeMixSm) + ringValL * brakeMixSm;
            aR = inRi * (1.0f - brakeMixSm) + ringValR * brakeMixSm;

            if (! brakeOn && liveBrakeActive && brakeMixSm < 0.0005f)
                liveBrakeActive = false;
        }

        // Deck A HPF sweep + beat mute / duck
        aL = (float) hpfL.process ((double) aL) * aDuckGain;
        aR = (float) hpfR.process ((double) aR) * aDuckGain;

        // ---------- Deck B: scratch engine state ----------
        manualVelocity += (manualVelTarget - manualVelocity) * (double) manualVelCoeff;
        if (manualActivity > 0.0)
            manualActivity = juce::jmax (0.0, manualActivity - dt);
        const bool manualActive = platterHeld || manualActivity > 0.0;

        const double motorTarget = motorOn ? 1.0 : 0.0;
        const double mCoeff = motorTarget > motorSpeedSmoothed ? motorAccelCoeff : motorBrakeCoeff;
        motorSpeedSmoothed += (motorTarget - motorSpeedSmoothed) * mCoeff;

        double bPos = 0.0;
        float  faderTarget = 0.5f;

        if (cueHeld)
        {
            // Hot cue stab: play forward from the cue at 1x while the pad / note is held
            bPos = playhead;
            playhead += 1.0;
            if (bLen > 0 && playhead >= (double) bLen)
                playhead = std::fmod (playhead, (double) bLen);
            faderTarget = faderOverride ? manualFader : 0.5f;
        }
        else if (patternIdx == 0)
        {
            // Manual: motor playback or direct hand drag
            const double incPerSample = manualActive ? (manualVelocity * kSecondsPerRev) : motorSpeedSmoothed;
            playhead += incPerSample;
            if (bLen > 0 && (playhead >= (double) bLen || playhead < 0.0))
            {
                playhead = std::fmod (playhead, (double) bLen);
                if (playhead < 0.0)
                    playhead += (double) bLen;
            }
            bPos = playhead;
            faderTarget = manualFader;
        }
        else
        {
            // Pattern: host-tempo-synced scratch shapes + automated crossfader
            patternBeat += bps * dt;
            double phase = patternBeat / cycleBeats;
            phase -= std::floor (phase);

            const double weightTarget = manualActive ? 0.0 : 1.0;
            patternWeight += (weightTarget - patternWeight) * patternWeightCoeff;

            if (manualActive)
                manualOffset += manualVelocity * kSecondsPerRev;
            else
                manualOffset *= offsetDecay;

            const double shape = shapeForPattern (patternIdx, phase);
            bPos = anchor + shape * depthSamplesFull * motorSpeedSmoothed * patternWeight + manualOffset;

            faderTarget = faderOverride ? manualFader : faderForPattern (patternIdx, phase);
        }

        // 10 ms cap smoothing
        faderPosSmoothed += (faderTarget - faderPosSmoothed) * faderCoeff;

        // crossfader gate with a click-free 1.2 ms ramp (gates Deck B against the Deck A groove)
        const float gateTarget = gateFromFader (faderTarget, sharpness);
        gateSmoothed += (gateTarget - gateSmoothed) * gateCoeff;
        lastGateTarget = gateTarget;

        // 15 ms master gain smoothing
        gainSmoothed += (targetGain - gainSmoothed) * gainCoeff;

        // 4-point Hermite cubic interpolation (forward + reverse)
        float bL = 0.0f;
        float bR = 0.0f;
        if (bLen > 0 && bSrcL != nullptr && bSrcR != nullptr)
        {
            bL = hermite (bSrcL, bLen, bPos);
            bR = hermite (bSrcR, bLen, bPos);
        }

        // subtle vinyl crackle / surface wear
        if (crackleAmt > 0.0f)
        {
            const float n1 = nextNoise();
            const float n2 = nextNoise();
            if (nextNoise() < crackleAmt * 0.00018f)
            {
                popEnv = 0.30f + 0.70f * nextNoise();
                popSign = nextNoise() < 0.5f ? -1.0f : 1.0f;
            }
            popEnv *= popDecay;

            const float hiss = 0.011f * crackleAmt;
            const float pop = popSign * popEnv * 0.28f * crackleAmt;
            bL += (n1 - 0.5f) * 2.0f * hiss + pop;
            bR += (n2 - 0.5f) * 2.0f * hiss + pop;
        }

        // ~12 Hz DC blocker (kills frozen-needle DC when the motor / hand stops)
        bDcY1L = bL - bDcX1L + (float) dcR * bDcY1L; bDcX1L = bL; bL = bDcY1L;
        bDcY1R = bR - bDcX1R + (float) dcR * bDcY1R; bDcX1R = bR; bR = bDcY1R;

        // battle crossfader gate
        bL *= gateSmoothed;
        bR *= gateSmoothed;

        // ---------- Deck B 1/8 echo-out (feedback delay, post-gate) ----------
        echoWetSm += (echoWetTarget - echoWetSm) * echoWetCoeff;
        const float eWet = echoWetSm;

        double rd = (double) echoWrite - echoDelaySm;
        if (rd < 0.0)
            rd += (double) echoLen;
        if (rd >= (double) echoLen)
            rd -= (double) echoLen;
        const int e0 = (int) rd;
        const float eFr = (float) (rd - (double) e0);
        const int e1 = (e0 + 1 >= echoLen) ? 0 : e0 + 1;
        const float dL = echoL[(size_t) e0] + (echoL[(size_t) e1] - echoL[(size_t) e0]) * eFr;
        const float dR = echoR[(size_t) e0] + (echoR[(size_t) e1] - echoR[(size_t) e0]) * eFr;

        echoL[(size_t) echoWrite] = (echoOn ? bL : 0.0f) + echoFb * dL;
        echoR[(size_t) echoWrite] = (echoOn ? bR : 0.0f) + echoFb * dR;
        echoWrite = (echoWrite + 1 >= echoLen) ? 0 : echoWrite + 1;

        const float eOutL = eWet * dL;
        const float eOutR = eWet * dR;

        // ---------- sum + master gain ----------
        if (outR != nullptr)
        {
            outL[i] = (aL + bL + eOutL) * gainSmoothed;
            outR[i] = (aR + bR + eOutR) * gainSmoothed;
        }
        else
        {
            outL[i] = 0.5f * (aL + aR + bL + bR + eOutL + eOutR) * gainSmoothed;
        }

        // ---------- UI tracking ----------
        double wrapped = 0.0;
        if (bLen > 0)
        {
            wrapped = std::fmod (bPos, (double) bLen);
            if (wrapped < 0.0)
                wrapped += (double) bLen;
        }
        lastWrappedPos = wrapped;
    }

    internalBeat = beatClock;

    // ---- publish UI state ----------------------------------------------------
    const double twoPiD = juce::MathConstants<double>::pi * 2.0;
    float angle = (float) std::fmod (twoPiD * (lastWrappedPos / samplesPerRev), twoPiD);
    if (angle < 0.0f)
        angle += (float) twoPiD;
    platterAngle.store (angle, std::memory_order_relaxed);
    groovePos.store (bLen > 0 ? (float) (lastWrappedPos / (double) bLen) : 0.0f, std::memory_order_relaxed);
    motorSpeed.store ((float) motorSpeedSmoothed, std::memory_order_relaxed);

    if (patternIdx != 0 && ! faderOverride)
        faderPos.store (faderPosSmoothed, std::memory_order_relaxed);

    activeCutLed.store (lastGateTarget < 0.5f ? 1.0f : 0.0f, std::memory_order_relaxed);
    deckBPositionSec.store (bLen > 0 ? (float) (lastWrappedPos / sr) : 0.0f, std::memory_order_relaxed);
    deckAPositionSec.store ((float) (aPlayhead / sr), std::memory_order_relaxed);
}

//==============================================================================
// State
void BattleDJAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (! state.isValid())
        return;

    if (auto xml = state.createXml())
    {
        xml->setAttribute ("currentProgram", currentProgram.load (std::memory_order_relaxed));
        xml->setAttribute ("pluginVersion", "2.0.0");

        for (int i = 0; i < kNumHotCues; ++i)
        {
            const juce::String n = juce::String (i + 1);
            xml->setAttribute ("cue" + n + "Sec", hotCueSec[i].load (std::memory_order_relaxed));
            xml->setAttribute ("cue" + n + "Name", hotCueName[i]);
        }

        xml->setAttribute ("blueprint", blueprintLabel);
        xml->setAttribute ("loadedName", loadedName);
        xml->setAttribute ("loadedPath", loadedPath);

        copyXmlToBinary (*xml, destData);
    }
}

void BattleDJAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;

    if (! xml->hasTagName (apvts.state.getType()))
        return;

    if (xml->hasAttribute ("currentProgram"))
        currentProgram.store (juce::jlimit (0, kNumPresets - 1, xml->getIntAttribute ("currentProgram", 0)),
                              std::memory_order_relaxed);

    for (int i = 0; i < kNumHotCues; ++i)
    {
        const juce::String n = juce::String (i + 1);
        const juce::String secKey = "cue" + n + "Sec";
        if (xml->hasAttribute (secKey))
            hotCueSec[i].store (xml->getDoubleAttribute (secKey, -1.0), std::memory_order_relaxed);
        hotCueName[i] = xml->getStringAttribute ("cue" + n + "Name", {});
    }

    blueprintLabel = xml->getStringAttribute ("blueprint", {});
    loadedName = xml->getStringAttribute ("loadedName", {});
    loadedPath = xml->getStringAttribute ("loadedPath", {});

    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    libraryVersion.fetch_add (1, std::memory_order_relaxed);
}

//==============================================================================
// Audio file loading (WAV / AIFF / FLAC / MP3 / OGG through JUCE AudioFormatManager)
bool BattleDJAudioProcessor::loadAudioFile (const juce::File& file, juce::String& errorOut)
{
    if (! file.existsAsFile())
    {
        errorOut = "File not found: " + file.getFullPathName();
        return false;
    }

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
    {
        errorOut = "Unsupported or unreadable audio file (WAV / AIFF / FLAC / MP3 / OGG)";
        return false;
    }

    const double srcRate = reader->sampleRate > 0.0 ? reader->sampleRate : sr;
    const std::int64_t totalSrc = reader->lengthInSamples;
    if (totalSrc <= 0)
    {
        errorOut = "Empty audio file";
        return false;
    }

    const std::int64_t maxSrcSamples = (std::int64_t) std::llround (kMaxLoadedSeconds * srcRate);
    const std::int64_t srcCount = juce::jmin (totalSrc, maxSrcSamples);
    const int numSrcChannels = (int) juce::jlimit (1u, 2u, reader->numChannels);

    juce::AudioBuffer<float> srcBuffer (numSrcChannels, (int) srcCount);
    srcBuffer.clear();
    if (! reader->read (&srcBuffer, 0, (int) srcCount, 0, true, numSrcChannels > 1))
    {
        errorOut = "Failed to decode audio data";
        return false;
    }

    const int srcLenI = (int) srcCount;
    const float* sL = srcBuffer.getReadPointer (0);
    const float* sR = srcBuffer.getReadPointer (numSrcChannels > 1 ? 1 : 0);

    const double ratio = srcRate / sr;                    // source samples per target sample
    const std::int64_t destLen = juce::jmax ((std::int64_t) 1, (std::int64_t) std::floor ((double) srcCount / ratio));

    auto out = std::make_shared<LoadedAudio>();
    out->len = destLen;
    out->durationSec = (double) destLen / sr;
    out->sampleRate = sr;
    out->L.resize ((size_t) destLen);
    out->R.resize ((size_t) destLen);

    if (std::abs (ratio - 1.0) < 1.0e-9)
    {
        for (std::int64_t i = 0; i < destLen; ++i)
        {
            out->L[(size_t) i] = sL[i];
            out->R[(size_t) i] = sR[i];
        }
    }
    else
    {
        for (std::int64_t i = 0; i < destLen; ++i)
        {
            const double pos = (double) i * ratio;
            out->L[(size_t) i] = hermite (sL, srcLenI, pos);
            out->R[(size_t) i] = hermite (sR, srcLenI, pos);
        }
    }

    {
        const juce::SpinLock::ScopedLockType lock (loadedLock);
        if (loadedTrack != nullptr)
            loadedHistory.push_back (loadedTrack);
        if (loadedHistory.size() > 2)
            loadedHistory.erase (loadedHistory.begin());
        loadedTrack = out;
    }

    loadedName = file.getFileNameWithoutExtension();
    loadedPath = file.getFullPathName();
    loadedDurationSec = out->durationSec;
    libraryVersion.fetch_add (1, std::memory_order_relaxed);

    const int secs = (int) std::lround (loadedDurationSec);
    const juce::String dur = juce::String (secs / 60) + ":" + juce::String (secs % 60).paddedLeft ('0', 2);
    statusMessage = "Loaded " + loadedName + "  (" + dur + ")";
    errorOut.clear();
    return true;
}

//==============================================================================
// Blueprint JSON parser (juce::JSON::parse, tolerant of v1 / v2 routine layouts)
BattleDJBlueprint BattleDJAudioProcessor::parseBlueprintJson (const juce::String& jsonText)
{
    BattleDJBlueprint out;

    juce::var root;
    const juce::Result parsed = juce::JSON::parse (jsonText, root);
    if (parsed.failed())
    {
        out.error = "JSON parse error: " + parsed.getErrorMessage();
        return out;
    }

    auto* rootObj = root.getDynamicObject();
    if (rootObj == nullptr)
    {
        out.error = "JSON root is not an object";
        return out;
    }

    // ---- BPM: root.bpm / root.tempo, track.detected_bpm / track.bpm, routine.bpm ... ----
    struct KeyPath { const char* parent; const char* key; };
    static const KeyPath bpmPaths[] =
    {
        { nullptr, "bpm" }, { nullptr, "tempo" }, { nullptr, "BPM" },
        { "track", "detected_bpm" }, { "track", "bpm" }, { "track", "tempo" },
        { "routine", "bpm" }, { "meta", "bpm" }, { "analysis", "bpm" }
    };

    for (const auto& path : bpmPaths)
    {
        juce::var v;
        if (path.parent == nullptr)
        {
            v = rootObj->getProperty (path.key);
        }
        else if (auto* sub = rootObj->getProperty (path.parent).getDynamicObject())
        {
            v = sub->getProperty (path.key);
        }

        double n = 0.0;
        if (readNumber (v, n) && n >= 30.0 && n <= 300.0)
        {
            out.hasBpm = true;
            out.bpm = n;
            break;
        }
    }

    // ---- drop time (optional metadata) ----
    static const KeyPath dropPaths[] =
    {
        { nullptr, "drop_sec" }, { "track", "drop_sec" }, { "routine", "drop_sec" }
    };
    for (const auto& path : dropPaths)
    {
        juce::var v;
        if (path.parent == nullptr)
            v = rootObj->getProperty (path.key);
        else if (auto* sub = rootObj->getProperty (path.parent).getDynamicObject())
            v = sub->getProperty (path.key);

        double n = 0.0;
        if (readNumber (v, n) && n >= 0.0)
        {
            out.hasDrop = true;
            out.dropSec = n;
            break;
        }
    }

    // ---- hot cues ----
    juce::var cuesVar;
    for (const char* key : { "hot_cues", "hotCues", "cues" })
    {
        const juce::var v = rootObj->getProperty (key);
        if (v.isArray())
        {
            cuesVar = v;
            break;
        }
    }

    if (auto* arr = cuesVar.getArray())
    {
        int autoIndex = 0;

        for (const juce::var& item : *arr)
        {
            auto* cueObj = item.getDynamicObject();
            if (cueObj == nullptr)
                continue;

            // id (1-based) — numeric or string like "C3" / "3"
            int idx = autoIndex;
            const juce::var idVar = cueObj->getProperty ("id");
            if (idVar.isInt() || idVar.isInt64() || idVar.isDouble())
            {
                idx = (int) std::lround ((double) idVar) - 1;
            }
            else if (idVar.isString())
            {
                const int parsedId = idVar.toString().retainCharacters ("0123456789").getIntValue();
                if (parsedId > 0)
                    idx = parsedId - 1;
            }

            if (idx < 0 || idx >= kNumHotCues || out.cues[idx].valid)
            {
                idx = -1;
                for (int k = 0; k < kNumHotCues; ++k)
                {
                    if (! out.cues[k].valid)
                    {
                        idx = k;
                        break;
                    }
                }
                if (idx < 0)
                    continue;
            }

            // timestamp in seconds
            double timeSec = 0.0;
            bool haveTime = false;
            for (const char* tk : { "time_sec", "timeSec", "time", "position_sec", "pos_sec", "start_sec", "sec", "t" })
            {
                double n = 0.0;
                if (readNumber (cueObj->getProperty (tk), n))
                {
                    timeSec = n;
                    haveTime = true;
                    break;
                }
            }
            if (! haveTime || timeSec < 0.0)
                continue;

            juce::String name;
            for (const char* nk : { "name", "label", "title" })
            {
                const juce::var nv = cueObj->getProperty (nk);
                if (nv.isString() && nv.toString().trim().isNotEmpty())
                {
                    name = nv.toString().trim();
                    break;
                }
            }

            out.cues[idx].valid = true;
            out.cues[idx].timeSec = timeSec;
            out.cues[idx].name = name;
            autoIndex = idx + 1;
        }
    }

    out.numCuesValid = 0;
    for (int k = 0; k < kNumHotCues; ++k)
        if (out.cues[k].valid)
            ++out.numCuesValid;

    out.ok = (out.numCuesValid > 0) || out.hasBpm;
    if (! out.ok)
        out.error = "JSON contains neither bpm nor hot_cues";

    return out;
}

bool BattleDJAudioProcessor::importBlueprintFile (const juce::File& file, juce::String& errorOut)
{
    if (! file.existsAsFile())
    {
        errorOut = "File not found: " + file.getFullPathName();
        return false;
    }

    const juce::String text = file.loadFileAsString();
    if (text.isEmpty())
    {
        errorOut = "Empty JSON file";
        return false;
    }

    const BattleDJBlueprint bp = parseBlueprintJson (text);
    if (! bp.ok)
    {
        errorOut = bp.error.isNotEmpty() ? bp.error : juce::String ("Invalid blueprint JSON");
        return false;
    }

    if (bp.hasBpm)
        setParamPlain ("manualBpm", (float) juce::jlimit (40.0, 220.0, bp.bpm));

    for (int i = 0; i < kNumHotCues; ++i)
    {
        if (bp.cues[i].valid)
        {
            hotCueSec[i].store (juce::jlimit (0.0, kMaxLoadedSeconds, bp.cues[i].timeSec), std::memory_order_relaxed);
            hotCueName[i] = bp.cues[i].name.isNotEmpty() ? bp.cues[i].name
                                                         : ("CUE " + juce::String (i + 1));
        }
        else
        {
            hotCueSec[i].store (-1.0, std::memory_order_relaxed);
            hotCueName[i] = {};
        }
    }

    blueprintLabel = file.getFileNameWithoutExtension();

    if (bp.cues[0].valid)
        pendingCueJump.store (0, std::memory_order_relaxed);

    libraryVersion.fetch_add (1, std::memory_order_relaxed);

    juce::String msg = "Imported " + juce::String (bp.numCuesValid) + " hot cues";
    if (bp.hasBpm)
        msg += "  ·  " + juce::String (bp.bpm, 1) + " BPM";
    if (bp.cues[0].valid)
        msg += "  →  Deck B anchor at C1";
    statusMessage = msg;

    errorOut.clear();
    return true;
}

//==============================================================================
// Hot cue helpers (message thread)
void BattleDJAudioProcessor::setHotCueFromDeckBPosition (int index)
{
    if (index < 0 || index >= kNumHotCues)
        return;

    const double sec = juce::jlimit (0.0, kMaxLoadedSeconds, (double) deckBPositionSec.load (std::memory_order_relaxed));
    hotCueSec[index].store (sec, std::memory_order_relaxed);
    if (hotCueName[index].isEmpty())
        hotCueName[index] = "CUE " + juce::String (index + 1);

    statusMessage = "C" + juce::String (index + 1) + " set @ " + juce::String (sec, 3) + " s";
    libraryVersion.fetch_add (1, std::memory_order_relaxed);
}

void BattleDJAudioProcessor::clearHotCue (int index)
{
    if (index < 0 || index >= kNumHotCues)
        return;

    hotCueSec[index].store (-1.0, std::memory_order_relaxed);
    hotCueName[index] = {};
    libraryVersion.fetch_add (1, std::memory_order_relaxed);
}

juce::String BattleDJAudioProcessor::getHotCueName (int index) const
{
    if (index < 0 || index >= kNumHotCues)
        return {};
    return hotCueName[index];
}

bool BattleDJAudioProcessor::isHotCueSet (int index) const
{
    if (index < 0 || index >= kNumHotCues)
        return false;
    return hotCueSec[index].load (std::memory_order_relaxed) >= 0.0;
}

double BattleDJAudioProcessor::getHotCueSec (int index) const
{
    if (index < 0 || index >= kNumHotCues)
        return -1.0;
    return hotCueSec[index].load (std::memory_order_relaxed);
}

//==============================================================================
juce::AudioProcessorEditor* BattleDJAudioProcessor::createEditor()
{
    return new BattleDJAudioProcessorEditor (*this);
}

//==============================================================================
// Plugin factory entry point
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BattleDJAudioProcessor();
}
