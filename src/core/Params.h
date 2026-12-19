#pragma once

#include <array>

namespace rotogate
{

enum class SignalOrder : int
{
    GateThenLeslie = 0,
    LeslieThenGate = 1
};

enum class BpmSource : int
{
    Host = 0,
    Manual = 1
};

enum class OversamplingMode : int
{
    Off = 0,
    X2 = 1,
    X4 = 2
};

enum class LeslieSpeedMode : int
{
    Brake = 0,
    Chorale = 1,
    Tremolo = 2,
    Manual = 3
};

enum class LeslieInputMode : int
{
    MonoSum = 0,
    DualMono = 1
};

enum class LeslieEngineType : int
{
    Rotary = 0,
    Farfisa = 1,
    Hybrid = 2
};

enum class GateMode : int
{
    Sequencer = 0,
    LFO = 1,
    Threshold = 2,
    SeqAndThreshold = 3
};

enum class SeqSource : int
{
    Manual = 0,
    Euclid = 1
};

enum class LfoShape : int
{
    Square = 0,
    Sine = 1,
    Triangle = 2,
    SawUp = 3,
    SawDown = 4,
    SampleAndHold = 5
};

enum class ThrDetector : int
{
    Peak = 0,
    RMS = 1
};

enum class ThrKeySource : int
{
    Internal = 0,
    External = 1
};

struct EngineParams
{
    // ---- Global (Section 8) ----
    float inGainDb = 0.0f;
    float outGainDb = 0.0f;
    float mixPct = 100.0f;
    int order = static_cast<int>(SignalOrder::GateThenLeslie);
    int bpmSource = static_cast<int>(BpmSource::Host);
    float manualBpm = 120.0f;
    int oversampling = static_cast<int>(OversamplingMode::X2);
    bool bypass = false;

    // ---- Leslie (Section 6.4) ----
    bool lesEnable = true;
    int lesSpeedMode = static_cast<int>(LeslieSpeedMode::Tremolo);
    float lesManualHz = 3.0f;
    float lesHornSlowHz = 0.8f;
    float lesHornFastHz = 6.5f;
    float lesDrumRatio = 0.86f;
    bool lesCounterRotate = true;
    bool lesSyncOn = false;
    int lesSyncDiv = 4; // 1/8
    float lesHornAccelS = 0.8f;
    float lesHornDecelS = 1.8f;
    float lesDrumAccelS = 3.0f;
    float lesDrumDecelS = 5.0f;
    float lesCrossoverHz = 800.0f;
    int lesInputMode = static_cast<int>(LeslieInputMode::MonoSum);
    float lesHornDopplerMs = 0.45f;
    float lesDrumDopplerMs = 0.15f;
    float lesHornAmDepth = 0.6f;
    float lesDrumAmDepth = 0.4f;
    float lesHornDirectivity = 1.5f;
    float lesHornToneFrontHz = 12000.0f;
    float lesHornToneBackHz = 3500.0f;
    float lesMicSpreadDeg = 90.0f;
    float lesMicDistance = 0.5f;
    float lesWidth = 1.0f;
    float lesDriveDb = 6.0f;
    float lesDriveBias = 0.1f;
    float lesRoom = 0.12f;
    float lesHornLevelDb = 0.0f;
    float lesDrumLevelDb = 0.0f;
    float lesCabLowDb = 0.0f;
    float lesCabHighDb = 0.0f;
    float lesMixPct = 100.0f;
    int lesEngine = static_cast<int>(LeslieEngineType::Rotary);

    // ---- Farfisa (Section 6.7) ----
    float farPhaserDepth = 0.7f;
    float farPhaserCenterHz = 900.0f;
    float farPhaserFeedback = 0.3f;
    float farTremDepth = 0.5f;
    float farTremHzScale = 1.0f;

    // ---- Gate common (Section 7.6) ----
    bool gateEnable = true;
    int gateMode = static_cast<int>(GateMode::Sequencer);
    float gateDepthPct = 100.0f;
    float gateRangeDb = -80.0f;
    bool gateInvert = false;
    bool gateRunWhenStopped = true;

    // ---- Sequencer (Section 7.3) ----
    int seqDivision = 7; // 1/16
    int seqSteps = 16;
    int seqSource = static_cast<int>(SeqSource::Manual);
    int seqEuclidHits = 5;
    int seqEuclidRotate = 0;
    float seqSwing = 0.0f;
    float seqGateLenPct = 60.0f;
    float seqAttackMs = 3.0f;
    float seqReleaseMs = 60.0f;
    float seqCurve = 0.0f;
    int seqPhaseOffset = 0;
    float seqPhaseFine = 0.0f;
    std::array<float, 32> seqStepsLevel = {
        1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
        1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1
    };

    // ---- LFO (Section 7.4) ----
    int lfoShape = static_cast<int>(LfoShape::Square);
    bool lfoSync = true;
    float lfoRateHz = 4.0f;
    int lfoDiv = 4; // 1/8
    float lfoDutyPct = 50.0f;
    float lfoPhaseDeg = 0.0f;
    float lfoStereoPhaseDeg = 0.0f;
    float lfoSmoothMs = 2.0f;

    // ---- Threshold (Section 7.5) ----
    float thrThresholdDb = -30.0f;
    float thrHysteresisDb = 4.0f;
    float thrAttackMs = 1.0f;
    float thrHoldMs = 30.0f;
    float thrReleaseMs = 120.0f;
    int thrLookaheadChoice = 2; // 2 ms
    int thrDetector = static_cast<int>(ThrDetector::Peak);
    float thrRmsMs = 10.0f;
    float thrScHpHz = 80.0f;
    float thrScLpHz = 20000.0f;
    bool thrStereoLink = true;
    int thrKeySource = static_cast<int>(ThrKeySource::Internal);
    bool thrListen = false;
};

} // namespace rotogate
