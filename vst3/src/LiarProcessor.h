// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#pragma once
#include "LiarEngine.h"
#include "LiarIDs.h"
#include "public.sdk/source/vst/vstaudioeffect.h"

namespace liar {
class LiarProcessor : public Steinberg::Vst::AudioEffect {
public:
    LiarProcessor();
    static Steinberg::FUnknown* createInstance(void*) { return static_cast<Steinberg::Vst::IAudioProcessor*>(new LiarProcessor); }
    Steinberg::tresult PLUGIN_API initialize(Steinberg::FUnknown*) override;
    Steinberg::tresult PLUGIN_API setupProcessing(Steinberg::Vst::ProcessSetup&) override;
    Steinberg::tresult PLUGIN_API setActive(Steinberg::TBool) override;
    Steinberg::tresult PLUGIN_API setProcessing(Steinberg::TBool) override;
    Steinberg::tresult PLUGIN_API setBusArrangements(Steinberg::Vst::SpeakerArrangement*,Steinberg::int32,
        Steinberg::Vst::SpeakerArrangement*,Steinberg::int32) override;
    Steinberg::tresult PLUGIN_API canProcessSampleSize(Steinberg::int32) override;
    Steinberg::uint32 PLUGIN_API getLatencySamples() override { return LiarEngine::kLatency; }
    Steinberg::uint32 PLUGIN_API getTailSamples() override { return Steinberg::Vst::kInfiniteTail; }
    Steinberg::tresult PLUGIN_API process(Steinberg::Vst::ProcessData&) override;
    Steinberg::tresult PLUGIN_API getState(Steinberg::IBStream*) override;
    Steinberg::tresult PLUGIN_API setState(Steinberg::IBStream*) override;
private:
    template<class T> void render(Steinberg::Vst::ProcessData&,T**);
    LiarEngine engine_;
    bool transportKnown_=false,transportPlaying_=false;
};
}
