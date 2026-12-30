// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#include "LiarController.h"
#include "LiarState.h"
#include "pluginterfaces/base/ustring.h"
#include "vstgui/lib/controls/cautoanimation.h"
#include "vstgui/lib/controls/cbuttons.h"
#include "vstgui/uidescription/delegationcontroller.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace liar {
using namespace Steinberg;
using namespace Steinberg::Vst;
namespace {
constexpr int kSelectTag=300;
class Selector final : public VSTGUI::DelegationController {
public:
    Selector(VSTGUI::IController* base,LiarController& c):DelegationController(base),controller_(c) {}
    ~Selector() override {
        for (auto* b:buttons_) if (b) { if (b->getListener()==this) b->setListener(nullptr); b->forget(); }
    }
    VSTGUI::CView* verifyView(VSTGUI::CView* view,const VSTGUI::UIAttributes& a,const VSTGUI::IUIDescription* d) override {
        if (auto* b=dynamic_cast<VSTGUI::CTextButton*>(view)) {
            const int i=b->getTag()-kSelectTag;
            if (i>=0 && i<kVoices && !buttons_[i]) { b->remember(); buttons_[i]=b; b->setListener(this); }
        }
        sync(); return DelegationController::verifyView(view,a,d);
    }
    void valueChanged(VSTGUI::CControl* c) override {
        const int i=c ? c->getTag()-kSelectTag : -1;
        if (i<0 || i>=kVoices) { DelegationController::valueChanged(c); return; }
        const double n=i/7.0;
        controller_.beginEdit(kSelect); controller_.setParamNormalized(kSelect,n);
        controller_.performEdit(kSelect,n); controller_.endEdit(kSelect); sync();
    }
    void controlBeginEdit(VSTGUI::CControl*) override {}
    void controlEndEdit(VSTGUI::CControl*) override {}
private:
    void sync() {
        const int selected=selectedVoice(controller_.getParamNormalized(kSelect));
        for (int i=0;i<kVoices;++i) if (buttons_[i]) { buttons_[i]->setValue(i==selected?1.f:0.f); buttons_[i]->invalid(); }
    }
    LiarController& controller_;
    std::array<VSTGUI::CTextButton*,kVoices> buttons_{};
};
const char* slotName(int slot) {
    static constexpr const char* names[]={"Tune","Loud","Wave","Mod","Pan","Enable","Fine Tune","MIDI Note","Attack","Decay"};
    return slot>=0 && slot<kSlots ? names[slot] : "";
}
bool parseTriggerNote(const std::string& input,int& note) {
    std::string s;
    for (unsigned char ch:input) if (!std::isspace(ch)) s+=static_cast<char>(std::toupper(ch));
    if (s.empty()) return false;
    char* end=nullptr;
    if (s[0]>='0' && s[0]<='9') {
        const long value=std::strtol(s.c_str(),&end,10);
        if (*end || value<0 || value>127) return false;
        note=static_cast<int>(value); return true;
    }
    const auto position=std::string("C D EF G A B").find(s[0]);
    if (position==std::string::npos || s[0]==' ') return false;
    int semitone=static_cast<int>(position);
    size_t offset=1;
    if (offset<s.size() && (s[offset]=='#' || s[offset]=='B')) semitone+=s[offset++]=='#' ? 1 : -1;
    if (offset>=s.size()) return false;
    const long octave=std::strtol(s.c_str()+offset,&end,10);
    if (end==s.c_str()+offset || *end || octave < -3 || octave>9) return false;
    const long value=(octave+2)*12+semitone;
    if (value<0 || value>127) return false;
    note=static_cast<int>(value); return true;
}
}

LiarController::LiarController() { editTargets_.fill(kParameterCount); }
int LiarController::selected() const { return selectedVoice(const_cast<LiarController*>(this)->getParamNormalized(kSelect)); }
ParamID LiarController::editTarget(ParamID id) const {
    if (!isActive(id)) return id;
    const int index=static_cast<int>(id-kActiveBase);
    return editTargets_[index]<kParameterCount ? editTargets_[index] : voiceId(selected(),kActiveSlots[index]);
}
tresult PLUGIN_API LiarController::initialize(FUnknown* context) {
    auto result=EditControllerEx1::initialize(context); if (result!=kResultOk) return result;
    const auto p=defaults();
    auto add=[&](const char* name,ParamID id,double value,int flags,int steps=0) {
        UString128 text; text.fromAscii(name);
        parameters.addParameter(text,STR16(""),steps,value,flags,id);
    };
    add("Oscillator select",kSelect,0,ParameterInfo::kIsHidden,7);
    auto addVoice=[&](int v,int slot) {
        char name[64]; std::snprintf(name,sizeof(name),"Osc %d %s",v+1,slotName(slot));
        add(name,voiceId(v,slot),p[voiceId(v,slot)],ParameterInfo::kCanAutomate,slot==kEnabled ? 1 : slot==kMidiNote ? 127 : 0);
    };
    for (int v=0;v<kVoices;++v) for (int slot=0;slot<kLegacySlots;++slot) addVoice(v,slot);
    for (int row=0;row<kVoices;++row) for (int col=0;col<kVoices;++col) {
        char name[64]; std::snprintf(name,sizeof(name),"Mod output %d to input %d",col+1,row+1);
        add(name,routeId(col,row),0,ParameterInfo::kCanAutomate,1);
    }
    add("Output mute",kMute,0,ParameterInfo::kCanAutomate,1);
    for (int v=0;v<kVoices;++v) for (int slot=kLegacySlots;slot<kSlots;++slot) addVoice(v,slot);
    for (int index=0;index<kActiveCount;++index) {
        const int slot=kActiveSlots[index];
        add(slotName(slot),kActiveBase+index,p[voiceId(0,slot)],ParameterInfo::kIsHidden);
    }
    for (int v=0;v<kVoices;++v) {
        char name[64]; std::snprintf(name,sizeof(name),"Osc %d Frequency",v+1);
        add(name,kPitchDisplayBase+v,0,ParameterInfo::kIsHidden|ParameterInfo::kIsReadOnly);
        syncPitch(v);
    }
    syncActive(); return kResultOk;
}
IPlugView* PLUGIN_API LiarController::createView(FIDString type) {
    return FIDStringsEqual(type,ViewType::kEditor) ? new VSTGUI::VST3Editor(this,"view","liar.uidesc") : nullptr;
}
VSTGUI::CView* LiarController::verifyView(VSTGUI::CView* v,const VSTGUI::UIAttributes& a,const VSTGUI::IUIDescription* d,VSTGUI::VST3Editor* e) {
    if (auto* animation=dynamic_cast<VSTGUI::CAutoAnimation*>(v)) { animation->openWindow(); animation->setMouseEnabled(false); }
    return VST3EditorDelegate::verifyView(v,a,d,e);
}
VSTGUI::IController* LiarController::createSubController(VSTGUI::UTF8StringPtr name,const VSTGUI::IUIDescription* d,VSTGUI::VST3Editor* e) {
    if (name && std::strcmp(name,"LiarSelector")==0) return new Selector(e,*this);
    return VST3EditorDelegate::createSubController(name,d,e);
}
void LiarController::syncActive() {
    for (int index=0;index<kActiveCount;++index)
        EditControllerEx1::setParamNormalized(kActiveBase+index,getParamNormalized(voiceId(selected(),kActiveSlots[index])));
}
void LiarController::syncPitch(int v) {
    const double hz=tunedFrequency(getParamNormalized(voiceId(v,kTune)),getParamNormalized(voiceId(v,kFineTune)));
    EditControllerEx1::setParamNormalized(kPitchDisplayBase+v,tuneNormalized(hz));
}
tresult PLUGIN_API LiarController::setParamNormalized(ParamID id,ParamValue value) {
    if ((!isActive(id) && id>=kParameterCount) || !std::isfinite(value)) return kInvalidArgument;
    const ParamID actual=editTarget(id);
    const auto result=EditControllerEx1::setParamNormalized(actual,canonical(actual,value));
    if (isVoiceParam(actual) && (slotFor(actual)==kTune || slotFor(actual)==kFineTune)) syncPitch(voiceFor(actual));
    if (actual==kSelect || (isVoiceParam(actual) && voiceFor(actual)==selected())) syncActive();
    return result;
}
tresult LiarController::beginEdit(ParamID id) {
    if (isActive(id)) editTargets_[id-kActiveBase]=voiceId(selected(),kActiveSlots[id-kActiveBase]);
    return EditControllerEx1::beginEdit(editTarget(id));
}
tresult LiarController::performEdit(ParamID id,ParamValue value) {
    const auto target=editTarget(id);
    return EditControllerEx1::performEdit(target,canonical(target,value));
}
tresult LiarController::endEdit(ParamID id) {
    const auto result=EditControllerEx1::endEdit(editTarget(id));
    if (isActive(id)) editTargets_[id-kActiveBase]=kParameterCount;
    return result;
}
tresult PLUGIN_API LiarController::setComponentState(IBStream* stream) {
    Parameters p{}; if (!readState(stream,p)) return kResultFalse;
    for (uint32_t id=0;id<kParameterCount;++id) EditControllerEx1::setParamNormalized(id,p[id]);
    for (int v=0;v<kVoices;++v) syncPitch(v);
    syncActive(); return kResultOk;
}
tresult PLUGIN_API LiarController::getState(IBStream* stream) {
    if (!stream) return kResultFalse;
    IBStreamer s(stream,kLittleEndian);
    return s.writeInt32u(0x4C554931) && s.writeInt32u(selected()) ? kResultOk : kResultFalse;
}
tresult PLUGIN_API LiarController::setState(IBStream* stream) {
    if (!stream) return kResultFalse;
    IBStreamer s(stream,kLittleEndian); uint32 magic=0,index=0;
    if (!s.readInt32u(magic) || !s.readInt32u(index) || magic!=0x4C554931 || index>=kVoices) return kResultFalse;
    EditControllerEx1::setParamNormalized(kSelect,index/7.0); syncActive(); return kResultOk;
}
tresult PLUGIN_API LiarController::getParamStringByValue(ParamID id,ParamValue n,String128 out) {
    if (!std::isfinite(n)) return kInvalidArgument;
    char text[80]{}; const int slot=slotFor(id); n=clamp01(n);
    if (id==kSelect) std::snprintf(text,sizeof(text),"%d",selectedVoice(n)+1);
    else if (isSwitch(id)) std::snprintf(text,sizeof(text),"%s",n>=0.5?"On":"Off");
    else if (slot==kMidiNote) {
        static constexpr const char* names[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
        const int note=midiNote(n); std::snprintf(text,sizeof(text),"%s%d",names[note%12],note/12-2);
    } else if (slot==kFineTune) std::snprintf(text,sizeof(text),"%+.1f ct",fineCents(n));
    else if (slot==kAttack || slot==kDecay) {
        const double seconds=envelopeSeconds(n);
        if (seconds<1) std::snprintf(text,sizeof(text),"%.1f ms",1000*seconds);
        else std::snprintf(text,sizeof(text),"%.2f s",seconds);
    } else if (slot==kTune || (id>=kPitchDisplayBase && id<kPitchDisplayBase+kVoices)) {
        const double hz=frequency(n);
        if (hz>=1000) std::snprintf(text,sizeof(text),"%.3f kHz",hz/1000);
        else std::snprintf(text,sizeof(text),"%.2f Hz",hz);
    } else if (slot==kGain) {
        if (n<=0) std::snprintf(text,sizeof(text),"-inf dB");
        else std::snprintf(text,sizeof(text),"%.1f dB",gainDb(n));
    } else if (slot==kWave || slot==kFeedback) std::snprintf(text,sizeof(text),"%.1f%%",100*n);
    else if (slot==kPan) {
        if (std::abs(n-0.5)<0.0001) std::snprintf(text,sizeof(text),"Center");
        else std::snprintf(text,sizeof(text),"%.0f%% %s",200*std::abs(n-0.5),n<0.5?"L":"R");
    } else return kInvalidArgument;
    UString(out,str16BufferSize(String128)).fromAscii(text); return kResultOk;
}
tresult PLUGIN_API LiarController::getParamValueByString(ParamID id,TChar* text,ParamValue& value) {
    if (!text) return kInvalidArgument;
    char ascii[96]{}; UString128(text).toAscii(ascii,sizeof(ascii));
    std::string s(ascii);
    for (char& c:s) c=static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    const int slot=slotFor(id);
    if (slot==kMidiNote) {
        int note=0; if (!parseTriggerNote(s,note)) return kResultFalse;
        value=noteNormalized(note); return kResultOk;
    }
    if (slot==kPan && s.find("CENTER")!=std::string::npos) { value=0.5; return kResultOk; }
    if (slot==kGain && s.find("-INF")!=std::string::npos) { value=0; return kResultOk; }
    if (isSwitch(id)) {
        if (s=="ON" || s=="1") { value=1; return kResultOk; }
        if (s=="OFF" || s=="0") { value=0; return kResultOk; }
        return kResultFalse;
    }
    char* end=nullptr; double parsed=std::strtod(ascii,&end);
    if (end==ascii || !std::isfinite(parsed)) return kResultFalse;
    if (id==kSelect) value=std::clamp(std::round(parsed)-1,0.0,7.0)/7.0;
    else if (slot==kTune) value=tuneNormalized(parsed*(s.find("KHZ")!=std::string::npos?1000.0:1.0));
    else if (slot==kGain) value=gainNormalized(parsed);
    else if (slot==kFineTune) value=fineNormalized(parsed);
    else if (slot==kAttack || slot==kDecay)
        value=envelopeNormalized(parsed*(s.find('S')!=std::string::npos && s.find("MS")==std::string::npos ? 1.0 : 0.001));
    else if (slot==kWave || slot==kFeedback) value=clamp01(parsed/100.0);
    else if (slot==kPan) {
        if (s.find('L')!=std::string::npos) parsed=-std::abs(parsed);
        value=clamp01(0.5+parsed/200.0);
    } else return kResultFalse;
    return kResultOk;
}
} // namespace liar
