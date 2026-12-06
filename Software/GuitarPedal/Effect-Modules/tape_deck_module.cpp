#include "tape_deck_module.h"
#include <algorithm>
#include <array>
#include <cstring>

using namespace bkshepherd;

daisysp::DelayLine<float, 48000> DSY_SDRAM_BSS dt_lagDeckL;
daisysp::DelayLine<float, 48000> DSY_SDRAM_BSS dt_lagDeckR;
daisysp::DelayLine<float, 48000> DSY_SDRAM_BSS dt_refDeckL;
daisysp::DelayLine<float, 48000> DSY_SDRAM_BSS dt_refDeckR;

static const char *s_voiceNames[2] = {"Classic", "Cassette"};
static const char *s_dtToggleNames[2] = {"Sum", "Invert"};
static const char *s_delayModeNames[2] = {"Deck", "Delay"};
static const char *s_tapeSpeedNames[2] = {"15 ips", "7.5 ips"};

static const auto s_metaData = [] {
    std::array<ParameterMetaData, TapeDeckModule::PARAM_COUNT> params{};
    params[TapeDeckModule::DRIVE] = {
        name : "Drive",
        valueType : ParameterValueType::Float,
        valueBinCount : 0,
        defaultValue : {.float_value = 0.5f},
        knobMapping : 0,
        midiCCMapping : 14
    };
    params[TapeDeckModule::TONE] = {
        name : "Tone",
        valueType : ParameterValueType::Float,
        valueBinCount : 0,
        defaultValue : {.float_value = 0.5f},
        knobMapping : 1,
        midiCCMapping : 15
    };
    params[TapeDeckModule::VOLUME] = {
        name : "Volume",
        valueType : ParameterValueType::Float,
        valueBinCount : 0,
        defaultValue : {.float_value = 0.5f},
        knobMapping : 2,
        midiCCMapping : 16
    };
    params[TapeDeckModule::VOICE] = {
        name : "Voice",
        valueType : ParameterValueType::Binned,
        valueBinCount : 2,
        valueBinNames : s_voiceNames,
        defaultValue : {.uint_value = 0}, // 0 = Classic, 1 = Cassette
        knobMapping : -1,
        midiCCMapping : 17,
        toggleMapping : 3 // Terrarium Switch 3 (D9) -> TS2
    };
    params[TapeDeckModule::LAG_TIME] = {
        name : "Lag Time",
        valueType : ParameterValueType::Float,
        valueBinCount : 0,
        defaultValue : {.float_value = 0.5f},
        knobMapping : 3,
        midiCCMapping : 18
    };
    params[TapeDeckModule::BLEND] = {
        name : "Blend / Mix",
        valueType : ParameterValueType::Float,
        valueBinCount : 0,
        defaultValue : {.float_value = 0.5f},
        knobMapping : 4,
        midiCCMapping : 19
    };
    params[TapeDeckModule::WOBBLE] = {
        name : "Wobble",
        valueType : ParameterValueType::Float,
        valueBinCount : 0,
        defaultValue : {.float_value = 0.5f},
        knobMapping : 5,
        midiCCMapping : 20
    };
    params[TapeDeckModule::DT_TOGGLE] = {
        name : "Doubletracker Toggle",
        valueType : ParameterValueType::Binned,
        valueBinCount : 2,
        valueBinNames : s_dtToggleNames,
        defaultValue : {.uint_value = 0}, // 0 = Sum, 1 = Invert
        knobMapping : -1,
        midiCCMapping : 21,
        toggleMapping : 2 // Terrarium Switch 2 (D10) -> TS1
    };
    params[TapeDeckModule::TAPE_SPEED] = {
        name : "Tape Speed",
        valueType : ParameterValueType::Binned,
        valueBinCount : 2,
        valueBinNames : s_tapeSpeedNames,
        defaultValue : {.uint_value = 0}, // 0 = 15 ips, 1 = 7.5 ips
        knobMapping : -1,
        midiCCMapping : 22,
        toggleMapping : 4 // Terrarium Switch 4 (D8) -> TS3
    };
    params[TapeDeckModule::DELAY_MODE] = {
        name : "Delay Mode",
        valueType : ParameterValueType::Binned,
        valueBinCount : 2,
        valueBinNames : s_delayModeNames,
        defaultValue : {.uint_value = 0}, // 0 = Tape Deck, 1 = Tape Delay
        knobMapping : -1,
        midiCCMapping : 23,
        toggleMapping : 5 // Terrarium Switch 5 (D7) -> TS4
    };
    return params;
}();

TapeDeckModule::TapeDeckModule() : BaseEffectModule() {
    m_name = "Tape Deck";
    m_paramMetaData = s_metaData.data();
    this->InitParams(static_cast<int>(s_metaData.size()));
}

TapeDeckModule::~TapeDeckModule() {}

void TapeDeckModule::Init(float sample_rate) {
    BaseEffectModule::Init(sample_rate);

    m_preHpStateL = 0.0f;
    m_preEmpLpStateL = 0.0f;
    m_deEmpLpStateL = 0.0f;
    m_satDcStateL = 0.0f;

    // Exact-inverse tape pre-emphasis (1800 Hz, 1.8x boost) and de-emphasis (1000 Hz)
    m_preEmpAlpha = 1.0f - std::exp(-2.0f * 3.14159265f * 1800.0f / sample_rate);
    m_deEmpAlpha = 1.0f - std::exp(-2.0f * 3.14159265f * 1000.0f / sample_rate);

    m_toneLpStateL = 0.0f;
    m_toneLpStateR = 0.0f;
    m_playLossStateL = 0.0f;
    m_playLossStateR = 0.0f;
    m_fbLpStateL = 0.0f;
    m_fbHpStateL = 0.0f;
    m_fbDcStateL = 0.0f;
    m_fbDropoutEnv = 1.0f;

    m_prevDelayMode = false;
    m_autoFlangeHeld = false;
    m_dtWasEnabledBeforeFlange = false;
    m_autoFlangeMix = 0.0f;
    m_autoFlangePhase = 0.0f;

    m_tapeStopHeld = false;
    m_tsSlowdownSamples = static_cast<int>(0.85f * sample_rate);   // 850ms brake
    m_tsSpeedupSamples = static_cast<int>(1.20f * sample_rate);    // 1200ms smooth motor spin-up
    m_tsFadeSamples = static_cast<int>(0.025f * sample_rate);      // 25ms endpoint fade
    m_tsCrossfadeSamples = static_cast<int>(0.120f * sample_rate); // 120ms crossfade eliminates mid-brake release dip
    m_tsCurrent = {};
    m_tsPrev = {};
    m_leftLedBrightness = 0.0f;
    m_rightLedBrightness = 0.0f;

    m_M_n1_L = 0.0f;
    m_osPrevInL = 0.0f;
    m_osUpZ1 = m_osUpZ2 = 0.0f;
    m_osDownZ1 = m_osDownZ2 = 0.0f;

    // Initialize Playhead Head-Bump Resonant Filters
    m_headBumpFilterL.Init(sample_rate);
    m_headBumpFilterL.SetRes(0.35f);
    m_headBumpFilterL.SetDrive(0.0f);

    m_headBumpFilterR.Init(sample_rate);
    m_headBumpFilterR.SetRes(0.35f);
    m_headBumpFilterR.SetDrive(0.0f);

    // Initialize 2x Oversampling Anti-Aliasing Biquad (running at 2 * sample_rate = 96 kHz)
    InitOversamplingFilter(sample_rate * 2.0f);

    // Initialize Cassette ALC (AutoMakeup disabled so decaying tails aren't boosted +15dB)
    m_alcCompressorL.Init(sample_rate);
    m_alcCompressorL.AutoMakeup(false);
    m_alcCompressorL.SetThreshold(-16.0f);
    m_alcCompressorL.SetRatio(3.0f);
    m_alcCompressorL.SetAttack(0.01f);
    m_alcCompressorL.SetRelease(0.4f);

    m_alcCompressorR.Init(sample_rate);
    m_alcCompressorR.AutoMakeup(false);
    m_alcCompressorR.SetThreshold(-16.0f);
    m_alcCompressorR.SetRatio(3.0f);
    m_alcCompressorR.SetAttack(0.01f);
    m_alcCompressorR.SetRelease(0.4f);

    m_tapeMod.Init(sample_rate);
    dt_lagDeckL.Init();
    dt_lagDeckR.Init();
    dt_refDeckL.Init();
    dt_refDeckR.Init();

    m_currentLagSamples = 2.0f * (sample_rate / 1000.0f);
    m_fadeStep = 1.0f / (0.015f * sample_rate);

    UpdateToneFilterCoefficients();
    UpdatePlayheadFilters();
}

void TapeDeckModule::InitOversamplingFilter(float os_sample_rate) {
    const float fc = 19500.0f;
    const float w0 = 2.0f * 3.14159265f * fc / os_sample_rate;
    const float cosw0 = std::cos(w0);
    const float sinw0 = std::sin(w0);
    const float alpha = sinw0 / 1.41421356f;

    const float a0 = 1.0f + alpha;
    m_osB0 = ((1.0f - cosw0) * 0.5f) / a0;
    m_osB1 = (1.0f - cosw0) / a0;
    m_osB2 = m_osB0;
    m_osA1 = (-2.0f * cosw0) / a0;
    m_osA2 = (1.0f - alpha) / a0;
}

void TapeDeckModule::UpdatePlayheadFilters() {
    float sampleRate = GetSampleRate();
    if (sampleRate <= 0.0f)
        sampleRate = 48000.0f;

    bool vintage75Ips = IsVintageSpeed();

    float bumpFreq = vintage75Ips ? 105.0f : 62.0f;
    m_headBumpGain = vintage75Ips ? 0.28f : 0.14f;
    m_headBumpFilterL.SetFreq(bumpFreq);
    m_headBumpFilterR.SetFreq(bumpFreq);

    float lossCutoff = vintage75Ips ? 7500.0f : 14500.0f;
    m_playLossAlpha = 1.0f - std::exp(-2.0f * 3.14159265f * lossCutoff / sampleRate);
}

void TapeDeckModule::UpdateToneFilterCoefficients() {
    float sampleRate = GetSampleRate();
    if (sampleRate <= 0.0f)
        sampleRate = 48000.0f;

    float cutoffFreq = 1200.0f;
    m_toneAlpha = 1.0f - std::exp(-2.0f * 3.14159265f * cutoffFreq / sampleRate);

    float gainDb = (m_toneVal < 0.5f) ? ((m_toneVal - 0.5f) * 24.0f)  // -12 dB at 0.0, 0 dB at 0.5
                                      : ((m_toneVal - 0.5f) * 28.0f); // 0 dB at 0.5, +14 dB at 1.0

    m_toneHighGain = std::pow(10.0f, gainDb / 20.0f);
}

void TapeDeckModule::ParameterChanged(int parameter_id) {
    float val = GetParameterAsFloat(parameter_id);

    if (parameter_id == TAPE_SPEED) {
        UpdatePlayheadFilters();
        return;
    }

    if (IsDelayMode()) {
        if (parameter_id == DRIVE) {
            m_delayDivVal = val; // Pot 1 -> Subdivision (1/4, 1/8, Dotted 8th, Triplet)
        } else if (parameter_id == TONE) {
            m_delayWearVal = val; // Pot 2 -> Tape Wear
        } else if (parameter_id == VOLUME) {
            m_delayRepeatsVal = val; // Pot 3 -> Repeats
        } else if (parameter_id == LAG_TIME) {
            m_delayTimeVal = val; // Pot 4 -> Delay Time
            m_useTapTempo = false;
        }
    } else {
        if (parameter_id == DRIVE) {
            m_driveVal = val;
        } else if (parameter_id == TONE) {
            m_toneVal = val;
            UpdateToneFilterCoefficients();
        } else if (parameter_id == VOLUME) {
            m_volumeVal = val;
        } else if (parameter_id == LAG_TIME) {
            m_lagTimeVal = val;
        }
    }
}

void TapeDeckModule::SetEnabled(bool isEnabled) {
    BaseEffectModule::SetEnabled(isEnabled);
    m_dtEnabled = isEnabled;
}

void TapeDeckModule::AlternateFootswitchPressed() { m_satEnabled = !m_satEnabled; }

void TapeDeckModule::ProcessDualFootswitches(bool fs1Pressed, bool fs1Rising, bool fs1Falling, float fs1HeldMs, bool fs2Pressed,
                                             bool fs2Rising, bool fs2Falling, float fs2HeldMs) {
    // --- STANDARD TAPE DECK MODE (TS4 Down) ---
    if (!IsDelayMode()) {
        m_fs1HoldDisableHandled = false;
        m_fs2HoldInfiniteActive = false;
        m_bothHoldBypassed = false;

        // FS1 (Left): Quick tap toggles Saturation; Hold (>= 250ms) engages Master Tape Stop
        if (fs1Rising) {
            m_tapeStopHeld = false;
        }
        if (fs1Pressed && fs1HeldMs >= 250.0f && !m_tapeStopHeld) {
            m_tapeStopHeld = true;
            SetTapeStopMode(TapeStopMode::Stop);
        }
        if (fs1Falling) {
            if (m_tapeStopHeld) {
                m_tapeStopHeld = false;
                SetTapeStopMode(TapeStopMode::Start);
            } else {
                AlternateFootswitchPressed();
            }
        }

        // FS2 (Right): Quick tap toggles Doubletracker; Hold (>= 250ms) engages Auto-Flange
        if (fs2Rising) {
            m_dtWasEnabledBeforeFlange = m_dtEnabled;
            m_autoFlangeHeld = false;
        }

        if (fs2Pressed && fs2HeldMs >= 250.0f && !m_autoFlangeHeld) {
            m_autoFlangeHeld = true;
            if (!m_dtEnabled) {
                SetEnabled(true);
            }
        }

        if (fs2Falling) {
            if (m_autoFlangeHeld) {
                m_autoFlangeHeld = false;
                if (!m_dtWasEnabledBeforeFlange) {
                    SetEnabled(false);
                }
            } else {
                SetEnabled(!m_dtEnabled);
            }
        }
        return;
    }

    // --- TAPE DELAY MODE (TS4 Up) ---
    m_autoFlangeHeld = false;
    if (m_tapeStopHeld || m_tsCurrent.mode != TapeStopMode::Bypass) {
        m_tapeStopHeld = false;
        SetTapeStopMode(TapeStopMode::Bypass);
    }

    // 1. Holding BOTH FS1 + FS2 (> 700ms) disables both Saturation and Delay
    if (fs1Pressed && fs2Pressed && fs1HeldMs > 700.0f && fs2HeldMs > 700.0f) {
        if (!m_bothHoldBypassed) {
            m_satEnabled = false;
            SetEnabled(false);
            m_fs2HoldInfiniteActive = false;
            m_bothHoldBypassed = true;
            m_fs1HoldDisableHandled = true;
        }
        return;
    }

    if (!fs1Pressed && !fs2Pressed) {
        m_bothHoldBypassed = false;
    }

    if (m_bothHoldBypassed) {
        return;
    }

    // 2. FS1 (Left): Tap toggles Saturation; Hold (> 700ms) disables Delay
    if (fs1Pressed && fs1HeldMs > 700.0f && !m_fs1HoldDisableHandled) {
        SetEnabled(false);
        m_fs1HoldDisableHandled = true;
    }
    if (fs1Falling) {
        if (m_fs1HoldDisableHandled) {
            m_fs1HoldDisableHandled = false;
        } else {
            m_satEnabled = !m_satEnabled;
        }
    }

    // 3. FS2 (Right): Tap sets Tap Tempo (and enables delay if off); Hold (> 400ms) triggers Infinite Repeats
    if (fs2Rising) {
        m_fs2HoldInfiniteActive = false;
        uint32_t nowMs = daisy::System::GetNow();

        if (!m_dtEnabled) {
            SetEnabled(true);
            m_lastTapTimeMs = nowMs;
        } else {
            uint32_t deltaMs = nowMs - m_lastTapTimeMs;
            if (m_lastTapTimeMs > 0 && deltaMs >= 60 && deltaMs <= 1500) {
                m_tapDelayMs = static_cast<float>(deltaMs);
                m_useTapTempo = true;
            }
            m_lastTapTimeMs = nowMs;
        }
    }

    if (fs2Pressed && fs2HeldMs > 400.0f) {
        m_fs2HoldInfiniteActive = true;
    }
    if (fs2Falling) {
        m_fs2HoldInfiniteActive = false;
    }
}

inline float TapeDeckModule::SanitizeSample(float x) {
    uint32_t bits = 0;
    std::memcpy(&bits, &x, sizeof(uint32_t));
    if ((bits & 0x7F800000u) == 0x7F800000u) {
        return 0.0f;
    }
    if (x > 4.0f)
        return 4.0f;
    if (x < -4.0f)
        return -4.0f;
    return x;
}

inline float TapeDeckModule::FastTanh(float x) { return tanhf(x); }

inline float TapeDeckModule::LangevinNormalized(float x) {
    float u = 3.0f * x;
    if (u > 60.0f)
        u = 60.0f;
    if (u < -60.0f)
        u = -60.0f;

    float absU = std::abs(u);
    if (absU < 0.15f) {
        const float u2 = u * u;
        return u * (0.33333333f - u2 * (0.02222222f - u2 * 0.00211640f));
    }
    if (absU >= 10.0f) {
        return ((u > 0.0f) ? 1.0f : -1.0f) - (1.0f / u);
    }
    return (1.0f / tanhf(u)) - (1.0f / u);
}

float TapeDeckModule::StepTapeMagnetization(float in, float drive, float asymBias) {
    float q = (in * drive) + asymBias + (0.06f * m_M_n1_L);
    float m = LangevinNormalized(q);
    m_M_n1_L += 0.35f * (m - m_M_n1_L);
    return m - LangevinNormalized(asymBias);
}

float TapeDeckModule::ReadHermite4(const daisysp::DelayLine<float, 48000> &dl, float delaySamples) {
    if (delaySamples < 2.0f)
        delaySamples = 2.0f;
    if (delaySamples > 47996.0f)
        delaySamples = 47996.0f;

    int idx = static_cast<int>(delaySamples);
    float frac = delaySamples - static_cast<float>(idx);

    float xm1 = dl.Read(idx - 1);
    float x0 = dl.Read(idx);
    float x1 = dl.Read(idx + 1);
    float x2 = dl.Read(idx + 2);

    float c = (x1 - xm1) * 0.5f;
    float v = x0 - x1;
    float w = c + v;
    float a = w + v + (x2 - x0) * 0.5f;
    float b_neg = w + a;

    return ((((a * frac) - b_neg) * frac + c) * frac + x0);
}

void TapeDeckModule::SetTapeStopMode(TapeStopMode nextMode) {
    m_tsPrev = m_tsCurrent;
    m_tsCurrent.mode = nextMode;
    m_tsCurrent.counter = 0;
    m_tsCurrent.delay = 0.0;

    if (nextMode == TapeStopMode::Bypass) {
        m_tsCurrent.length = m_tsCrossfadeSamples;
        m_tsCurrent.curve = 0.0;
    } else if (nextMode == TapeStopMode::Stop) {
        m_tsCurrent.length = m_tsSlowdownSamples;
        m_tsCurrent.curve = 0.25; // Heavy flywheel inertia (gentle initial drag, deep final plunge)
    } else {
        m_tsCurrent.length = m_tsSpeedupSamples;
        m_tsCurrent.curve = -0.25; // Matching motor spin-up inertia (0x -> 1x pitch rise)
    }

    m_tsCurrent.fadeLength = std::min(m_tsCurrent.length, m_tsFadeSamples);
    m_tsCurrent.crossfadeLength = std::min(m_tsCurrent.length, m_tsCrossfadeSamples);
}

float TapeDeckModule::ProcessTapeStopVoice(float dryIn, TapeStopVoice &v) {
    if (v.mode == TapeStopMode::Bypass) {
        if (v.counter < v.length)
            ++v.counter;
        return dryIn;
    }

    // Once Stop finishes, hold silence cleanly while FS1 remains pressed
    if (v.mode == TapeStopMode::Stop && v.counter >= v.length) {
        return 0.0f;
    }

    if (v.counter < v.length) {
        double pos = static_cast<double>(v.counter + 1) / static_cast<double>(v.length);
        // Curve::exponential equivalent: maps [0, 1] with inertia parameter curve in [-0.5, 0.5]
        double mapped = pos;
        if (std::abs(v.curve) > 1e-6) {
            double k = v.curve * 6.0;
            mapped = (std::exp(k * pos) - 1.0) / (std::exp(k) - 1.0);
        }

        v.delay += (v.mode == TapeStopMode::Stop) ? mapped : (1.0 - mapped);
    }

    int fadePos = (v.mode == TapeStopMode::Stop) ? (v.length - v.counter) : v.counter;
    float fadeGain = 1.0f;
    if (fadePos <= 0) {
        fadeGain = 0.0f;
    } else if (fadePos < v.fadeLength) {
        float norm = static_cast<float>(fadePos) / static_cast<float>(v.fadeLength);
        fadeGain = std::pow(norm, 2.5f);
    }

    float delayed = ReadHermite4(dt_refDeckR, static_cast<float>(v.delay) + 2.0f);

    if (v.counter < v.length) {
        ++v.counter;
    }

    return fadeGain * delayed;
}

void TapeDeckModule::ProcessMono(float in) {
    BaseEffectModule::ProcessMono(in);
    float signal = SanitizeSample(in);

    float sampleRate = GetSampleRate();
    if (sampleRate <= 0.0f)
        sampleRate = 48000.0f;
    bool vintage75Ips = IsVintageSpeed();
    bool delayMode = IsDelayMode();

    bool modeJustChanged = (delayMode != m_prevDelayMode);
    m_prevDelayMode = delayMode;
    if (modeJustChanged) {
        m_fbLpStateL = 0.0f;
        m_fbHpStateL = 0.0f;
        m_fbDcStateL = 0.0f;
    }

    // Smoothly ramp Auto-Flange virtual engineer envelope (~220ms engage, ~320ms release)
    float flangeTarget = (!delayMode && m_autoFlangeHeld) ? 1.0f : 0.0f;
    float flangeRate = (flangeTarget > m_autoFlangeMix) ? (1.0f / (0.22f * sampleRate)) : (1.0f / (0.32f * sampleRate));
    if (m_autoFlangeMix < flangeTarget) {
        m_autoFlangeMix = std::min(flangeTarget, m_autoFlangeMix + flangeRate);
    } else if (m_autoFlangeMix > flangeTarget) {
        m_autoFlangeMix = std::max(flangeTarget, m_autoFlangeMix - flangeRate);
    }

    // Shared FBM Wow & Flutter Tape Speed Modulation
    float wobbleKnob = GetParameterAsFloat(WOBBLE);
    float speedScale = vintage75Ips ? 1.45f : 1.0f;

    float sweepDepthMs =
        delayMode ? ((0.3f + (powf(wobbleKnob, 2.0f) * 6.0f)) * speedScale) : ((1.5f + (powf(wobbleKnob, 2.0f) * 10.0f)) * speedScale);

    float wowRate = (0.5f + (wobbleKnob * 2.0f)) * (vintage75Ips ? 0.75f : 1.0f);
    float flutterRate = (2.0f + (wobbleKnob * 5.0f)) * (vintage75Ips ? 0.75f : 1.0f);
    float speedVariation = m_tapeMod.GetTapeSpeed(wowRate, flutterRate, 1.0f, 0.5f);

    // --- 1. SMOOTH SATURATION RAMP & AC-BIASED ANHYSTERETIC TAPE MODEL ---
    float satTarget = m_satEnabled ? 1.0f : 0.0f;
    if (m_satMix < satTarget) {
        m_satMix = std::min(satTarget, m_satMix + m_fadeStep);
    } else if (m_satMix > satTarget) {
        m_satMix = std::max(satTarget, m_satMix - m_fadeStep);
    }

    if (m_satMix > 0.0f) {
        float drySat = signal;
        int voice = GetParameterAsBinnedValue(VOICE) - 1; // 0 = Classic, 1 = Cassette

        float drive = 0.20f * powf(36.0f, m_driveVal);
        float driveMakeup = (drive <= 1.0f) ? (1.0f / drive) : (1.0f / powf(drive, 0.38f));
        float volume = (m_volumeVal * 2.0f) * driveMakeup;

        float hpCutoff = (voice == 1) ? 85.0f : 38.0f;
        float hpAlpha = 1.0f - std::exp(-2.0f * 3.14159265f * hpCutoff / sampleRate);
        m_preHpStateL += hpAlpha * (drySat - m_preHpStateL);
        float preSat = drySat - m_preHpStateL;

        float asymBias = 0.03f;
        if (voice == 1) {
            preSat = m_alcCompressorL.Process(preSat) * 1.35f;
            asymBias = 0.11f + (m_driveVal * 0.08f);
        }

        const float kPreBoost = 1.8f;
        m_preEmpLpStateL += m_preEmpAlpha * (preSat - m_preEmpLpStateL);
        float preEmp = preSat + (kPreBoost - 1.0f) * (preSat - m_preEmpLpStateL);

        float midSample = 0.5f * (m_osPrevInL + preEmp);
        m_osPrevInL = preEmp;

        float up1 = ProcessBiquad(midSample, m_osUpZ1, m_osUpZ2);
        float mag1 = StepTapeMagnetization(up1, drive, asymBias);
        if (voice == 1) {
            float casDrive = 1.0f + (m_driveVal * 0.6f);
            mag1 = tanhf(mag1 * casDrive) / casDrive;
        }
        ProcessBiquad(mag1, m_osDownZ1, m_osDownZ2);

        float up2 = ProcessBiquad(preEmp, m_osUpZ1, m_osUpZ2);
        float mag2 = StepTapeMagnetization(up2, drive, asymBias);
        if (voice == 1) {
            float casDrive = 1.0f + (m_driveVal * 0.6f);
            mag2 = tanhf(mag2 * casDrive) / casDrive;
        }
        float wetSat = ProcessBiquad(mag2, m_osDownZ1, m_osDownZ2);

        const float kInvBoost = 1.0f / kPreBoost;
        m_deEmpLpStateL += m_deEmpAlpha * (wetSat - m_deEmpLpStateL);
        wetSat = (kInvBoost * wetSat) + ((1.0f - kInvBoost) * m_deEmpLpStateL);

        float dcAlpha = 1.0f - std::exp(-2.0f * 3.14159265f * 15.0f / sampleRate);
        m_satDcStateL += dcAlpha * (wetSat - m_satDcStateL);
        wetSat -= m_satDcStateL;

        wetSat = SanitizeSample(wetSat);
        m_headBumpFilterL.Process(wetSat);
        wetSat += SanitizeSample(m_headBumpFilterL.Band()) * m_headBumpGain;

        m_playLossStateL += m_playLossAlpha * (wetSat - m_playLossStateL);
        wetSat = m_playLossStateL;

        float velocityAm = 1.0f + (speedVariation * (0.015f + wobbleKnob * 0.045f));
        wetSat *= velocityAm;

        m_toneLpStateL += m_toneAlpha * (wetSat - m_toneLpStateL);
        float lowBand = m_toneLpStateL;
        float highBand = wetSat - lowBand;
        wetSat = lowBand + (highBand * m_toneHighGain);

        wetSat = SanitizeSample(wetSat * volume);
        signal = drySat + (m_satMix * (wetSat - drySat));
    }

    // --- 2. DOUBLETRACKER / TAPE DELAY ENGINE ---
    float refSamples = 2.0f * (sampleRate / 1000.0f);
    float targetDelayMs = 0.0f;

    if (!delayMode) {
        // Controlled strictly by Pot 4 so Auto-Flange never pulls dt_lagDeckL's read pointer
        if (m_lagTimeVal <= 0.5f) {
            float t = m_lagTimeVal * 2.0f;
            targetDelayMs = -0.3f + (t * 3.3f);
        } else {
            float t = (m_lagTimeVal - 0.5f) * 2.0f;
            targetDelayMs = 3.0f * powf(500.0f / 3.0f, t);
        }
    } else {
        float baseMs = m_useTapTempo ? m_tapDelayMs : (50.0f * powf(1000.0f / 50.0f, m_delayTimeVal));

        // Pot 1 Subdivision: Quarter (1.0), Dotted 8th (0.75), Triplet (0.6667), 8th (0.5)
        float divMult = 1.0f;
        if (m_delayDivVal >= 0.25f && m_delayDivVal < 0.50f) {
            divMult = 0.75f;
        } else if (m_delayDivVal >= 0.50f && m_delayDivVal < 0.75f) {
            divMult = 0.6666667f;
        } else if (m_delayDivVal >= 0.75f) {
            divMult = 0.5f;
        }

        targetDelayMs = std::min(990.0f, baseMs * divMult);

        float periodSeconds = std::max(0.04f, targetDelayMs / 1000.0f);
        m_ledBlinkPhase += 1.0f / (periodSeconds * sampleRate);
        if (m_ledBlinkPhase >= 1.0f) {
            m_ledBlinkPhase -= 1.0f;
        }
    }

    float baseLagSamples =
        delayMode ? (targetDelayMs * (sampleRate / 1000.0f)) : (refSamples + (targetDelayMs * (sampleRate / 1000.0f)));
    float sweepSamples = sweepDepthMs * (sampleRate / 1000.0f);

    float modulatedLagSamples = baseLagSamples + (speedVariation * sweepSamples);
    if (modulatedLagSamples < 1.0f)
        modulatedLagSamples = 1.0f;
    if (modulatedLagSamples > 47999.0f)
        modulatedLagSamples = 47999.0f;

    if (modeJustChanged) {
        m_currentLagSamples = modulatedLagSamples;
    } else {
        float slewCoeff = delayMode ? 0.0005f : 0.0002f;
        daisysp::fonepole(m_currentLagSamples, modulatedLagSamples, slewCoeff);
    }

    // Dedicated, pre-primed Auto-Flange tap (dt_lagDeckR) sweeping continuously across zero
    const float autoFlangeRateHz = 0.32f;
    m_autoFlangePhase += autoFlangeRateHz / sampleRate;
    if (m_autoFlangePhase >= 1.0f) {
        m_autoFlangePhase -= 1.0f;
    }
    float flangeLfo = std::sin(m_autoFlangePhase * 6.2831853f);
    float autoFlangeLagMs = 0.90f + (flangeLfo * 1.25f);
    float autoFlangeSamples = std::max(1.0f, refSamples + (autoFlangeLagMs * (sampleRate / 1000.0f)));

    dt_refDeckL.SetDelay(refSamples);
    dt_lagDeckL.SetDelay(m_currentLagSamples);
    dt_lagDeckR.SetDelay(autoFlangeSamples);

    float dryRef = SanitizeSample(dt_refDeckL.Read());
    float wetLag = SanitizeSample(dt_lagDeckL.Read());
    float wetAutoFlange = SanitizeSample(dt_lagDeckR.Read());

    // Calculate feedback for Tape Delay Mode (Pot 2 = Tape Wear, Pot 3 = Repeats)
    float feedbackSignal = 0.0f;
    if (delayMode && (m_dtEnabled || m_dtMix > 0.0f)) {
        float wear = m_delayWearVal;

        float lpCutoff = 12000.0f * powf(1300.0f / 12000.0f, wear);
        float lpAlpha = 1.0f - std::exp(-2.0f * 3.14159265f * lpCutoff / sampleRate);
        m_fbLpStateL += lpAlpha * (wetLag - m_fbLpStateL);
        float wornSample = m_fbLpStateL;

        float hpCutoff = 30.0f + (wear * 95.0f);
        float hpAlpha = 1.0f - std::exp(-2.0f * 3.14159265f * hpCutoff / sampleRate);
        m_fbHpStateL += hpAlpha * (wornSample - m_fbHpStateL);
        float subBand = m_fbHpStateL;
        float midHighBand = wornSample - subBand;
        wornSample = midHighBand + (subBand * (0.35f * wear));

        if (wear > 0.35f) {
            m_noiseSeed = m_noiseSeed * 1664525u + 1013904223u;
            float rand01 = (m_noiseSeed >> 8) * 5.96046448e-8f;
            float wearIntensity = (wear - 0.35f) / 0.65f;
            float targetDropout = (rand01 < (0.0008f * wearIntensity)) ? (1.0f - (0.35f * wearIntensity)) : 1.0f;
            float envRate = (targetDropout < m_fbDropoutEnv) ? 0.02f : 0.0015f;
            m_fbDropoutEnv += envRate * (targetDropout - m_fbDropoutEnv);
            wornSample *= m_fbDropoutEnv;
        } else {
            m_fbDropoutEnv = 1.0f;
        }

        float dcAlpha = 1.0f - std::exp(-2.0f * 3.14159265f * 15.0f / sampleRate);
        m_fbDcStateL += dcAlpha * (wornSample - m_fbDcStateL);
        wornSample -= m_fbDcStateL;

        float effectiveRepeats = m_fs2HoldInfiniteActive ? 1.0f : m_delayRepeatsVal;
        float feedbackGain = 0.0f;
        if (effectiveRepeats <= 0.75f) {
            feedbackGain = (effectiveRepeats / 0.75f) * 0.95f;
        } else {
            float over = (effectiveRepeats - 0.75f) / 0.25f;
            feedbackGain = 0.95f + (over * 0.21f);
        }

        float satDrive = 0.75f + (wear * 0.45f);
        float drivenFb = wornSample * feedbackGain;
        feedbackSignal = SanitizeSample(tanhf(drivenFb * satDrive) / satDrive);
    }

    dt_refDeckL.Write(SanitizeSample(signal));
    dt_lagDeckL.Write(SanitizeSample(signal + feedbackSignal));
    dt_lagDeckR.Write(SanitizeSample(signal));

    float dtTarget = m_dtEnabled ? 1.0f : 0.0f;
    if (m_dtMix < dtTarget) {
        m_dtMix = std::min(dtTarget, m_dtMix + m_fadeStep);
    } else if (m_dtMix > dtTarget) {
        m_dtMix = std::max(dtTarget, m_dtMix - m_fadeStep);
    }

    if (m_dtMix > 0.0f) {
        float preDtSignal = signal;

        if (GetParameterAsBinnedValue(DT_TOGGLE) - 1 == 1) {
            wetLag = -wetLag;
            wetAutoFlange = -wetAutoFlange;
        }

        float knobBlend = GetParameterAsFloat(BLEND);
        float wetDt = 0.0f;
        if (!delayMode) {
            float dryGain = std::cos(knobBlend * 1.5707963f);
            float wetGain = std::sin(knobBlend * 1.5707963f);
            float normalDt = (dryRef * dryGain) + (wetLag * wetGain);

            // 50/50 equal-power mix across the dedicated zero-crossing Auto-Flange tap
            float flangeSignal = (dryRef * 0.70710678f) + (wetAutoFlange * 0.70710678f);
            wetDt = normalDt + (m_autoFlangeMix * (flangeSignal - normalDt));
        } else {
            // Unity repeats at 100% Mix (knobBlend == 1.0f)
            wetDt = preDtSignal + (wetLag * knobBlend);
        }

        signal = preDtSignal + (m_dtMix * (wetDt - preDtSignal));
    }

    // --- 3. MOMENTARY MASTER TAPE STOP (cgo::dsp::TapeStop State Machine) ---
    dt_refDeckR.Write(SanitizeSample(signal));

    if (m_tsCurrent.mode != TapeStopMode::Bypass || m_tsCurrent.counter <= m_tsCurrent.crossfadeLength) {
        float outCurr = ProcessTapeStopVoice(signal, m_tsCurrent);

        if (m_tsCurrent.counter <= m_tsCurrent.crossfadeLength && m_tsCurrent.crossfadeLength > 0) {
            float outPrev = ProcessTapeStopVoice(signal, m_tsPrev);
            float mix = static_cast<float>(m_tsCurrent.counter) / static_cast<float>(m_tsCurrent.crossfadeLength);
            float prevGain = std::cos(mix * 1.5707963f);
            float currGain = std::sin(mix * 1.5707963f);
            signal = (outCurr * currGain) + (outPrev * prevGain);
        } else {
            signal = outCurr;
        }

        // Auto-bypass cleanly into live audio once spin-up reaches full 1.0x speed
        if (m_tsCurrent.mode == TapeStopMode::Start && (m_tsCurrent.length - m_tsCurrent.counter) <= (m_tsCrossfadeSamples / 2)) {
            SetTapeStopMode(TapeStopMode::Bypass);
        }
    }

    // Left LED brightness (reflects Saturation state + Tape Stop reel speed)
    float baseLeftLed = m_satEnabled ? 1.0f : 0.0f;
    if (m_tsCurrent.mode == TapeStopMode::Stop) {
        float progress = static_cast<float>(m_tsCurrent.counter) / std::max(1, m_tsCurrent.length);
        float activeBase = m_satEnabled ? 1.0f : 0.65f;
        m_leftLedBrightness = activeBase * (1.0f - progress);
    } else if (m_tsCurrent.mode == TapeStopMode::Start) {
        float progress = static_cast<float>(m_tsCurrent.counter) / std::max(1, m_tsCurrent.length);
        float activeBase = m_satEnabled ? 1.0f : 0.65f;
        m_leftLedBrightness = activeBase * progress;
    } else {
        m_leftLedBrightness = baseLeftLed;
    }

    // Right LED brightness (Delay blink, Auto-Flange pulse, or 10%-100% Wobble brightness)
    if (!m_dtEnabled) {
        m_rightLedBrightness = 0.0f;
    } else if (delayMode) {
        m_rightLedBrightness = (m_ledBlinkPhase < 0.2f) ? 1.0f : 0.15f;
    } else if (m_autoFlangeMix > 0.05f) {
        float pulse = 0.55f + (0.45f * std::sin(m_autoFlangePhase * 6.2831853f));
        m_rightLedBrightness = pulse;
    } else {
        float wobbleBrightness = 0.55f + (speedVariation * 0.85f);
        m_rightLedBrightness = std::max(0.10f, std::min(1.0f, wobbleBrightness));
    }

    signal = SanitizeSample(signal);
    m_audioLeft = signal;
    m_audioRight = signal;
}

void TapeDeckModule::ProcessStereo(float inL, float inR) { ProcessMono(inL); }

float TapeDeckModule::GetBrightnessForLED(int led_id) const {
    if (led_id == 0) {
        return m_rightLedBrightness;
    }
    if (led_id == 1) {
        return m_leftLedBrightness;
    }
    return BaseEffectModule::GetBrightnessForLED(led_id);
}