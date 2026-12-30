// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace liar {
constexpr int kVoices = 8;
enum Slot { kTune, kGain, kWave, kFeedback, kPan, kEnabled, kFineTune, kMidiNote, kAttack, kDecay, kSlots };
constexpr int kLegacySlots = 6;
constexpr uint32_t kSelect = 0;
constexpr uint32_t kVoiceBase = 1;
constexpr uint32_t kMatrixBase = kVoiceBase + kVoices * kLegacySlots;
constexpr uint32_t kMute = kMatrixBase + kVoices * kVoices;
constexpr uint32_t kLegacyParameterCount = kMute + 1;
constexpr uint32_t kExtraBase = kLegacyParameterCount;
constexpr int kExtraSlots = kSlots-kLegacySlots;
constexpr uint32_t kParameterCount = kExtraBase + kVoices*kExtraSlots;
constexpr uint32_t kActiveBase = 1000;
constexpr int kActiveCount = 8;
constexpr std::array<int,kActiveCount> kActiveSlots = {kTune,kGain,kWave,kFeedback,kPan,kFineTune,kAttack,kDecay};
constexpr uint32_t kPitchDisplayBase = 1100;
constexpr double kMinHz = 60.0;
constexpr double kMaxHz = 10000.0;
constexpr double kPi = 3.14159265358979323846;
using Parameters = std::array<double, kParameterCount>;

// Keep all original voice, matrix and mute IDs stable. New voice controls are appended.
constexpr uint32_t voiceId(int voice, int slot) {
    return slot<kLegacySlots ? kVoiceBase+voice*kLegacySlots+slot :
        kExtraBase+voice*kExtraSlots+(slot-kLegacySlots);
}
constexpr uint32_t activeId(int slot) {
    for (int i=0;i<kActiveCount;++i) if (kActiveSlots[i]==slot) return kActiveBase+i;
    return kParameterCount;
}
// A cell is stored by destination row, then source column.
constexpr uint32_t routeId(int source, int destination) { return kMatrixBase + destination * kVoices + source; }
inline double clamp01(double n) { return std::clamp(n, 0.0, 1.0); }
inline double frequency(double n) { return kMinHz * std::pow(kMaxHz / kMinHz, clamp01(n)); }
inline double tuneNormalized(double hz) {
    return clamp01(std::log(std::clamp(hz, kMinHz, kMaxHz) / kMinHz) / std::log(kMaxHz / kMinHz));
}
inline double gainDb(double n) { return -60.0 + 60.0 * clamp01(n); }
inline double gainNormalized(double db) { return clamp01((db + 60.0) / 60.0); }
inline double amplitude(double n) { return n <= 0.0 ? 0.0 : std::pow(10.0, gainDb(n) / 20.0); }
inline double fineCents(double n) { return 200.0*clamp01(n)-100.0; }
inline double fineNormalized(double cents) { return clamp01((cents+100.0)/200.0); }
inline double tunedFrequency(double tune,double fine) {
    return std::clamp(frequency(tune)*std::pow(2.0,fineCents(fine)/1200.0),kMinHz,kMaxHz);
}
inline int midiNote(double n) { return static_cast<int>(std::lround(clamp01(n)*127)); }
inline double noteNormalized(int note) { return std::clamp(note,0,127)/127.0; }
inline double envelopeSeconds(double n) { return 0.001*std::pow(10000.0,clamp01(n)); }
inline double envelopeNormalized(double seconds) { return clamp01(std::log(std::clamp(seconds,0.001,10.0)/0.001)/std::log(10000.0)); }
inline int selectedVoice(double n) { return std::clamp(static_cast<int>(std::lround(clamp01(n) * 7.0)), 0, 7); }
inline bool isVoiceParam(uint32_t id) { return (id>=kVoiceBase && id<kMatrixBase) || (id>=kExtraBase && id<kParameterCount); }
inline int voiceFor(uint32_t id) {
    return id>=kExtraBase && id<kParameterCount ? static_cast<int>((id-kExtraBase)/kExtraSlots) :
           id>=kVoiceBase && id<kMatrixBase ? static_cast<int>((id-kVoiceBase)/kLegacySlots) : -1;
}
inline bool isRoute(uint32_t id) { return id >= kMatrixBase && id < kMute; }
inline bool isActive(uint32_t id) { return id >= kActiveBase && id < kActiveBase + kActiveCount; }
inline int slotFor(uint32_t id) {
    return id>=kVoiceBase && id<kMatrixBase ? static_cast<int>((id-kVoiceBase)%kLegacySlots) :
           id>=kExtraBase && id<kParameterCount ? kLegacySlots+static_cast<int>((id-kExtraBase)%kExtraSlots) :
           isActive(id) ? kActiveSlots[id-kActiveBase] : -1;
}
inline bool isSwitch(uint32_t id) { return id == kMute || isRoute(id) || (isVoiceParam(id) && slotFor(id) == kEnabled); }
inline double canonical(uint32_t id, double n) {
    if (id == kSelect) return selectedVoice(n) / 7.0;
    if (slotFor(id)==kMidiNote) return noteNormalized(midiNote(n));
    return isSwitch(id) ? (n >= 0.5 ? 1.0 : 0.0) : clamp01(n);
}
inline Parameters defaults() {
    Parameters p{};
    constexpr double hz[kVoices] = {110.0, 165.0, 220.0, 330.0, 440.0, 660.0, 880.0, 1320.0};
    // Ableton/VST note names: C3 is MIDI 60. A2, B2, C2, D2, E2, F2, G2, A3.
    constexpr int notes[kVoices] = {57,59,48,50,52,53,55,69};
    for (int v=0; v<kVoices; ++v) {
        p[voiceId(v,kTune)] = tuneNormalized(hz[v]);
        p[voiceId(v,kGain)] = gainNormalized(0.0);
        p[voiceId(v,kFeedback)] = 0.25;
        p[voiceId(v,kPan)] = 0.5;
        p[voiceId(v,kEnabled)] = 0.0;
        p[voiceId(v,kFineTune)] = fineNormalized(0);
        p[voiceId(v,kMidiNote)] = noteNormalized(notes[v]);
        p[voiceId(v,kAttack)] = envelopeNormalized(0.01);
        p[voiceId(v,kDecay)] = envelopeNormalized(0.25);
    }
    return p;
}
} // namespace liar
