// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#pragma once
#include "LiarIDs.h"
#include "public.sdk/source/vst/vsteditcontroller.h"
#include "vstgui/plugin-bindings/vst3editor.h"

namespace liar {
class LiarController : public Steinberg::Vst::EditControllerEx1, public VSTGUI::VST3EditorDelegate {
public:
    LiarController();
    static Steinberg::FUnknown* createInstance(void*) { return static_cast<Steinberg::Vst::IEditController*>(new LiarController); }
    Steinberg::tresult PLUGIN_API initialize(Steinberg::FUnknown*) override;
    Steinberg::IPlugView* PLUGIN_API createView(Steinberg::FIDString) override;
    Steinberg::tresult PLUGIN_API setComponentState(Steinberg::IBStream*) override;
    Steinberg::tresult PLUGIN_API getState(Steinberg::IBStream*) override;
    Steinberg::tresult PLUGIN_API setState(Steinberg::IBStream*) override;
    Steinberg::tresult PLUGIN_API setParamNormalized(Steinberg::Vst::ParamID,Steinberg::Vst::ParamValue) override;
    Steinberg::tresult PLUGIN_API getParamStringByValue(Steinberg::Vst::ParamID,Steinberg::Vst::ParamValue,Steinberg::Vst::String128) override;
    Steinberg::tresult PLUGIN_API getParamValueByString(Steinberg::Vst::ParamID,Steinberg::Vst::TChar*,Steinberg::Vst::ParamValue&) override;
    Steinberg::tresult beginEdit(Steinberg::Vst::ParamID) override;
    Steinberg::tresult performEdit(Steinberg::Vst::ParamID,Steinberg::Vst::ParamValue) override;
    Steinberg::tresult endEdit(Steinberg::Vst::ParamID) override;
    VSTGUI::CView* verifyView(VSTGUI::CView*,const VSTGUI::UIAttributes&,const VSTGUI::IUIDescription*,VSTGUI::VST3Editor*) override;
    VSTGUI::IController* createSubController(VSTGUI::UTF8StringPtr,const VSTGUI::IUIDescription*,VSTGUI::VST3Editor*) override;
private:
    void syncActive();
    void syncPitch(int voice);
    Steinberg::Vst::ParamID editTarget(Steinberg::Vst::ParamID) const;
    int selected() const;
    std::array<Steinberg::Vst::ParamID,kActiveCount> editTargets_{};
};
}
