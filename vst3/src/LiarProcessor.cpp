// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#include "LiarProcessor.h"
#include "LiarState.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstevents.h"

namespace liar {
using namespace Steinberg;
using namespace Steinberg::Vst;
LiarProcessor::LiarProcessor() { setControllerClass(kControllerUID); }
tresult PLUGIN_API LiarProcessor::initialize(FUnknown* context) {
    const auto result=AudioEffect::initialize(context);
    if (result!=kResultOk) return result;
    addAudioOutput(STR16("Stereo Out"),SpeakerArr::kStereo);
    // Instrument hosts such as Live require a main MIDI/event input bus.
    addEventInput(STR16("MIDI In"),16);
    return kResultOk;
}
tresult PLUGIN_API LiarProcessor::setupProcessing(ProcessSetup& setup) {
    if (!engine_.prepare(setup.sampleRate)) return kInvalidArgument;
    return AudioEffect::setupProcessing(setup);
}
tresult PLUGIN_API LiarProcessor::setActive(TBool active) {
    if (active) engine_.reset(); else engine_.clearMidi();
    transportKnown_=false;
    return AudioEffect::setActive(active);
}
tresult PLUGIN_API LiarProcessor::setProcessing(TBool state) {
    if (!state) { engine_.clearMidi(); transportKnown_=false; }
    return kResultOk;
}
tresult PLUGIN_API LiarProcessor::setBusArrangements(SpeakerArrangement*,int32 inputs,SpeakerArrangement* outputs,int32 count) {
    if (inputs!=0 || count!=1 || !outputs || outputs[0]!=SpeakerArr::kStereo) return kResultFalse;
    return AudioEffect::setBusArrangements(nullptr,0,outputs,count);
}
tresult PLUGIN_API LiarProcessor::canProcessSampleSize(int32 size) {
    return size==kSample32 || size==kSample64 ? kResultOk : kResultFalse;
}
tresult PLUGIN_API LiarProcessor::getState(IBStream* stream) { return writeState(stream,engine_.parameters()) ? kResultOk : kResultFalse; }
tresult PLUGIN_API LiarProcessor::setState(IBStream* stream) {
    Parameters p{};
    if (!readState(stream,p)) return kResultFalse;
    engine_.clearMidi(); engine_.setParameters(p); return kResultOk;
}
tresult PLUGIN_API LiarProcessor::process(ProcessData& data) {
    if (canProcessSampleSize(data.symbolicSampleSize)!=kResultOk || data.numSamples<0) return kInvalidArgument;
    if (data.numSamples>0 && (data.numOutputs!=1 || !data.outputs || data.outputs[0].numChannels!=2)) return kInvalidArgument;
    if (data.processContext) {
        const bool playing=(data.processContext->state&ProcessContext::kPlaying)!=0;
        if (transportKnown_ && transportPlaying_ && !playing) engine_.allNotesOff();
        transportKnown_=true; transportPlaying_=playing;
    }
    if (data.symbolicSampleSize==kSample32) render(data,data.numOutputs>0 && data.outputs ? data.outputs[0].channelBuffers32 : nullptr);
    else render(data,data.numOutputs>0 && data.outputs ? data.outputs[0].channelBuffers64 : nullptr);
    return kResultOk;
}
template<class T> void LiarProcessor::render(ProcessData& data,T** outputs) {
    std::array<IParamValueQueue*,kParameterCount> queues{};
    std::array<int32,kParameterCount> indices{};
    if (data.inputParameterChanges) {
        for (int32 i=0;i<data.inputParameterChanges->getParameterCount();++i) {
            auto* q=data.inputParameterChanges->getParameterData(i);
            if (q && q->getParameterId()<kParameterCount) queues[q->getParameterId()]=q;
        }
    }
    bool silent=true;
    int32 cursor=0;
    int32 eventIndex=0;
    const int32 eventCount=data.inputEvents ? data.inputEvents->getEventCount() : 0;
    Event event{};
    bool hasEvent=false;
    auto advanceEvent=[&]() {
        hasEvent=false;
        while (eventIndex<eventCount) {
            if (data.inputEvents->getEvent(eventIndex++,event)==kResultOk && event.busIndex==0 &&
                (event.type==Event::kNoteOnEvent || event.type==Event::kNoteOffEvent)) { hasEvent=true; break; }
        }
    };
    advanceEvent();
    while (true) {
        int32 nextOffset=data.numSamples;
        if (hasEvent) nextOffset=std::min(nextOffset,std::clamp(event.sampleOffset,cursor,data.numSamples));
        for (uint32_t id=0;id<kParameterCount;++id) {
            auto* q=queues[id]; if (!q || indices[id]>=q->getPointCount()) continue;
            int32 offset=0; ParamValue value=0;
            if (q->getPoint(indices[id],offset,value)==kResultOk)
                nextOffset=std::min(nextOffset,std::clamp(offset,cursor,data.numSamples));
        }
        for (;cursor<nextOffset;++cursor) {
            double l=0,r=0; engine_.next(l,r);
            if (outputs) {
                if (outputs[0]) outputs[0][cursor]=static_cast<T>(l);
                if (outputs[1]) outputs[1][cursor]=static_cast<T>(r);
            }
            silent=silent && l==0 && r==0;
        }
        for (uint32_t id=0;id<kParameterCount;++id) {
            auto* q=queues[id]; if (!q) continue;
            while (indices[id]<q->getPointCount()) {
                int32 offset=0; ParamValue value=0;
                if (q->getPoint(indices[id],offset,value)!=kResultOk) { ++indices[id]; continue; }
                if (offset>nextOffset) break;
                engine_.setParameter(id,value); ++indices[id];
            }
        }
        // Apply controls first when automation and a note share the same sample.
        while (hasEvent && event.sampleOffset<=nextOffset) {
            if (event.type==Event::kNoteOnEvent)
                engine_.noteOn(event.noteOn.channel,event.noteOn.pitch,event.noteOn.velocity);
            else engine_.noteOff(event.noteOff.channel,event.noteOff.pitch);
            advanceEvent();
        }
        if (cursor>=data.numSamples) break;
    }
    if (data.numOutputs>0 && data.outputs) data.outputs[0].silenceFlags=silent ? 3 : 0;
}
} // namespace liar
