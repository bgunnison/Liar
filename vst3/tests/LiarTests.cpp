// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#include "LiarEngine.h"
#include "LiarProcessor.h"
#include "LiarController.h"
#include "LiarState.h"
#include "public.sdk/source/common/memorystream.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "public.sdk/source/vst/hosting/eventlist.h"
#include "pluginterfaces/base/ustring.h"
#include <iostream>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <vector>

// VSTGUI's SDK support expects the DLL module symbol even in this headless test executable.
void* moduleHandle=nullptr;

using namespace liar;
using namespace Steinberg;
using namespace Steinberg::Vst;
void check(bool condition,const char* message) { if (!condition) throw std::runtime_error(message); }
void near(double a,double b,double tolerance,const char* message) {
    if (!std::isfinite(a) || std::abs(a-b)>tolerance) { std::cerr<<message<<": "<<a<<" vs "<<b<<'\n'; throw std::runtime_error(message); }
}
void run(LiarEngine& e,int count) { double l,r; for (int i=0;i<count;++i) e.next(l,r); }
double energy(LiarEngine& e,int count,bool right=false) {
    double sum=0,l,r;
    for (int i=0;i<count;++i) { e.next(l,r); sum+=(right?r:l)*(right?r:l); }
    return std::sqrt(sum/count);
}
LiarEngine make(const Parameters& p=defaults(),double rate=48000) {
    LiarEngine e; check(e.prepare(rate),"engine prepare"); e.setParameters(p); e.reset(); return e;
}
Parameters soundingPatch() {
    auto p=defaults(); p[voiceId(0,kEnabled)]=1; return p;
}
void startupDefaults() {
    const auto p=defaults(); auto e=make();
    LiarController ui; check(ui.initialize(nullptr)==kResultOk,"default controller initialize");
    for (int v=0;v<kVoices;++v) {
        near(p[voiceId(v,kEnabled)],0,0,"all voices off by default");
        near(gainDb(p[voiceId(v,kGain)]),0,0,"all default gains are 0 dB");
        near(ui.getParamNormalized(voiceId(v,kEnabled)),0,0,"UI gates initially off");
        near(gainDb(ui.getParamNormalized(voiceId(v,kGain))),0,0,"UI gains initially 0 dB");
    }
    near(energy(e,4800),0,0,"new instance left output silent");
    near(energy(e,4800,true),0,0,"new instance right output silent");
    for (int v=0;v<kVoices;++v) {
        auto voice=make(); voice.setParameter(voiceId(v,kEnabled),1); run(voice,4800);
        check(energy(voice,4800)>0.01,"each voice sounds when its E is turned on");
    }
    ui.terminate();
}
void parameterAndWaveTests() {
    near(frequency(0),60,1e-12,"minimum frequency"); near(frequency(1),10000,1e-9,"maximum frequency");
    for (double hz:{60.0,110.0,440.0,7321.25,10000.0}) near(frequency(tuneNormalized(hz)),hz,1e-8,"frequency round trip");
    for (int i=0;i<2000;++i) {
        const double phase=i/2000.0;
        const double sine=LiarEngine::waveform(phase,0.0001,0);
        const double tri=LiarEngine::waveform(phase,0.0001,0.5),square=LiarEngine::waveform(phase,0.0001,1);
        near(sine,std::cos(2*kPi*phase),1e-12,"0% is sine");
        if (phase>0.001 && std::abs(phase-0.5)>0.001 && phase<0.999)
            near(tri,4*std::abs(phase-0.5)-1,1e-12,"50% is triangle");
        if (std::abs(phase-0.25)>0.001 && std::abs(phase-0.75)>0.001)
            near(square,phase<0.25 || phase>0.75 ? 1.0 : -1.0,1e-12,"100% is square");
        near(LiarEngine::waveform(phase,0.0001,0.25),0.5*sine+0.5*tri,1e-12,"continuous sine-triangle blend");
        near(LiarEngine::waveform(phase,0.0001,0.75),0.5*tri+0.5*square,1e-12,"continuous triangle-square blend");
        near(LiarEngine::waveform(phase,0.0001,0.5-1e-9),tri,4e-9,"morph continuous below triangle");
        near(LiarEngine::waveform(phase,0.0001,0.5+1e-9),tri,4e-9,"morph continuous above triangle");
        check(std::abs(sine)<=1.00001 && std::abs(tri)<=1.00001 && std::abs(square)<=1.00001,"wave endpoints bounded");
    }
    const auto p=soundingPatch(); auto e=make(p); run(e,4800);
    int crossings=0; double previous=0,l,r;
    for (int i=0;i<48000;++i) { e.next(l,r); if (previous<0 && l>=0) ++crossings; previous=l; }
    check(std::abs(crossings-110)<=1,"110 Hz pitch measured at output");
    check(energy(e,4800)>0.01,"enabled voice audible without MIDI or input");
}
void panGainAndGate() {
    auto p=soundingPatch(); p[voiceId(0,kPan)]=0;
    auto e=make(p); run(e,12000);
    check(energy(e,4800)>0.02,"left pan audible"); near(energy(e,4800,true),0,1e-12,"hard-left right channel silent");
    e.setParameter(voiceId(0,kPan),1); run(e,384000); // Let the sub-Hz DC-removal tail settle too.
    near(energy(e,4800),0,1e-10,"hard-right left channel silent"); check(energy(e,4800,true)>0.02,"hard-right audible");
    e.setParameter(voiceId(0,kGain),0); run(e,384000); near(energy(e,4800,true),0,1e-10,"minimum Gain is silent");
    e.setParameter(voiceId(0,kGain),1); run(e,4800); e.setParameter(voiceId(0,kEnabled),0); run(e,12000);
    near(energy(e,4800,true),0,1e-12,"B off stops voice and tail");
    e.setParameter(voiceId(0,kEnabled),1); run(e,4800); e.setParameter(kMute,1); run(e,12000);
    near(energy(e,4800,true),0,1e-12,"global mute silent");
    check(!e.setParameter(voiceId(0,kTune),std::numeric_limits<double>::quiet_NaN()),"NaN parameter rejected");
}
void routing() {
    auto p=soundingPatch();
    p[voiceId(0,kPan)]=0; p[voiceId(0,kTune)]=tuneNormalized(233);
    p[voiceId(0,kFeedback)]=0.7;
    p[voiceId(1,kPan)]=1; p[voiceId(1,kTune)]=tuneNormalized(421); p[voiceId(1,kEnabled)]=1;
    auto unrouted=make(p); p[routeId(0,1)]=1; auto routed=make(p);
    double sourceDifference=0,targetDifference=0;
    for (int i=0;i<24000;++i) {
        double al,ar,bl,br; unrouted.next(al,ar); routed.next(bl,br);
        sourceDifference=std::max(sourceDifference,std::abs(al-bl)); targetDifference+=(ar-br)*(ar-br);
    }
    near(sourceDifference,0,1e-12,"column source unaffected by outgoing route");
    check(std::sqrt(targetDifference/24000)>0.015,"row destination receives FM");
    p[voiceId(0,kFeedback)]=0; auto noDepth=make(p); p[routeId(0,1)]=0; auto noRoute=make(p);
    for (int i=0;i<4800;++i) {
        double al,ar,bl,br; noDepth.next(al,ar); noRoute.next(bl,br);
        near(ar,br,1e-12,"zero source Feedback disables modulation");
    }
    p[voiceId(0,kFeedback)]=1; p[voiceId(0,kEnabled)]=0; p[routeId(0,1)]=1;
    auto sourceOff=make(p); p[routeId(0,1)]=0; auto sourceOffUnrouted=make(p);
    for (int i=0;i<4800;++i) {
        double al,ar,bl,br; sourceOff.next(al,ar); sourceOffUnrouted.next(bl,br);
        near(ar,br,1e-12,"disabled source does not modulate");
    }
    p[voiceId(0,kEnabled)]=1; p[voiceId(0,kGain)]=0; p[routeId(0,1)]=1;
    auto gainOff=make(p); p[routeId(0,1)]=0; auto gainOffUnrouted=make(p);
    for (int i=0;i<4800;++i) {
        double al,ar,bl,br; gainOff.next(al,ar); gainOffUnrouted.next(bl,br);
        near(ar,br,1e-12,"Gain scales modulation output before Pan");
    }
}
double bin(const std::vector<double>& samples,double hz,double rate) {
    double re=0,im=0;
    for (size_t i=0;i<samples.size();++i) { const double a=2*kPi*hz*i/rate; re+=samples[i]*std::cos(a); im+=samples[i]*std::sin(a); }
    return 2*std::hypot(re,im)/samples.size();
}
void renderedWaveShapes() {
    for (double wave:{0.0,0.5,1.0}) {
        auto p=soundingPatch(); p[voiceId(0,kTune)]=tuneNormalized(200); p[voiceId(0,kWave)]=wave;
        auto e=make(p); run(e,48000); std::vector<double> samples(4800); double right;
        for (auto& sample:samples) e.next(sample,right);
        const double fundamental=bin(samples,200,48000);
        check(fundamental>0.02,"each rendered waveform is audible");
        const double second=bin(samples,400,48000)/fundamental;
        const double third=bin(samples,600,48000)/fundamental;
        near(second,0,0.0001,"rendered shapes have half-wave symmetry");
        near(third,wave==0 ? 0.0 : wave==0.5 ? 1.0/9.0 : 1.0/3.0,0.001,"rendered sine/triangle/square harmonic signature");
    }
    auto p=soundingPatch(); p[voiceId(0,kTune)]=0; p[voiceId(0,kWave)]=1;
    auto e=make(p); run(e,48000); std::vector<double> square(4800); double right;
    for (auto& sample:square) e.next(sample,right);
    int start=0;
    while (start+1<static_cast<int>(square.size()) && !(square[start]<=0 && square[start+1]>0)) ++start;
    ++start;
    int end=start;
    while (end<static_cast<int>(square.size()) && square[end]>0) ++end;
    check(end-start>=100,"60 Hz square plateau found");
    const int a=start+(end-start)/5,b=start+4*(end-start)/5;
    const double tilt=std::abs(square[a]-square[b])/std::abs(square[a]);
    check(tilt<0.03,"low square-wave plateau remains flat after output filtering");
    std::cout<<"60 Hz square plateau tilt (middle 60%): "<<100*tilt<<"%\n";
}
void highFrequencyAndStress() {
    auto p=soundingPatch(); p[voiceId(0,kTune)]=1; p[voiceId(0,kWave)]=1; auto e=make(p);
    run(e,4800); std::vector<double> signal(48000); double r;
    for (double& l:signal) e.next(l,r);
    const double fundamental=bin(signal,10000,48000),alias=bin(signal,18000,48000);
    check(fundamental>0.025,"10 kHz square remains audible");
    check(alias/fundamental<0.01,"third-harmonic alias suppressed by at least 40 dB");
    std::cout<<"10 kHz alias/fundamental: "<<20*std::log10(std::max(alias/fundamental,1e-15))<<" dB\n";
    for (double rate:{44100.0,48000.0,96000.0}) {
        p=defaults();
        for (int v=0;v<kVoices;++v) {
            p[voiceId(v,kTune)]=(v%2)?1:0; p[voiceId(v,kEnabled)]=1;
            p[voiceId(v,kWave)]=1; p[voiceId(v,kFeedback)]=1;
        }
        for (int row=0;row<8;++row) for (int col=0;col<8;++col) p[routeId(col,row)]=1;
        auto stress=make(p,rate);
        for (int i=0;i<static_cast<int>(rate*0.5);++i) {
            double l,rr; stress.next(l,rr);
            check(std::isfinite(l) && std::isfinite(rr) && std::abs(l)<=1 && std::abs(rr)<=1,"full cyclic/self-FM stable and bounded");
        }
    }
}
void add(ParameterChanges& changes,ParamID id,int32 offset,double value) {
    int32 queue=0,point=0; changes.addParameterData(id,queue)->addPoint(offset,value,point);
}

void fineTuneAndState() {
    check(voiceId(7,kEnabled)==48 && routeId(0,0)==49 && kMute==113,"original automation IDs stay fixed");
    for (int v=0;v<kVoices;++v) for (int slot=0;slot<kSlots;++slot)
        check(voiceFor(voiceId(v,slot))==v && slotFor(voiceId(v,slot))==slot,"voice ID mapping round trip");
    near(tunedFrequency(tuneNormalized(440),fineNormalized(100)),440*std::pow(2.0,1.0/12),1e-9,"fine tune +100 cents");
    near(tunedFrequency(tuneNormalized(440),fineNormalized(-100)),440/std::pow(2.0,1.0/12),1e-9,"fine tune -100 cents");
    near(tunedFrequency(0,0),60,1e-12,"fine tune minimum clamped");
    near(tunedFrequency(1,1),10000,1e-9,"fine tune maximum clamped");
    constexpr int notes[]={57,59,48,50,52,53,55,69};
    auto p=defaults();
    for (int v=0;v<kVoices;++v) {
        check(midiNote(p[voiceId(v,kMidiNote)])==notes[v],"requested default trigger note order");
        near(fineCents(p[voiceId(v,kFineTune)]),0,0,"fine tune defaults to center");
    }
    p[voiceId(3,kTune)]=tuneNormalized(333); p[voiceId(3,kEnabled)]=1; p[routeId(3,4)]=1;
    MemoryStream legacy;
    IBStreamer old(&legacy,kLittleEndian);
    old.writeInt32u(kStateMagic); old.writeInt32u(1);
    for (uint32 id=0;id<kLegacyParameterCount;++id) old.writeDouble(p[id]);
    legacy.seek(0,IBStream::kIBSeekSet,nullptr);
    Parameters restored{}; check(readState(&legacy,restored),"version 1 patch loads");
    for (uint32 id=0;id<kLegacyParameterCount;++id) near(restored[id],p[id],0,"legacy values retained");
    const auto fresh=defaults();
    for (uint32 id=kExtraBase;id<kParameterCount;++id) near(restored[id],fresh[id],0,"legacy patch gets new-control defaults");
    p[voiceId(3,kFineTune)]=fineNormalized(12.3); p[voiceId(3,kMidiNote)]=noteNormalized(72);
    p[voiceId(3,kAttack)]=envelopeNormalized(0.33); p[voiceId(3,kDecay)]=envelopeNormalized(1.2);
    MemoryStream state; check(writeState(&state,p),"version 2 write"); state.seek(0,IBStream::kIBSeekSet,nullptr);
    check(readState(&state,restored) && restored==p,"all new controls survive state round trip");
}

void midiEnvelopes() {
    auto p=defaults(); p[voiceId(0,kTune)]=tuneNormalized(1000);
    p[voiceId(0,kAttack)]=envelopeNormalized(0.02); p[voiceId(0,kDecay)]=envelopeNormalized(0.03);
    auto e=make(p);
    e.noteOn(0,72,1); near(energy(e,4800),0,0,"unassigned note does not enable a voice"); e.noteOff(0,72);
    e.noteOn(0,57,1); const double early=energy(e,240); run(e,960);
    const double held=energy(e,480); check(held>0.03 && held>5*early,"MIDI attack fades up");
    run(e,48000); check(energy(e,480)>0.03,"held note sustains beyond attack and decay durations");
    e.noteOn(1,57,1); e.noteOff(0,57); run(e,4800);
    check(energy(e,480)>0.03,"same note on another channel keeps voice held");
    e.noteOff(1,57); const double releaseStart=energy(e,240); run(e,4800);
    check(releaseStart>0.005,"note-off starts an audible decay"); near(energy(e,480),0,1e-12,"decay reaches silence");
    e.noteOn(0,57,1); e.noteOn(0,57,1); e.noteOff(0,57); run(e,4800);
    check(energy(e,480)>0.03,"overlapping same-channel notes are counted");
    e.noteOn(0,57,0); run(e,4800); near(energy(e,480),0,1e-12,"zero-velocity note-on releases last note");
    e.noteOn(0,57,1); run(e,4800); e.setParameter(voiceId(0,kMidiNote),noteNormalized(72)); run(e,4800);
    near(energy(e,480),0,1e-12,"changing trigger assignment releases previous note");
    e.noteOn(0,72,1); run(e,4800); e.noteOff(0,57);
    check(energy(e,480)>0.03,"old note-off cannot release newly assigned held note");
    e.allNotesOff(); run(e,4800); near(energy(e,480),0,1e-12,"all-notes-off releases MIDI voices");
    e.noteOn(-1,72,1); e.noteOn(16,72,1); e.noteOn(0,128,1);
    e.noteOn(0,72,std::numeric_limits<double>::quiet_NaN());
    near(energy(e,480),0,1e-12,"invalid MIDI events ignored");
    e.setParameter(voiceId(0,kEnabled),1); e.noteOn(0,72,1); run(e,4800); e.noteOff(0,72); run(e,4800);
    check(energy(e,480)>0.03,"manual E overrides MIDI note-off");
    e.setParameter(voiceId(0,kEnabled),0); run(e,12000); near(energy(e,480),0,1e-12,"E off with no held note is silent");
}

Event midiEvent(uint16 type,int offset,int pitch,int channel=0,int bus=0) {
    Event event{}; event.type=type; event.sampleOffset=offset; event.busIndex=bus;
    if (type==Event::kNoteOnEvent) { event.noteOn.channel=static_cast<int16>(channel); event.noteOn.pitch=static_cast<int16>(pitch); event.noteOn.velocity=1; event.noteOn.noteId=-1; }
    else { event.noteOff.channel=static_cast<int16>(channel); event.noteOff.pitch=static_cast<int16>(pitch); event.noteOff.noteId=-1; }
    return event;
}
template<class T> void midiProcessor(int format) {
    LiarProcessor processor; check(processor.initialize(nullptr)==kResultOk,"MIDI processor init");
    ProcessSetup setup{}; setup.sampleRate=48000; setup.maxSamplesPerBlock=1024; setup.symbolicSampleSize=format;
    check(processor.setupProcessing(setup)==kResultOk && processor.setActive(true)==kResultOk && processor.setProcessing(true)==kResultOk,"MIDI processor start");
    std::array<T,1024> left{},right{}; T* channels[]={left.data(),right.data()};
    AudioBusBuffers output{}; output.numChannels=2;
    if constexpr(std::is_same_v<T,float>) output.channelBuffers32=channels; else output.channelBuffers64=channels;
    ParameterChanges changes;
    add(changes,voiceId(0,kAttack),0,envelopeNormalized(0.001)); add(changes,voiceId(0,kDecay),0,envelopeNormalized(0.001));
    add(changes,voiceId(0,kMidiNote),64,noteNormalized(72));
    EventList events; auto on=midiEvent(Event::kNoteOnEvent,128,72),off=midiEvent(Event::kNoteOffEvent,512,72);
    events.addEvent(on); events.addEvent(off);
    ProcessData data{}; data.symbolicSampleSize=format; data.numSamples=1024; data.numOutputs=1; data.outputs=&output;
    data.inputParameterChanges=&changes; data.inputEvents=&events;
    check(processor.process(data)==kResultOk,"MIDI event rendering");
    for (int i=0;i<128;++i) near(left[i],0,0,"MIDI note-on cannot affect earlier samples");
    double audible=0; for (int i=200;i<500;++i) audible+=std::abs(left[i]);
    check(audible>1,"matching note after trigger automation produces audio");
    for (int i=700;i<1024;++i) near(left[i],0,1e-12,"sample-offset note-off and decay reach silence");
    data.inputParameterChanges=nullptr; events.clear();
    on=midiEvent(Event::kNoteOnEvent,0,72,0,1); events.addEvent(on); processor.process(data);
    for (auto sample:left) near(sample,0,1e-12,"events on another bus ignored");
    events.clear(); on=midiEvent(Event::kNoteOnEvent,0,72); events.addEvent(on);
    ProcessContext context{}; context.state=ProcessContext::kPlaying; data.processContext=&context;
    processor.process(data); events.clear(); context.state=0; processor.process(data);
    for (int i=200;i<1024;++i) near(left[i],0,1e-12,"transport stop releases held MIDI notes");
    check(processor.setProcessing(false)==kResultOk,"processing stop implemented");
    processor.setActive(false); processor.terminate();
}
template<class T> void processor(int format) {
    LiarProcessor a,b; check(a.initialize(nullptr)==kResultOk && b.initialize(nullptr)==kResultOk,"processor initialize");
    check(a.getBusCount(kAudio,kInput)==0 && a.getBusCount(kAudio,kOutput)==1,"instrument generates audio without an input bus");
    check(a.getBusCount(kEvent,kInput)==1 && a.getBusCount(kEvent,kOutput)==0,"instrument exposes a MIDI input for Live");
    BusInfo midi{};
    check(a.getBusInfo(kEvent,kInput,0,midi)==kResultOk && midi.mediaType==kEvent &&
          midi.direction==kInput && midi.busType==kMain && midi.channelCount==16 &&
          (midi.flags&BusInfo::kDefaultActive),"main MIDI input is valid and active by default");
    check(a.activateBus(kEvent,kInput,0,true)==kResultOk,"host can activate MIDI input");
    SpeakerArrangement stereo=SpeakerArr::kStereo,mono=SpeakerArr::kMono;
    check(a.setBusArrangements(nullptr,0,&stereo,1)==kResultOk,"stereo arrangement");
    check(a.setBusArrangements(nullptr,0,&mono,1)==kResultFalse,"mono rejected explicitly");
    check(a.getLatencySamples()==24,"anti-alias filter latency reported");
    ProcessSetup setup{}; setup.sampleRate=48000; setup.maxSamplesPerBlock=1024; setup.symbolicSampleSize=format;
    check(a.setupProcessing(setup)==kResultOk && b.setupProcessing(setup)==kResultOk,"processor setup");
    a.setActive(true); b.setActive(true); a.setProcessing(true); b.setProcessing(true);
    std::array<T,1024> al{},ar{},bl{},br{}; T* ap[]={al.data(),ar.data()},*bp[]={bl.data(),br.data()};
    AudioBusBuffers ab{},bb{}; ab.numChannels=bb.numChannels=2;
    if constexpr(std::is_same_v<T,float>) { ab.channelBuffers32=ap; bb.channelBuffers32=bp; }
    else { ab.channelBuffers64=ap; bb.channelBuffers64=bp; }
    ProcessData da{},db{}; da.symbolicSampleSize=db.symbolicSampleSize=format;
    da.numSamples=db.numSamples=1024; da.numOutputs=db.numOutputs=1; da.outputs=&ab; db.outputs=&bb;
    check(a.process(da)==kResultOk && b.process(db)==kResultOk,"silent startup render");
    for (int i=0;i<1024;++i) check(al[i]==0 && ar[i]==0 && bl[i]==0 && br[i]==0,"new instrument output is silent");
    ParameterChanges enable; add(enable,voiceId(0,kEnabled),0,1);
    da.inputParameterChanges=db.inputParameterChanges=&enable;
    check(a.process(da)==kResultOk && b.process(db)==kResultOk,"enable voice through host parameter changes");
    da.inputParameterChanges=db.inputParameterChanges=nullptr;
    for (int i=0;i<10;++i) { check(a.process(da)==kResultOk && b.process(db)==kResultOk,"input-free render"); }
    ParameterChanges changes; add(changes,kMute,256,1); da.inputParameterChanges=&changes;
    a.process(da); b.process(db);
    for (int i=0;i<256;++i) near(al[i],bl[i],1e-9,"automation cannot affect earlier samples");
    double changed=0; for (int i=512;i<1024;++i) changed+=std::abs(al[i]-bl[i]);
    check(changed>1,"automation applied after specified sample");
    da.numSamples=0; da.numOutputs=0; da.outputs=nullptr; changes.clearQueue(); add(changes,voiceId(4,kTune),0,0.73);
    check(a.process(da)==kResultOk,"zero-sample flush without buffers");
    MemoryStream state; check(a.getState(&state)==kResultOk,"processor save"); state.seek(0,IBStream::kIBSeekSet,nullptr);
    Parameters p{}; check(readState(&state,p),"valid versioned state"); near(p[voiceId(4,kTune)],0.73,0,"flush persisted");
    LiarController ui; check(ui.initialize(nullptr)==kResultOk,"controller initialize");
    state.seek(0,IBStream::kIBSeekSet,nullptr); check(ui.setComponentState(&state)==kResultOk,"host state restores UI");
    near(ui.getParamNormalized(voiceId(4,kTune)),0.73,0,"UI state exact");
    MemoryStream truncated(state.getData(),state.getSize()-3);
    check(a.setState(&truncated)==kResultFalse,"truncated processor state rejected");
    MemoryStream after; a.getState(&after); after.seek(0,IBStream::kIBSeekSet,nullptr);
    Parameters unchanged{}; check(readState(&after,unchanged) && unchanged==p,"failed restore transactional");
    ui.terminate(); a.setProcessing(false); b.setProcessing(false); a.setActive(false); b.setActive(false); a.terminate(); b.terminate();
}
class Handler final:public IComponentHandler {
public:
    ParamID last=kParameterCount;
    tresult PLUGIN_API queryInterface(const TUID iid,void** out) override {
        if (FUnknownPrivate::iidEqual(iid,IComponentHandler::iid) || FUnknownPrivate::iidEqual(iid,FUnknown::iid)) { *out=this; return kResultOk; }
        *out=nullptr; return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API beginEdit(ParamID) override { return kResultOk; }
    tresult PLUGIN_API performEdit(ParamID id,ParamValue) override { last=id; return kResultOk; }
    tresult PLUGIN_API endEdit(ParamID) override { return kResultOk; }
    tresult PLUGIN_API restartComponent(int32) override { return kResultOk; }
};
void controllerAutomation() {
    LiarController c; check(c.initialize(nullptr)==kResultOk,"controller init"); Handler h; c.setComponentHandler(&h);
    c.setParamNormalized(kSelect,2/7.0); const double untouched=c.getParamNormalized(voiceId(3,kTune));
    c.beginEdit(kActiveBase+kTune); c.setParamNormalized(kActiveBase+kTune,0.8); c.performEdit(kActiveBase+kTune,0.8);
    check(h.last==voiceId(2,kTune),"slider automates stable per-oscillator ID");
    c.setParamNormalized(kSelect,3/7.0); c.setParamNormalized(kActiveBase+kTune,0.2); c.performEdit(kActiveBase+kTune,0.2);
    c.endEdit(kActiveBase+kTune);
    near(c.getParamNormalized(voiceId(2,kTune)),0.2,0,"in-flight gesture retains original oscillator");
    near(c.getParamNormalized(voiceId(3,kTune)),untouched,0,"selection cannot redirect in-flight automation");
    c.setParamNormalized(voiceId(3,kTune),0.6); near(c.getParamNormalized(kActiveBase+kTune),0.6,0,"host automation updates selected slider");
    String128 text{}; UString(text,128).fromAscii("2.5 kHz"); double n=0;
    check(c.getParamValueByString(kActiveBase+kTune,text,n)==kResultOk,"frequency text parse"); near(frequency(n),2500,1e-8,"exact kHz entry");
    UString(text,128).fromAscii("100% L"); check(c.getParamValueByString(kActiveBase+kPan,text,n)==kResultOk,"pan text parse"); near(n,0,0,"left pan entry");
    UString(text,128).fromAscii("-12.3 ct"); check(c.getParamValueByString(activeId(kFineTune),text,n)==kResultOk,"fine cents parse");
    near(fineCents(n),-12.3,1e-10,"fine cents exact");
    c.beginEdit(activeId(kFineTune)); c.setParamNormalized(activeId(kFineTune),n); c.performEdit(activeId(kFineTune),n); c.endEdit(activeId(kFineTune));
    check(h.last==voiceId(3,kFineTune),"fine tune automates per-voice ID");
    near(frequency(c.getParamNormalized(kPitchDisplayBase+3)),tunedFrequency(c.getParamNormalized(voiceId(3,kTune)),n),1e-8,"frequency summary includes fine offset");
    UString(text,128).fromAscii("0.5 s"); check(c.getParamValueByString(activeId(kAttack),text,n)==kResultOk,"attack seconds parse");
    near(envelopeSeconds(n),0.5,1e-12,"attack seconds exact");
    UString(text,128).fromAscii("25 ms"); check(c.getParamValueByString(activeId(kDecay),text,n)==kResultOk,"decay milliseconds parse");
    near(envelopeSeconds(n),0.025,1e-12,"decay milliseconds exact");
    const auto noteId=voiceId(0,kMidiNote);
    for (const auto& entry:std::vector<std::pair<const char*,int>>{{"A2",57},{"B2",59},{"C2",48},{"A3",69},{"C#3",61},{"Bb2",58},{"C-2",0},{"G8",127},{"57",57}}) {
        UString(text,128).fromAscii(entry.first); check(c.getParamValueByString(noteId,text,n)==kResultOk,"MIDI note name parse");
        check(midiNote(n)==entry.second,"MIDI note uses Live octave convention");
    }
    for (const char* invalid:{"Z2","A2junk","128","C-3"}) {
        UString(text,128).fromAscii(invalid); check(c.getParamValueByString(noteId,text,n)==kResultFalse,"invalid MIDI note rejected");
    }
    constexpr const char* expected[]={"A2","B2","C2","D2","E2","F2","G2","A3"};
    for (int v=0;v<kVoices;++v) {
        const auto id=voiceId(v,kMidiNote); check(c.getParamStringByValue(id,c.getParamNormalized(id),text)==kResultOk,"note display formatting");
        char ascii[32]{}; UString128(text).toAscii(ascii,sizeof(ascii)); check(std::string(ascii)==expected[v],"default MIDI note box text");
    }
    ParameterInfo info{}; check(c.getParameterInfo(1,info)==kResultOk && (info.flags&ParameterInfo::kCanAutomate),"voice settings exposed for automation");
    MemoryStream uiState; check(c.getState(&uiState)==kResultOk,"UI state save");
    c.setParamNormalized(kSelect,0); uiState.seek(0,IBStream::kIBSeekSet,nullptr); check(c.setState(&uiState)==kResultOk,"UI selection restore");
    near(c.getParamNormalized(kSelect),3/7.0,0,"selected oscillator retained");
    c.setComponentHandler(nullptr); c.terminate();
}
int main() {
    try {
        startupDefaults(); parameterAndWaveTests(); fineTuneAndState(); midiEnvelopes(); panGainAndGate(); routing(); renderedWaveShapes(); highFrequencyAndStress();
        processor<float>(kSample32); processor<double>(kSample64); controllerAutomation();
        midiProcessor<float>(kSample32); midiProcessor<double>(kSample64);
        std::cout<<"PASS: silent startup, fine tune, MIDI note attack/hold/decay, sample-offset note events, manual E override, overlapping notes, legacy state and automation compatibility, wave morph, pan/loud/mod matrix, alias rejection, 32/64-bit processing and UI edits.\n";
        return 0;
    } catch(const std::exception& e) { std::cerr<<"FAIL: "<<e.what()<<'\n'; return 1; }
}
