// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#include "LiarController.h"
#include "LiarProcessor.h"
#include "public.sdk/source/main/pluginfactory.h"
using namespace liar;
using namespace Steinberg;
using namespace Steinberg::Vst;
#ifdef LIAR_DEBUG
#define LIAR_PLUGIN_NAME "Debug Liar"
#else
#define LIAR_PLUGIN_NAME "Liar"
#endif
BEGIN_FACTORY_DEF("VirtualRobot","https://virtualrobot.net/","info@virtualrobot.net")
DEF_CLASS2(INLINE_UID_FROM_FUID(kProcessorUID),PClassInfo::kManyInstances,kVstAudioEffectClass,
    LIAR_PLUGIN_NAME,Vst::kDistributable,PlugType::kInstrumentSynth,kVersion,kVstVersionString,LiarProcessor::createInstance)
DEF_CLASS2(INLINE_UID_FROM_FUID(kControllerUID),PClassInfo::kManyInstances,kVstComponentControllerClass,
    LIAR_PLUGIN_NAME " Controller",0,"",kVersion,kVstVersionString,LiarController::createInstance)
END_FACTORY
