#pragma once
#ifndef TAPE_DECK_MODULE_H
#define TAPE_DECK_MODULE_H

#include "base_effect_module.h"
#include "daisysp.h"
#include "../Util/tape_modulator.h"
#include <stdint.h>
#include <cmath>

using namespace daisysp;

namespace bkshepherd {

class TapeDeckModule : public BaseEffectModule {
  public:
    enum Param {
        DRIVE = 0,
        TONE,
        VOLUME,
        VOICE, // 0 = Classic, 1 = Cassette
        // Doubletracker Params
        LAG_TIME,
        BLEND,
        WOBBLE,
        DT_TOGGLE,  // 0 = Sum, 1 = Invert
        TAPE_SPEED, // 0 = 15 ips (TS3 Down), 1 = 7.5 ips (TS3 Up)
        DELAY_MODE, // 0 = Tape Deck (TS4 Down), 1 = Tape Delay (TS4 Up)
        PARAM_COUNT
    };

    enum class TapeStopMode {
        Bypass = 0,
        Stop,
        Start
    };

    TapeDeckModule();
    ~TapeDeckModule();

    void Init(float sample_rate) override;
    void ParameterChanged(int parameter_id) override;
    void ProcessMono(float in) override;
    void ProcessStereo(float inL, float inR) override;
    float GetBrightnessForLED(int led_id) const override;
    void SetEnabled(bool isEnabled) override;
    void AlternateFootswitchPressed() override;

    // Custom dual-footswitch & mode handlers called from guitar_pedal.cpp
    bool IsDelayMode() const { return GetParameterAsBinnedValue(DELAY_MODE) == 2; }
    bool IsVintageSpeed() const { return GetParameterAsBinnedValue(TAPE_SPEED) == 2; }
    bool IsEitherModuleEnabled() const {
        return m_satEnabled || m_dtEnabled || m_satMix > 0.0f || m_dtMix > 0.0f ||
               m_tsCurrent.mode != TapeStopMode::Bypass ||
               m_tsCurrent.counter <= m_tsCurrent.crossfadeLength;
    }
    void ProcessDualFootswitches(bool fs1Pressed, bool fs1Rising, bool fs1Falling, float fs1HeldMs,
                                 bool fs2Pressed, bool fs2Rising, bool fs2Falling, float fs2HeldMs);

   private:
    bool m_dtEnabled = false;
    bool m_satEnabled = false;
    float m_satMix = 0.0f;
    float m_dtMix = 0.0f;
    float m_fadeStep = 0.0014f;

    // Mode transition tracking (prevents delay-pointer warble when toggling TS4)
    bool m_prevDelayMode = false;

    // Momentary Auto-Flange state (FS2 Hold in Tape Deck Mode)
    bool m_autoFlangeHeld = false;
    bool m_dtWasEnabledBeforeFlange = false;
    float m_autoFlangeMix = 0.0f;
    float m_autoFlangePhase = 0.0f;

// Momentary Master Tape Stop state (FS1 Hold in Tape Deck Mode, ported from cgo::dsp::TapeStop)
    struct TapeStopVoice {
        TapeStopMode mode = TapeStopMode::Bypass;
        int counter = 0;
        int length = 0;
        int fadeLength = 0;
        int crossfadeLength = 0;
        double delay = 0.0;
        double curve = 0.0;
    };

    bool m_tapeStopHeld = false;
    TapeStopVoice m_tsCurrent;
    TapeStopVoice m_tsPrev;
    int m_tsSlowdownSamples = 0;
    int m_tsSpeedupSamples = 0;
    int m_tsFadeSamples = 0;
    int m_tsCrossfadeSamples = 0;
    float m_leftLedBrightness = 0.0f;
    float m_rightLedBrightness = 0.0f;

    // Shadow parameters so Delay Mode Pots 1-4 don't overwrite Tape Deck Pots 1-4
    float m_driveVal = 0.5f;
    float m_toneVal = 0.5f;
    float m_volumeVal = 0.5f;
    float m_lagTimeVal = 0.5f;

    float m_delayWearVal = 0.35f;   // Pot 2 in Delay Mode (0.0 = New Tape, 1.0 = Worn Loop)
    float m_delayDivVal = 0.0f;     // Pot 1 in Delay Mode (1/4, 1/8, Dotted 8th, Triplet)
    float m_delayRepeatsVal = 0.4f; // Pot 3 in Delay Mode
    float m_delayTimeVal = 0.4f;    // Pot 4 in Delay Mode

    // Tap tempo & footswitch state tracking
    bool m_useTapTempo = false;
    float m_tapDelayMs = 400.0f;
    uint32_t m_lastTapTimeMs = 0;
    bool m_fs1HoldDisableHandled = false;
    bool m_fs2HoldInfiniteActive = false;
    bool m_bothHoldBypassed = false;
    float m_ledBlinkPhase = 0.0f;

    // Tape Saturation Pre-Emphasis, De-Emphasis & DC Blocker States
    float m_preHpStateL = 0.0f;
    float m_preEmpLpStateL = 0.0f;
    float m_deEmpLpStateL = 0.0f;
    float m_satDcStateL = 0.0f;
    float m_preEmpAlpha = 0.2f;
    float m_deEmpAlpha = 0.12f;

    // Klon-style Active High-Shelf Tone Filter (Saturation)
    float m_toneLpStateL = 0.0f;
    float m_toneLpStateR = 0.0f;
    float m_toneAlpha = 0.2f;
    float m_toneHighGain = 1.0f;

    // Playhead Physics Filters (Head Bump Peaking + Spacing/Gap Loss Lowpass)
    daisysp::Svf m_headBumpFilterL;
    daisysp::Svf m_headBumpFilterR;
    float m_playLossStateL = 0.0f;
    float m_playLossStateR = 0.0f;
    float m_playLossAlpha = 0.5f;
    float m_headBumpGain = 0.2f;

    // 2x Oversampling Anti-Aliasing Filter States (Butterworth 2-pole at 96kHz)
    float m_osUpZ1 = 0.0f, m_osUpZ2 = 0.0f;
    float m_osDownZ1 = 0.0f, m_osDownZ2 = 0.0f;
    float m_osB0 = 0.0f, m_osB1 = 0.0f, m_osB2 = 0.0f, m_osA1 = 0.0f, m_osA2 = 0.0f;
    float m_osPrevInL = 0.0f;

    // Tape Wear & DC Blocker Filter states (Tape Delay feedback loop)
    float m_fbLpStateL = 0.0f;
    float m_fbHpStateL = 0.0f;
    float m_fbDcStateL = 0.0f;
    float m_fbDropoutEnv = 1.0f;

    // Cassette ALC Compressors & Dropout PRNG
    daisysp::Compressor m_alcCompressorL;
    daisysp::Compressor m_alcCompressorR;
    uint32_t m_noiseSeed = 22222u;

    float m_currentLagSamples = 0.0f;
    float m_M_n1_L = 0.0f;

    TapeModulator m_tapeMod;

    void UpdateToneFilterCoefficients();
    void UpdatePlayheadFilters();
    void InitOversamplingFilter(float os_sample_rate);
    inline float ProcessBiquad(float in, float &z1, float &z2) const {
        float out = m_osB0 * in + z1;
        z1 = m_osB1 * in - m_osA1 * out + z2;
        z2 = m_osB2 * in - m_osA2 * out;
        return out;
    }

    // Unconditionally Stable AC-Biased Anhysteretic Helpers
    static inline float SanitizeSample(float x);
    static inline float FastTanh(float x);
    static inline float LangevinNormalized(float x);
    float StepTapeMagnetization(float in, float drive, float asymBias);

    void SetTapeStopMode(TapeStopMode nextMode);
    float ProcessTapeStopVoice(float dryIn, TapeStopVoice &v);
    static float ReadHermite4(const daisysp::DelayLine<float, 48000> &dl, float delaySamples);
};

} // namespace bkshepherd
#endif