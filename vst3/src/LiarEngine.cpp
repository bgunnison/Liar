// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#include "LiarEngine.h"

namespace liar {
namespace {
double wrap(double x) { return x - std::floor(x); }
double blep(double t, double dt) {
    if (t < dt) { const double x=t/dt; return x+x-x*x-1.0; }
    if (t > 1.0-dt) { const double x=(t-1.0)/dt; return x*x+x+x+1.0; }
    return 0.0;
}
double blamp(double t, double dt) {
    if (t < dt) { const double x=1.0-t/dt; return dt*x*x*x/3.0; }
    if (t > 1.0-dt) { const double x=1.0+(t-1.0)/dt; return dt*x*x*x/3.0; }
    return 0.0;
}
double i0(double x) {
    double sum=1, term=1;
    for (int k=1;k<24;++k) { term *= x*x/(4.0*k*k); sum += term; }
    return sum;
}
void smooth(double& current, double target, double coefficient) {
    current += coefficient*(target-current);
    if (std::abs(current-target)<1e-12) current=target;
}
} // namespace

LiarEngine::LiarEngine() { parameters_=defaults(); prepare(44100.0); }

bool LiarEngine::prepare(double sampleRate) {
    if (!std::isfinite(sampleRate) || sampleRate < 8000.0 || sampleRate > 768000.0) return false;
    rate_=sampleRate; internalRate_=rate_*kOversampling;
    smoothing_=1.0-std::exp(-1.0/(0.005*internalRate_));
    // Remove DC below the voice range without visibly tilting low square waves.
    dcR_=std::exp(-2.0*kPi*0.5/internalRate_);
    constexpr double cutoff=0.45/kOversampling;
    const double windowScale=i0(7.5);
    double sum=0;
    for (int i=0;i<kFirTaps;++i) {
        const int distance=i-(kFirTaps-1)/2;
        const double t=2.0*i/(kFirTaps-1)-1.0;
        const double sinc=distance==0 ? 2.0*cutoff : std::sin(2*kPi*cutoff*distance)/(kPi*distance);
        coefficients_[i]=sinc*i0(7.5*std::sqrt(std::max(0.0,1.0-t*t)))/windowScale;
        sum+=coefficients_[i];
    }
    for (double& coefficient:coefficients_) coefficient/=sum;
    setParameters(parameters_);
    reset();
    return true;
}

void LiarEngine::updateVoice(int index) {
    auto& v=voices_[index];
    v.targetHz=tunedFrequency(parameters_[voiceId(index,kTune)],parameters_[voiceId(index,kFineTune)]);
    v.targetGain=amplitude(parameters_[voiceId(index,kGain)]);
    v.targetWave=parameters_[voiceId(index,kWave)];
    const double depth=parameters_[voiceId(index,kFeedback)];
    v.targetDepth=2000.0*depth*depth;
    v.targetGate=parameters_[voiceId(index,kEnabled)];
    v.triggerNote=midiNote(parameters_[voiceId(index,kMidiNote)]);
    v.attackSeconds=envelopeSeconds(parameters_[voiceId(index,kAttack)]);
    v.decaySeconds=envelopeSeconds(parameters_[voiceId(index,kDecay)]);
    const double pan=parameters_[voiceId(index,kPan)]*kPi*0.5;
    v.targetPanL=std::cos(pan); v.targetPanR=std::sin(pan);
}

bool LiarEngine::setParameter(uint32_t id, double value) {
    if (id>=kParameterCount || !std::isfinite(value)) return false;
    parameters_[id]=canonical(id,value);
    if (isVoiceParam(id)) {
        const int index=voiceFor(id),slot=slotFor(id);
        const int previousNote=voices_[index].triggerNote;
        updateVoice(index);
        auto& v=voices_[index];
        if (slot==kMidiNote && previousNote!=v.triggerNote) {
            if (isHeld(v.triggerNote)) startAttack(v); else startDecay(v);
        } else if (slot==kAttack && v.stage==Voice::Attack) startAttack(v);
        else if (slot==kDecay && v.stage==Voice::Decay) startDecay(v);
    }
    else if (isRoute(id)) routeTargets_[id-kMatrixBase]=parameters_[id];
    else if (id==kMute) muteTarget_=1.0-parameters_[id];
    return true;
}

void LiarEngine::setParameters(const Parameters& p) {
    // Copy first: p is allowed to alias parameters_.
    const Parameters copy=p;
    for (uint32_t id=0;id<kParameterCount;++id) setParameter(id,copy[id]);
}

void LiarEngine::reset() {
    clearMidi();
    previous_.fill(0); routes_.fill(0); historyL_.fill(0); historyR_.fill(0);
    historyIndex_=0; mute_=0;
    dcInL_=dcInR_=dcOutL_=dcOutR_=0;
    for (int i=0;i<kVoices;++i) {
        auto& v=voices_[i];
        v.phase=wrap(i*0.137); v.hz=v.targetHz; v.gain=v.targetGain;
        v.wave=v.targetWave; v.depth=v.targetDepth; v.gate=0;
        v.panL=v.targetPanL; v.panR=v.targetPanR;
    }
}

bool LiarEngine::isHeld(int pitch) const {
    for (const auto& channel:held_) if (channel[pitch]) return true;
    return false;
}
void LiarEngine::startAttack(Voice& v) {
    v.stage=Voice::Attack;
    v.remaining=std::max<int64_t>(1,std::llround(v.attackSeconds*internalRate_));
    v.envelopeStep=(1.0-v.envelope)/v.remaining;
}
void LiarEngine::startDecay(Voice& v) {
    if (v.envelope<=0) { v.stage=Voice::Idle; v.remaining=0; return; }
    v.stage=Voice::Decay;
    v.remaining=std::max<int64_t>(1,std::llround(v.decaySeconds*internalRate_));
    v.envelopeStep=-v.envelope/v.remaining;
}
void LiarEngine::advanceEnvelope(Voice& v) {
    if (v.stage!=Voice::Attack && v.stage!=Voice::Decay) return;
    v.envelope=std::clamp(v.envelope+v.envelopeStep,0.0,1.0);
    if (--v.remaining<=0) {
        v.envelope=v.stage==Voice::Attack ? 1.0 : 0.0;
        v.stage=v.stage==Voice::Attack ? Voice::Hold : Voice::Idle;
    }
}
void LiarEngine::noteOn(int channel,int pitch,double velocity) {
    if (channel<0 || channel>=16 || pitch<0 || pitch>=128 || !std::isfinite(velocity)) return;
    if (velocity<=0) { noteOff(channel,pitch); return; }
    auto& held=held_[channel][pitch];
    if (held<65535) ++held;
    // Retrigger from the present envelope level, keeping repeated notes continuous.
    for (auto& v:voices_) if (v.triggerNote==pitch) startAttack(v);
}
void LiarEngine::noteOff(int channel,int pitch) {
    if (channel<0 || channel>=16 || pitch<0 || pitch>=128) return;
    auto& held=held_[channel][pitch];
    if (!held) return;
    --held;
    if (!isHeld(pitch)) for (auto& v:voices_) if (v.triggerNote==pitch) startDecay(v);
}
void LiarEngine::allNotesOff() {
    for (auto& channel:held_) channel.fill(0);
    for (auto& v:voices_) startDecay(v);
}
void LiarEngine::clearMidi() {
    for (auto& channel:held_) channel.fill(0);
    for (auto& v:voices_) { v.envelope=0; v.envelopeStep=0; v.remaining=0; v.stage=Voice::Idle; }
}

double LiarEngine::waveform(double phase, double increment, double wave) {
    // All three shapes peak at phase zero, so crossfades retain their fundamental.
    const double sine=std::cos(2*kPi*phase);
    const double dt=std::clamp(increment,1e-10,0.4);
    const double triangle=4.0*std::abs(phase-0.5)-1.0
        -4.0*blamp(phase,dt)+4.0*blamp(wrap(phase+0.5),dt);
    const double q=wrap(phase+0.25);
    const double square=(q<0.5 ? 1.0 : -1.0)+blep(q,dt)-blep(wrap(q+0.5),dt);
    const double position=clamp01(wave)*2.0;
    return position<=1.0 ? sine+(triangle-sine)*position :
                          triangle+(square-triangle)*(position-1.0);
}

void LiarEngine::internalSample(double& left, double& right) {
    for (int i=0;i<kVoices*kVoices;++i) smooth(routes_[i],routeTargets_[i],smoothing_);
    smooth(mute_,muteTarget_,smoothing_);
    std::array<double,kVoices> nextVoices{};
    left=right=0;
    double maxGate=0;
    for (int i=0;i<kVoices;++i) {
        auto& v=voices_[i];
        smooth(v.hz,v.targetHz,smoothing_); smooth(v.gain,v.targetGain,smoothing_);
        smooth(v.wave,v.targetWave,smoothing_); smooth(v.depth,v.targetDepth,smoothing_);
        smooth(v.gate,v.targetGate,smoothing_); smooth(v.panL,v.targetPanL,smoothing_);
        smooth(v.panR,v.targetPanR,smoothing_);
        advanceEnvelope(v);
        const double gate=std::max(v.gate,v.envelope);
        double fm=0;
        // All operators read the SAME previous internal sample. Cycles and self-FM
        // are causal and cannot depend on the order in which voices are evaluated.
        for (int source=0;source<kVoices;++source)
            fm+=previous_[source]*routes_[i*kVoices+source];
        const double hz=std::clamp(v.hz+fm,0.05,internalRate_*0.4);
        const double dt=hz/internalRate_;
        const double sample=waveform(v.phase,dt,v.wave)*gate*v.gain;
        v.phase=wrap(v.phase+dt);
        nextVoices[i]=sample*v.depth;
        left+=sample*v.panL/kVoices;
        right+=sample*v.panR/kVoices;
        maxGate=std::max(maxGate,gate);
    }
    previous_=nextVoices;
    const double dcL=left-dcInL_+dcR_*dcOutL_;
    const double dcR=right-dcInR_+dcR_*dcOutR_;
    dcInL_=left; dcInR_=right; dcOutL_=dcL; dcOutR_=dcR;
    // Silence the DC-blocker's tail when every voice has been switched off.
    left=dcL*maxGate*mute_; right=dcR*maxGate*mute_;
}

void LiarEngine::next(double& left, double& right) {
    for (int step=0;step<kOversampling;++step) {
        double l=0,r=0; internalSample(l,r);
        historyL_[historyIndex_]=l; historyR_[historyIndex_]=r;
        if (++historyIndex_==kFirTaps) historyIndex_=0;
    }
    left=right=0;
    int read=historyIndex_-1;
    if (read<0) read=kFirTaps-1;
    for (int tap=0;tap<kFirTaps;++tap) {
        left+=coefficients_[tap]*historyL_[read]; right+=coefficients_[tap]*historyR_[read];
        if (--read<0) read=kFirTaps-1;
    }
    // Numerical/output guard, not a drive effect; normal eight-voice mixes have headroom.
    left=std::clamp(left,-1.0,1.0); right=std::clamp(right,-1.0,1.0);
}
} // namespace liar
