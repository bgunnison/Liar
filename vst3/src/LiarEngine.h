// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#pragma once
#include "LiarParams.h"

namespace liar {
class LiarEngine {
public:
    static constexpr int kOversampling = 4;
    static constexpr int kFirTaps = 193;
    static constexpr int kLatency = (kFirTaps-1)/(2*kOversampling);
    LiarEngine();
    bool prepare(double sampleRate);
    void reset();
    bool setParameter(uint32_t id, double value);
    void setParameters(const Parameters& p);
    void next(double& left, double& right);
    void noteOn(int channel,int pitch,double velocity);
    void noteOff(int channel,int pitch);
    void allNotesOff();
    void clearMidi();
    const Parameters& parameters() const { return parameters_; }
    static double waveform(double phase, double increment, double wave);

private:
    struct Voice {
        double phase=0, hz=110, gain=1, wave=0, depth=0, gate=0, panL=0, panR=0;
        double targetHz=110, targetGain=1, targetWave=0, targetDepth=0, targetGate=0, targetPanL=0, targetPanR=0;
        enum Stage { Idle,Attack,Hold,Decay } stage=Idle;
        int triggerNote=0;
        double envelope=0, envelopeStep=0, attackSeconds=0.01, decaySeconds=0.25;
        int64_t remaining=0;
    };
    void updateVoice(int voice);
    bool isHeld(int pitch) const;
    void startAttack(Voice&);
    void startDecay(Voice&);
    void advanceEnvelope(Voice&);
    void internalSample(double& left, double& right);
    double rate_=44100, internalRate_=176400, smoothing_=0.001, dcR_=0.999;
    Parameters parameters_{};
    std::array<Voice,kVoices> voices_{};
    std::array<std::array<uint16_t,128>,16> held_{};
    std::array<double,kVoices> previous_{};
    std::array<double,kVoices*kVoices> routes_{};
    std::array<double,kVoices*kVoices> routeTargets_{};
    std::array<double,kFirTaps> coefficients_{};
    std::array<double,kFirTaps> historyL_{}, historyR_{};
    int historyIndex_=0;
    double mute_=0, muteTarget_=1, dcInL_=0, dcInR_=0, dcOutL_=0, dcOutR_=0;
};
} // namespace liar
