#pragma once
#include "public.sdk/source/vst/vstguieditor.h"
#include "vstgui/vstgui.h"
#include <map>
#include <vector>

namespace PolyGlide {

class VectorToggle;

class PolyGlideEditor : public Steinberg::Vst::VSTGUIEditor, public VSTGUI::IControlListener 
{
public:
    explicit PolyGlideEditor(void* controller);
    bool PLUGIN_API open(void* parent, const VSTGUI::PlatformType& platformType = VSTGUI::PlatformType::kDefaultNative) SMTG_OVERRIDE;
    void PLUGIN_API close() SMTG_OVERRIDE;
    void valueChanged(VSTGUI::CControl* pControl) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setParamNormalized(Steinberg::Vst::ParamID tag, Steinberg::Vst::ParamValue value);

    void saveUserPreset();
    void loadUserPreset();

private:
    void addSectionBox(VSTGUI::CFrame* frame, VSTGUI::CCoord x, VSTGUI::CCoord y, VSTGUI::CCoord w, VSTGUI::CCoord h, const char* title);
    void addPowerToggle(VSTGUI::CFrame* frame, VSTGUI::CCoord x, VSTGUI::CCoord y, Steinberg::Vst::ParamID tag, const char* label);
    void addRotaryKnob(VSTGUI::CFrame* frame, VSTGUI::CCoord x, VSTGUI::CCoord y, Steinberg::Vst::ParamID tag, const char* label);
    void addVerticalSlider(VSTGUI::CFrame* frame, VSTGUI::CCoord x, VSTGUI::CCoord y, VSTGUI::CCoord h, Steinberg::Vst::ParamID tag, const char* label);
    void addDropdownSlot(VSTGUI::CFrame* frame, VSTGUI::CCoord x, VSTGUI::CCoord y, VSTGUI::CCoord w, Steinberg::Vst::ParamID tag, const char* label);
    void syncValueBox(Steinberg::Vst::ParamID tag, float norm);
    void setReadmeVisible(bool show);

    std::vector<VSTGUI::CControl*> controls;
    std::map<Steinberg::Vst::ParamID, VSTGUI::CTextEdit*> valueBoxes;
    VectorToggle* loadPresetBtn = nullptr;
    VectorToggle* readmeBtn = nullptr;
    VectorToggle* readmeCloseBtn = nullptr;
    VSTGUI::CViewContainer* readmeOverlay = nullptr;
};

} // namespace PolyGlide
