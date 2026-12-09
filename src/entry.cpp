#include "PluginProcessor.h"
#include "PluginController.h"
#include "public.sdk/source/main/pluginfactory.h"

BEGIN_FACTORY_DEF("Flow Music", "https://flowmusic.app", "mailto:support@flowmusic.app")

    DEF_CLASS2(INLINE_UID_FROM_FUID(PolyGlide::PluginProcessorUID),
               PClassInfo::kManyInstances,
               kVstAudioEffectClass,
               "PolyGlide-DreamSynth",
               Steinberg::Vst::kDistributable,
               Steinberg::Vst::PlugType::kInstrumentSynth,
               "1.0.0",
               kVstVersionString,
               PolyGlide::PluginProcessor::createInstance)

    DEF_CLASS2(INLINE_UID_FROM_FUID(PolyGlide::PluginControllerUID),
               PClassInfo::kManyInstances,
               kVstComponentControllerClass,
               "PolyGlide-DreamSynthController",
               0,
               "",
               "1.0.0",
               kVstVersionString,
               PolyGlide::PluginController::createInstance)

END_FACTORY

#ifdef _WIN32
#include "public.sdk/source/main/dllmain.cpp"
#endif
