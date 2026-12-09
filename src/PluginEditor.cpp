#include "PluginEditor.h"
#include "PluginController.h"
#include "pluginterfaces/base/ustring.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <filesystem>

namespace PolyGlide
{

    using namespace VSTGUI;

    enum ActionTags : int32_t
{
    kSavePresetTag = 9000,
    kLoadPresetTag = 9001,
    kLoadWave1Tag = 9002,
    kLoadWave2Tag = 9003,
    kReadmeTag = 9004,
    kReadmeCloseTag = 9005,
    kTextEditBase = 10000
};

    class VectorKnob : public CControl
    {
    public:
        VectorKnob(const CRect &size, IControlListener *listener, int32_t tag)
            : CControl(size, listener, tag) {}

        void draw(CDrawContext *context) override
        {
            context->setDrawMode(kAntiAliasing);
            CRect r = getViewSize();
            CPoint center = r.getCenter();
            CCoord radius = 17.0;

            context->setFrameColor(CColor(35, 53, 84, 255));
            context->setLineWidth(3.0);
            context->drawArc(CRect(center.x - radius, center.y - radius, center.x + radius, center.y + radius), 135.f, 405.f);

            float norm = getValueNormalized();
            float endAngle = 135.f + norm * 270.f;
            context->setFrameColor(CColor(0, 229, 255, 255));
            context->drawArc(CRect(center.x - radius, center.y - radius, center.x + radius, center.y + radius), 135.f, endAngle);

            CCoord capR = radius * 0.72;
            context->setFillColor(CColor(16, 26, 48, 255));
            context->setFrameColor(CColor(58, 80, 107, 255));
            context->setLineWidth(1.5);
            context->drawEllipse(CRect(center.x - capR, center.y - capR, center.x + capR, center.y + capR), kDrawFilledAndStroked);

            double rad = (135.0 + norm * 270.0) * 3.14159265 / 180.0;
            CPoint p1(center.x + std::cos(rad) * (capR * 0.25), center.y + std::sin(rad) * (capR * 0.25));
            CPoint p2(center.x + std::cos(rad) * (capR * 0.88), center.y + std::sin(rad) * (capR * 0.88));
            context->setFrameColor(CColor(255, 255, 255, 255));
            context->setLineWidth(2.0);
            context->drawLine(p1, p2);

            setDirty(false);
        }

        CMouseEventResult onMouseDown(CPoint &where, const CButtonState &buttons) override
        {
            if (buttons.isLeftButton())
            {
                lastY = where.y;
                beginEdit();
                return kMouseEventHandled;
            }
            return kMouseEventNotHandled;
        }

        CMouseEventResult onMouseMoved(CPoint &where, const CButtonState &buttons) override
        {
            if (isEditing())
            {
                float speed = buttons.isShiftSet() ? 0.001f : 0.005f;
                float delta = static_cast<float>(lastY - where.y) * speed;
                lastY = where.y;
                setValueNormalized(std::max(0.0f, std::min(1.0f, getValueNormalized() + delta)));
                valueChanged();
                invalid();
                return kMouseEventHandled;
            }
            return kMouseEventNotHandled;
        }

        CMouseEventResult onMouseUp(CPoint &where, const CButtonState &buttons) override
        {
            if (isEditing())
            {
                endEdit();
                return kMouseEventHandled;
            }
            return kMouseEventNotHandled;
        }

        CLASS_METHODS(VectorKnob, CControl)
    private:
        CCoord lastY = 0;
    };

    class VectorSlider : public CControl
    {
    public:
        VectorSlider(const CRect &size, IControlListener *listener, int32_t tag)
            : CControl(size, listener, tag) {}

        void draw(CDrawContext *context) override
        {
            context->setDrawMode(kAntiAliasing);
            CRect r = getViewSize();
            CRect trackRect(r.left + 14, r.top + 2, r.right - 14, r.bottom - 2);

            context->setFillColor(CColor(11, 19, 43, 255));
            context->setFrameColor(CColor(58, 80, 107, 255));
            context->setLineWidth(1.2);
            context->drawRect(trackRect, kDrawFilledAndStroked);

            float norm = getValueNormalized();
            CCoord fillTop = trackRect.bottom - norm * trackRect.getHeight();
            CRect fillRect(trackRect.left + 2, fillTop, trackRect.right - 2, trackRect.bottom - 1);
            context->setFillColor(CColor(0, 180, 216, 220));
            context->drawRect(fillRect, kDrawFilled);

            CRect thumbRect(trackRect.left - 5, fillTop - 4, trackRect.right + 5, fillTop + 4);
            context->setFillColor(CColor(224, 251, 252, 255));
            context->setFrameColor(CColor(0, 229, 255, 255));
            context->drawRect(thumbRect, kDrawFilledAndStroked);

            setDirty(false);
        }

        CMouseEventResult onMouseDown(CPoint &where, const CButtonState &buttons) override
        {
            if (buttons.isLeftButton())
            {
                beginEdit();
                updateFromY(where.y);
                return kMouseEventHandled;
            }
            return kMouseEventNotHandled;
        }

        CMouseEventResult onMouseMoved(CPoint &where, const CButtonState &buttons) override
        {
            if (isEditing())
            {
                updateFromY(where.y);
                return kMouseEventHandled;
            }
            return kMouseEventNotHandled;
        }
        CMouseEventResult onMouseUp(CPoint &where, const CButtonState &buttons) override
        {
            if (isEditing())
            {
                endEdit();
                return kMouseEventHandled;
            }
            return kMouseEventNotHandled;
        }

        CLASS_METHODS(VectorSlider, CControl)
    private:
        void updateFromY(CCoord y)
        {
            CRect r = getViewSize();
            CCoord top = r.top + 2;
            CCoord bottom = r.bottom - 2;
            float norm = 1.0f - static_cast<float>((y - top) / (bottom - top));
            setValueNormalized(std::max(0.0f, std::min(1.0f, norm)));
            valueChanged();
            invalid();
        }
    };

class VectorToggle : public CControl {
public:
    VectorToggle(const CRect& size, IControlListener* listener, int32_t tag, const char* txt, bool momentary = false)
        : CControl(size, listener, tag), label(txt), isMomentary(momentary) {}

    void setLabel(const std::string& newLabel, bool highlight = false) {
        label = newLabel;
        isHighlighted = highlight;
        invalid();
    }

    void draw(CDrawContext* context) override {
        context->setDrawMode(kAntiAliasing);
        CRect r = getViewSize();
        bool on = getValueNormalized() >= 0.5f;

        if (isHighlighted) {
            context->setFillColor(CColor(255, 165, 0, 255));
            context->setFrameColor(CColor(255, 210, 128, 255));
            context->setLineWidth(1.2);
            context->drawRect(r, kDrawFilledAndStroked);

            context->setFont(kNormalFontSmaller);
            context->setFontColor(CColor(0, 0, 0, 255));
            context->drawString(label.c_str(), r, kCenterText);
        } else {
            context->setFillColor(on ? CColor(0, 180, 216, 255) : CColor(20, 33, 61, 255));
            context->setFrameColor(on ? CColor(144, 224, 239, 255) : CColor(58, 80, 107, 255));
            context->setLineWidth(1.2);
            context->drawRect(r, kDrawFilledAndStroked);

            context->setFont(kNormalFontSmaller);
            context->setFontColor(on ? CColor(11, 19, 43, 255) : CColor(180, 197, 228, 255));
            context->drawString(label.c_str(), r, kCenterText);
        }
        setDirty(false);
    }

    CMouseEventResult onMouseDown(CPoint& where, const CButtonState& buttons) override {
        if (buttons.isLeftButton()) {
            beginEdit();
            if (isMomentary) {
                setValueNormalized(1.0f);
                valueChanged();
                setValueNormalized(0.0f);
            } else {
                setValueNormalized(getValueNormalized() >= 0.5f ? 0.0f : 1.0f);
                valueChanged();
            }
            endEdit();
            invalid();
            return kMouseEventHandled;
        }
        return kMouseEventNotHandled;
    }

    CLASS_METHODS(VectorToggle, CControl)
private:
    std::string label;
    bool isMomentary = false;
    bool isHighlighted = false;
};

    PolyGlideEditor::PolyGlideEditor(void *controller)
        : VSTGUIEditor(controller)
    {
        Steinberg::ViewRect viewRect(0, 0, 920, 580);
        setRect(viewRect);
    }

    bool PLUGIN_API PolyGlideEditor::open(void *parent, const PlatformType &platformType)
    {
        CRect frameSize(0, 0, 920, 580);
        auto *newFrame = new CFrame(frameSize, this);
        newFrame->setBackgroundColor(CColor(11, 19, 43, 255));

        auto *pgCtrl = dynamic_cast<PluginController *>(controller.get());
        std::string presetTitle = pgCtrl ? pgCtrl->currentPresetName : "LOAD PRESET";

        CRect headerRect(12, 8, 620, 42);
        auto *headerLabel = new CTextLabel(headerRect, "POLYGLIDE - DREAMSYNTH   |   POLYPHONIC CHORD GLIDE & 3-FILTER ENGINE");
        headerLabel->setBackColor(CColor(20, 33, 61, 255));
        headerLabel->setFrameColor(CColor(0, 229, 255, 180));
        headerLabel->setFontColor(CColor(0, 229, 255, 255));
        headerLabel->setFont(kNormalFontBig);
        newFrame->addView(headerLabel);
        readmeBtn = new VectorToggle(CRect(626, 11, 694, 39), this, kReadmeTag, "README", true);
        newFrame->addView(readmeBtn);
        auto *saveBtn = new VectorToggle(CRect(700, 11, 780, 39), this, kSavePresetTag, "SAVE PRESET", true);
        loadPresetBtn = new VectorToggle(CRect(786, 11, 908, 39), this, kLoadPresetTag, presetTitle.c_str(), true);
        newFrame->addView(saveBtn);
        newFrame->addView(loadPresetBtn);
        if (presetTitle != "LOAD PRESET") {
        loadPresetBtn->setLabel(presetTitle, true);
        }


        // ROW 1: OSC 1 | OSC 2 | AUX (RING & NOISE) | PITCH ENV & LFO
        addSectionBox(newFrame, 12, 52, 235, 165, "OSCILLATOR 1");
        auto *loadW1 = new VectorToggle(CRect(124, 57, 180, 75), this, kLoadWave1Tag, "LOAD WAV", true);
        newFrame->addView(loadW1);
        addPowerToggle(newFrame, 185, 57, kOsc1OnId, "ON");
        addDropdownSlot(newFrame, 20, 82, 218, kOsc1WaveId, "WAVEFORM");
        if (pgCtrl && pgCtrl->hasCustomWave[0])
        {
            if (auto *menu = dynamic_cast<COptionMenu *>(controls.back()))
            {
                if (auto *entry = menu->getEntry(11))
                {
                    entry->setTitle(pgCtrl->customWaveName[0].c_str());
                }
            }
        }
        addRotaryKnob(newFrame, 30, 124, kOsc1VolId, "VOL");
        addRotaryKnob(newFrame, 105, 124, kOsc1TuneId, "FINE");
        addRotaryKnob(newFrame, 180, 124, kOsc1AipsId, "AIPS");

        addSectionBox(newFrame, 257, 52, 235, 165, "OSCILLATOR 2");
        auto *loadW2 = new VectorToggle(CRect(369, 57, 425, 75), this, kLoadWave2Tag, "LOAD WAV", true);
        newFrame->addView(loadW2);
        addPowerToggle(newFrame, 430, 57, kOsc2OnId, "ON");
        addDropdownSlot(newFrame, 265, 82, 218, kOsc2WaveId, "WAVEFORM");
        if (pgCtrl && pgCtrl->hasCustomWave[1])
        {
            if (auto *menu = dynamic_cast<COptionMenu *>(controls.back()))
            {
                if (auto *entry = menu->getEntry(11))
                {
                    entry->setTitle(pgCtrl->customWaveName[1].c_str());
                }
            }
        }

        addRotaryKnob(newFrame, 275, 124, kOsc2VolId, "VOL");
        addRotaryKnob(newFrame, 350, 124, kOsc2TuneId, "FINE");
        addRotaryKnob(newFrame, 425, 124, kOsc2AipsId, "AIPS");

        addSectionBox(newFrame, 502, 52, 165, 165, "RING & NOISE");
        addPowerToggle(newFrame, 514, 82, kRingOnId, "RING");
        addRotaryKnob(newFrame, 520, 114, kRingVolId, "LEVEL");
        addPowerToggle(newFrame, 594, 82, kNoiseOnId, "NOISE");
        addRotaryKnob(newFrame, 600, 114, kNoiseVolId, "LEVEL");

        addSectionBox(newFrame, 677, 52, 231, 165, "PITCH ENV & LFO");
        addRotaryKnob(newFrame, 686, 100, kPitchEnvAmtId, "ENV AMT");
        addRotaryKnob(newFrame, 741, 100, kPitchEnvDecId, "DECAY");
        addRotaryKnob(newFrame, 796, 100, kPitchLfoRateId, "LFO HZ");
        addRotaryKnob(newFrame, 851, 100, kPitchLfoAmtId, "LFO AMT");
        // ROW 2: FILTER 1 | FILTER 2 | FILTER 3 | FILTER ADSR & LFO
        addSectionBox(newFrame, 12, 227, 215, 170, "FILTER 1");
        addPowerToggle(newFrame, 165, 232, kF1OnId, "ON");
        addDropdownSlot(newFrame, 20, 256, 198, kF1TypeId, "MODE");
        addRotaryKnob(newFrame, 28, 300, kF1CutoffId, "FREQ");
        addRotaryKnob(newFrame, 96, 300, kF1ResoId, "RESO");
        addRotaryKnob(newFrame, 164, 300, kF1EnvAmtId, "ENV");

        addSectionBox(newFrame, 237, 227, 225, 170, "FILTER 2");
        addPowerToggle(newFrame, 355, 232, kF2RouteF1Id, "SER F1");
        addPowerToggle(newFrame, 405, 232, kF2OnId, "ON");
        addDropdownSlot(newFrame, 245, 256, 208, kF2TypeId, "MODE");
        addRotaryKnob(newFrame, 275, 300, kF2CutoffId, "FREQ");
        addRotaryKnob(newFrame, 375, 300, kF2ResoId, "RESO");

        addSectionBox(newFrame, 472, 227, 225, 170, "FILTER 3");
        addPowerToggle(newFrame, 590, 232, kF3RouteF2Id, "SER F2");
        addPowerToggle(newFrame, 640, 232, kF3OnId, "ON");
        addDropdownSlot(newFrame, 480, 256, 208, kF3TypeId, "MODE");
        addRotaryKnob(newFrame, 510, 300, kF3CutoffId, "FREQ");
        addRotaryKnob(newFrame, 610, 300, kF3ResoId, "RESO");

        addSectionBox(newFrame, 707, 227, 201, 170, "FILTER ENV & LFO");
        addRotaryKnob(newFrame, 714, 248, kFiltAttackId, "ATK");
        addRotaryKnob(newFrame, 761, 248, kFiltDecayId, "DEC");
        addRotaryKnob(newFrame, 808, 248, kFiltSustainId, "SUS");
        addRotaryKnob(newFrame, 855, 248, kFiltReleaseId, "REL");
        addRotaryKnob(newFrame, 745, 322, kFiltLfoRateId, "LFO HZ");
        addRotaryKnob(newFrame, 822, 322, kFiltLfoAmtId, "LFO AMT");

        // ROW 3: POLY GLIDE & MASTER | AMP ENVELOPE | DISTORTION & DELAY
        addSectionBox(newFrame, 12, 407, 290, 162, "POLYPHONIC CHORD GLIDE & MASTER");
        addPowerToggle(newFrame, 225, 412, kGlideModeId, "GLIDE ON");
        addRotaryKnob(newFrame, 40, 452, kMasterGlideId, "GLIDE MS");
        addRotaryKnob(newFrame, 130, 452, kMasterVolId, "MASTER");
        addRotaryKnob(newFrame, 220, 452, kFxDelayId, "DELAY");

        addSectionBox(newFrame, 312, 407, 340, 162, "AMP ENVELOPE (ADSR)");
        addVerticalSlider(newFrame, 355, 430, 88, kAmpAttackId, "ATTACK");
        addVerticalSlider(newFrame, 430, 430, 88, kAmpDecayId, "DECAY");
        addVerticalSlider(newFrame, 505, 430, 88, kAmpSustainId, "SUSTAIN");
        addVerticalSlider(newFrame, 580, 430, 88, kAmpReleaseId, "RELEASE");

        addSectionBox(newFrame, 662, 407, 246, 162, "DISTORTION DRIVE");
        addPowerToggle(newFrame, 845, 412, kDistOnId, "ON");
        addRotaryKnob(newFrame, 755, 452, kDistDriveId, "DRIVE");

        // README POP-OUT OVERLAY
        readmeOverlay = new CViewContainer(frameSize);
        readmeOverlay->setBackgroundColor(CColor(5, 9, 20, 215));

        CRect modalRect(70, 48, 850, 532); // 780 x 484 centered
        auto *modalCard = new CViewContainer(modalRect);
        modalCard->setBackgroundColor(CColor(15, 25, 50, 255));

        auto *modalBorder = new CTextLabel(CRect(0, 0, 780, 484), "");
        modalBorder->setBackColor(CColor(15, 25, 50, 255));
        modalBorder->setFrameColor(CColor(0, 229, 255, 200));
        modalBorder->setMouseEnabled(false);
        modalCard->addView(modalBorder);

        auto *modalTitle = new CTextLabel(CRect(16, 12, 670, 40), "POLYGLIDE-DREAMSYNTH   |   README & OVERVIEW");
        modalTitle->setBackColor(CColor(0, 0, 0, 0));
        modalTitle->setFrameColor(CColor(0, 0, 0, 0));
        modalTitle->setFontColor(CColor(0, 229, 255, 255));
        modalTitle->setFont(kNormalFontBig);
        modalTitle->setHoriAlign(kLeftText);
        modalTitle->setMouseEnabled(false);
        modalCard->addView(modalTitle);

        readmeCloseBtn = new VectorToggle(CRect(684, 14, 764, 42), this, kReadmeCloseTag, "CLOSE", true);
        modalCard->addView(readmeCloseBtn);

        const char *leftColText =
            "MAIN IDEA & PURPOSE\n"
            "Traditional portamento is almost always locked to monophonic leads, forcing chords to jump abruptly from one voicing to the next. PolyGlide-DreamSynth brings fluid, liquid pitch-gliding to full polyphony—allowing individual voices in a chord or drone arrangement to drift and resolve organically into new harmonies.\n\n"
            "Designed specifically with ambient production, slow-moving chord progressions, and MuLab 10 workflows in mind, it strips away menu-diving clutter in favor of immediate sonic sculpting.\n\n"
            "KEY FEATURES\n"
            "• 8-Voice Polyphonic Glide Engine: Per-voice portamento (Glide MS) with smooth trajectory control for natural string and vocal-like phrasing.\n\n"
            "• Dual Oscillators: OSC 1 & OSC 2 with custom WAV loading, fine detune, volume, and AIPS shaping."; 

        const char *rightColText =
            "• Ring & Noise Aux: Built-in ring modulation and noise generator for gritty harmonics and atmospheric air.\n\n"
            "• 3-Filter Routing Engine: Three multimode resonant filters (Filter 1, 2, 3) with optional serial routing (SER F1 / SER F2) plus dedicated Filter ADSR & LFO.\n\n"
            "• Pitch & Amp Modulation: Pitch Envelope & LFO paired with a long-tail Amplitude ADSR for slow ambient swells.\n\n"
            "• Master, Delay & Drive: Polyphonic chord glide toggle, stereo master output, delay, and distortion drive.\n\n"
            "• DAW Integration: Native 64-bit VST3 built for MuLab 10 with full host automation and Save/Load Preset support.\n\n"
            "• Preset Format (.pgpreset): Compact binary patch file storing raw 32-bit float parameter states for instant recall via SAVE / LOAD PRESET (binary format—do not edit in a text editor).";

        auto *leftBody = new CMultiLineTextLabel(CRect(16, 52, 384, 468));
        leftBody->setLineLayout(CMultiLineTextLabel::LineLayout::wrap);
        leftBody->setBackColor(CColor(9, 14, 28, 255));
        leftBody->setFrameColor(CColor(0, 229, 255, 90));
        leftBody->setFontColor(CColor(220, 232, 245, 255));
        leftBody->setFont(kNormalFont);
        leftBody->setHoriAlign(kLeftText);
        leftBody->setTextInset(CPoint(12, 12));
        leftBody->setText(leftColText);
        leftBody->setMouseEnabled(false);
        modalCard->addView(leftBody);

        auto *rightBody = new CMultiLineTextLabel(CRect(396, 52, 764, 468));
        rightBody->setLineLayout(CMultiLineTextLabel::LineLayout::wrap);
        rightBody->setBackColor(CColor(9, 14, 28, 255));
        rightBody->setFrameColor(CColor(0, 229, 255, 90));
        rightBody->setFontColor(CColor(220, 232, 245, 255));
        rightBody->setFont(kNormalFont);
        rightBody->setHoriAlign(kLeftText);
        rightBody->setTextInset(CPoint(12, 12));
        rightBody->setText(rightColText);
        rightBody->setMouseEnabled(false);
        modalCard->addView(rightBody);

        readmeOverlay->addView(modalCard);
        readmeOverlay->setVisible(false);
        newFrame->addView(readmeOverlay);

        newFrame->open(parent, platformType);
        frame = newFrame;

        for (auto *ctrl : controls)
        {
            auto tag = static_cast<Steinberg::Vst::ParamID>(ctrl->getTag());
            float norm = static_cast<float>(controller->getParamNormalized(tag));
            ctrl->setValueNormalized(norm);
            syncValueBox(tag, norm);
        }
        return true;
    }

    void PLUGIN_API PolyGlideEditor::close()
    {
        controls.clear();
        valueBoxes.clear();
        loadPresetBtn = nullptr;
        readmeBtn = nullptr;
        readmeCloseBtn = nullptr;
        readmeOverlay = nullptr;
        if (frame)
        {
            frame->forget();
            frame = nullptr;
        }
    }

    void PolyGlideEditor::setReadmeVisible(bool show)
{
    if (readmeOverlay)
    {
        readmeOverlay->setVisible(show);
        readmeOverlay->invalid();
    }
    if (frame)
        frame->invalid();
}
    void PolyGlideEditor::valueChanged(CControl *pControl)
    {
        int32_t tag = pControl->getTag();
        if (tag == kReadmeTag)
        {
            if (readmeBtn) readmeBtn->setValue(0.0f);
            setReadmeVisible(readmeOverlay ? !readmeOverlay->isVisible() : true);
            return;
        }
        if (tag == kReadmeCloseTag)
        {
            if (readmeCloseBtn) readmeCloseBtn->setValue(0.0f);
            setReadmeVisible(false);
            return;
        }
        if (tag == kSavePresetTag)
        {
            saveUserPreset();
            return;
        }
        if (tag == kLoadPresetTag)
        {
            loadUserPreset();
            return;
        }
        if (tag == kLoadWave1Tag || tag == kLoadWave2Tag)
        {
            int oscIdx = (tag == kLoadWave1Tag) ? 0 : 1;
            auto selector = owned(CNewFileSelector::create(frame, CNewFileSelector::kSelectFile));
            if (selector)
            {
                selector->setTitle(oscIdx == 0 ? "Select Osc 1 Waveform (.wav)" : "Select Osc 2 Waveform (.wav)");
                static std::string lastWaveDir;
                if (!lastWaveDir.empty() && std::filesystem::exists(lastWaveDir))
                {
                    selector->setInitialDirectory(lastWaveDir.c_str());
                }
                else if (const char *userProfile = std::getenv("USERPROFILE"))
                {
                    auto musicDir = std::filesystem::path(userProfile) / "Music";
                    if (std::filesystem::exists(musicDir))
                        selector->setInitialDirectory(musicDir.string().c_str());
                }
                selector->addFileExtension(CFileExtension("WAV Waveform", "wav"));
                if (selector->runModal())
                {
                    UTF8StringPtr path = selector->getSelectedFile(0);
                    auto *pgCtrl = dynamic_cast<PluginController *>(controller.get());
                    if (path && pgCtrl && pgCtrl->loadWavetableFromFile(oscIdx, path))
                    {
                        Steinberg::Vst::ParamID waveParam = (oscIdx == 0) ? kOsc1WaveId : kOsc2WaveId;
                        controller->beginEdit(waveParam);
                        controller->setParamNormalized(waveParam, 1.0);
                        controller->performEdit(waveParam, 1.0);
                        controller->endEdit(waveParam);
                        setParamNormalized(waveParam, 1.0);
                        lastWaveDir = std::filesystem::path(path).parent_path().string();

                        for (auto *ctrl : controls)
                        {
                            if (static_cast<Steinberg::Vst::ParamID>(ctrl->getTag()) == waveParam)
                            {
                                if (auto *menu = dynamic_cast<COptionMenu *>(ctrl))
                                {
                                    if (auto *entry = menu->getEntry(11))
                                    {
                                        entry->setTitle(pgCtrl->customWaveName[oscIdx].c_str());
                                    }
                                    menu->invalid();
                                }
                            }
                        }
                    }
                }
            }
            return;
        }

        if (tag >= kTextEditBase)
        {
            auto paramTag = static_cast<Steinberg::Vst::ParamID>(tag - kTextEditBase);
            if (auto *txtEdit = dynamic_cast<CTextEdit *>(pControl))
            {
                std::string str = txtEdit->getText().getString();
                char *endPtr = nullptr;
                double plainVal = std::strtod(str.c_str(), &endPtr);
                if (endPtr != str.c_str())
                {
                    float norm = 0.0f;
                    if (auto *param = controller->getParameterObject(paramTag))
                    {
                        norm = static_cast<float>(param->toNormalized(plainVal));
                    }
                    norm = std::max(0.0f, std::min(1.0f, norm));
                    controller->beginEdit(paramTag);
                    controller->setParamNormalized(paramTag, norm);
                    controller->performEdit(paramTag, norm);
                    controller->endEdit(paramTag);
                    setParamNormalized(paramTag, norm);
                }
                else
                {
                    syncValueBox(paramTag, static_cast<float>(controller->getParamNormalized(paramTag)));
                }
            }
            return;
        }

        auto paramTag = static_cast<Steinberg::Vst::ParamID>(tag);
        float norm = pControl->getValueNormalized();
        controller->setParamNormalized(paramTag, norm);
        controller->performEdit(paramTag, norm);
        syncValueBox(paramTag, norm);
    }

    Steinberg::tresult PLUGIN_API PolyGlideEditor::setParamNormalized(Steinberg::Vst::ParamID tag, Steinberg::Vst::ParamValue value)
    {
        float norm = static_cast<float>(value);
        for (auto *ctrl : controls)
        {
            if (static_cast<Steinberg::Vst::ParamID>(ctrl->getTag()) == tag)
            {
                ctrl->setValueNormalized(norm);
                ctrl->invalid();
            }
        }
        syncValueBox(tag, norm);
        return Steinberg::kResultOk;
    }

    void PolyGlideEditor::syncValueBox(Steinberg::Vst::ParamID tag, float norm)
    {
        auto it = valueBoxes.find(tag);
        if (it != valueBoxes.end() && it->second && controller)
        {
            Steinberg::Vst::String128 str128;
            if (controller->getParamStringByValue(tag, norm, str128) == Steinberg::kResultOk)
            {
                char valText[64] = "";
                Steinberg::UString(str128, 128).toAscii(valText, sizeof(valText));
                Steinberg::Vst::Parameter *param = controller->getParameterObject(tag);
                if (param && param->getInfo().units[0] != 0)
                {
                    char unitText[32] = "";
                    Steinberg::UString(const_cast<Steinberg::Vst::TChar *>(param->getInfo().units), 128).toAscii(unitText, sizeof(unitText));
                    std::strncat(valText, " ", sizeof(valText) - std::strlen(valText) - 1);
                    std::strncat(valText, unitText, sizeof(valText) - std::strlen(valText) - 1);
                }
                it->second->setText(valText);
                it->second->invalid();
            }
        }
    }

    void PolyGlideEditor::saveUserPreset()
    {
        if (!frame)
            return;
        auto selector = owned(CNewFileSelector::create(frame, CNewFileSelector::kSelectSaveFile));
        if (selector)
        {
            selector->setTitle("Save PolyGlide User Preset");
            selector->setDefaultExtension(CFileExtension("PolyGlide Preset", "pgpreset"));
            if (selector->runModal())
            {
                UTF8StringPtr rawPath = selector->getSelectedFile(0);
                if (rawPath)
                {
                    std::string finalPath = rawPath;
                    if (finalPath.size() < 9 || finalPath.substr(finalPath.size() - 9) != ".pgpreset")
                    {
                        finalPath += ".pgpreset";
                    }
                    std::ofstream out(finalPath, std::ios::binary);
                    if (out.is_open())
                    {
                        float vals[kNumParams] = {};
                        for (int i = 0; i < kNumParams; ++i)
                        {
                            vals[i] = static_cast<float>(controller->getParamNormalized(static_cast<Steinberg::Vst::ParamID>(i)));
                        }
                        out.write(reinterpret_cast<const char *>(vals), sizeof(vals));

                        if (auto *pgCtrl = dynamic_cast<PluginController *>(controller.get()))
                        {
                            uint8_t flags[2] = {static_cast<uint8_t>(pgCtrl->hasCustomWave[0] ? 1 : 0),
                                                static_cast<uint8_t>(pgCtrl->hasCustomWave[1] ? 1 : 0)};
                            out.write(reinterpret_cast<const char *>(flags), 2);
                            for (int osc = 0; osc < 2; ++osc)
                            {
                                if (pgCtrl->hasCustomWave[osc])
                                {
                                    out.write(reinterpret_cast<const char *>(pgCtrl->customWaveData[osc].data()),
                                              sizeof(float) * kWavetableSize);
                                    char nameBuf[32] = {};
                                    std::strncpy(nameBuf, pgCtrl->customWaveName[osc].c_str(), 31);
                                    out.write(nameBuf, 32);
                                }
                            }
                            size_t slash = finalPath.find_last_of("\\/");
                            std::string base = (slash != std::string::npos) ? finalPath.substr(slash + 1) : finalPath;
                            size_t dot = base.find_last_of('.');
                            if (dot != std::string::npos)
                                base = base.substr(0, dot);
                            pgCtrl->currentPresetName = base;
                            if (loadPresetBtn)
                                loadPresetBtn->setLabel(base, true);
                        }
                    }
                }
            }
        }
    }

void PolyGlideEditor::loadUserPreset()
{
    if (!frame)
        return;
    auto selector = owned(CNewFileSelector::create(frame, CNewFileSelector::kSelectFile));
    if (selector)
    {
        selector->setTitle("Load PolyGlide User Preset");
        selector->addFileExtension(CFileExtension("PolyGlide Preset", "pgpreset"));
        if (selector->runModal())
        {
            UTF8StringPtr path = selector->getSelectedFile(0);
            if (path)
            {
                std::ifstream in(path, std::ios::binary);
                if (in.is_open())
                {
                    float vals[kNumParams] = {};
                    in.read(reinterpret_cast<char *>(vals), sizeof(vals));
                    if (in.gcount() == sizeof(vals))
                    {
                        for (int i = 0; i < kNumParams; ++i)
                        {
                            auto id = static_cast<Steinberg::Vst::ParamID>(i);
                            controller->beginEdit(id);
                            controller->setParamNormalized(id, vals[i]);
                            controller->performEdit(id, vals[i]);
                            controller->endEdit(id);
                            setParamNormalized(id, vals[i]);
                        }
                        if (auto *pgCtrl = dynamic_cast<PluginController *>(controller.get()))
                        {
                            uint8_t flags[2] = {};
                            if (in.read(reinterpret_cast<char *>(flags), 2) && in.gcount() == 2)
                            {
                                for (int osc = 0; osc < 2; ++osc)
                                {
                                    if (flags[osc] == 1)
                                    {
                                        in.read(reinterpret_cast<char *>(pgCtrl->customWaveData[osc].data()), sizeof(float) * kWavetableSize);
                                        pgCtrl->hasCustomWave[osc] = true;
                                        char nameBuf[32] = {};
                                        if (in.read(nameBuf, 32) && in.gcount() == 32 && nameBuf[0] != '\0')
                                        {
                                            pgCtrl->customWaveName[osc] = nameBuf;
                                        }
                                        else
                                        {
                                            pgCtrl->customWaveName[osc] = (osc == 0) ? "Preset WAV 1" : "Preset WAV 2";
                                        }
                                        pgCtrl->sendWavetableToProcessor(osc);

                                        Steinberg::Vst::ParamID wParam = (osc == 0) ? kOsc1WaveId : kOsc2WaveId;
                                        setParamNormalized(wParam, 1.0);
                                        for (auto *ctrl : controls)
                                        {
                                            if (static_cast<Steinberg::Vst::ParamID>(ctrl->getTag()) == wParam)
                                            {
                                                if (auto *menu = dynamic_cast<COptionMenu *>(ctrl))
                                                {
                                                    if (auto *entry = menu->getEntry(11))
                                                    {
                                                        entry->setTitle(pgCtrl->customWaveName[osc].c_str());
                                                    }
                                                    menu->invalid();
                                                }
                                            }
                                        }
                                    }
                                }
                                std::string fullPath = path;
                                size_t slash = fullPath.find_last_of("\\/");
                                std::string base = (slash != std::string::npos) ? fullPath.substr(slash + 1) : fullPath;
                                size_t dot = base.find_last_of('.');
                                if (dot != std::string::npos)
                                    base = base.substr(0, dot);
                                pgCtrl->currentPresetName = base;
                                if (loadPresetBtn)
                                    loadPresetBtn->setLabel(base, true);
                            }
                        }
                    }
                }
            }
        }
    }
}

void PolyGlideEditor::addSectionBox(CFrame *f, CCoord x, CCoord y, CCoord w, CCoord h, const char *title)
{
    auto *box = new CViewContainer(CRect(x, y, x + w, y + h));
    box->setBackgroundColor(CColor(20, 33, 61, 255));
    f->addView(box);

    auto *lbl = new CTextLabel(CRect(x + 8, y + 4, x + w - 8, y + 22), title);
    lbl->setBackColor(CColor(0, 0, 0, 0));
    lbl->setFrameColor(CColor(0, 0, 0, 0));
    lbl->setFontColor(CColor(144, 224, 239, 255));
    lbl->setHoriAlign(kLeftText);
    lbl->setFont(kNormalFontSmaller);
    f->addView(lbl);
}

void PolyGlideEditor::addPowerToggle(CFrame *f, CCoord x, CCoord y, Steinberg::Vst::ParamID tag, const char *label)
{
    auto *toggle = new VectorToggle(CRect(x, y, x + 52, y + 18), this, tag, label, false);
    f->addView(toggle);
    controls.push_back(toggle);
}

void PolyGlideEditor::addDropdownSlot(CFrame *f, CCoord x, CCoord y, CCoord w, Steinberg::Vst::ParamID tag, const char *label)
{
    auto *menu = new COptionMenu(CRect(x, y, x + w, y + 22), this, tag);
    menu->setBackColor(CColor(11, 19, 43, 255));
    menu->setFrameColor(CColor(0, 180, 216, 200));
    menu->setFontColor(CColor(0, 229, 255, 255));
    menu->setFont(kNormalFontSmaller);

    if (auto *param = dynamic_cast<Steinberg::Vst::StringListParameter *>(controller->getParameterObject(tag)))
    {
        int count = param->getInfo().stepCount + 1;
        for (int i = 0; i < count; ++i)
        {
            Steinberg::Vst::String128 itemStr;
            param->toString(param->toNormalized(i), itemStr);
            char ascii[64] = "";
            Steinberg::UString(itemStr, 128).toAscii(ascii, sizeof(ascii));
            menu->addEntry(ascii);
        }
    }
    f->addView(menu);
    controls.push_back(menu);
}

void PolyGlideEditor::addRotaryKnob(CFrame *f, CCoord x, CCoord y, Steinberg::Vst::ParamID tag, const char *label)
{
    auto *knob = new VectorKnob(CRect(x, y, x + 44, y + 40), this, tag);
    f->addView(knob);
    controls.push_back(knob);

    auto *edit = new CTextEdit(CRect(x - 10, y + 41, x + 54, y + 56), this, kTextEditBase + tag);
    edit->setBackColor(CColor(11, 19, 43, 220));
    edit->setFrameColor(CColor(45, 65, 95, 255));
    edit->setFontColor(CColor(0, 229, 255, 255));
    edit->setFont(kNormalFontSmaller);
    edit->setHoriAlign(kCenterText);
    f->addView(edit);
    valueBoxes[tag] = edit;

    auto *lbl = new CTextLabel(CRect(x - 8, y + 57, x + 52, y + 71), label);
    lbl->setBackColor(CColor(0, 0, 0, 0));
    lbl->setFrameColor(CColor(0, 0, 0, 0));
    lbl->setFontColor(CColor(200, 214, 229, 255));
    lbl->setFont(kNormalFontSmaller);
    f->addView(lbl);
}

void PolyGlideEditor::addVerticalSlider(CFrame *f, CCoord x, CCoord y, CCoord h, Steinberg::Vst::ParamID tag, const char *label)
{
    auto *slider = new VectorSlider(CRect(x, y, x + 44, y + h), this, tag);
    f->addView(slider);
    controls.push_back(slider);

    auto *edit = new CTextEdit(CRect(x - 10, y + h + 2, x + 54, y + h + 17), this, kTextEditBase + tag);
    edit->setBackColor(CColor(11, 19, 43, 220));
    edit->setFrameColor(CColor(45, 65, 95, 255));
    edit->setFontColor(CColor(0, 229, 255, 255));
    edit->setFont(kNormalFontSmaller);
    edit->setHoriAlign(kCenterText);
    f->addView(edit);
    valueBoxes[tag] = edit;
    auto *lbl = new CTextLabel(CRect(x - 8, y + h + 18, x + 52, y + h + 32), label);
    lbl->setBackColor(CColor(0, 0, 0, 0));
    lbl->setFrameColor(CColor(0, 0, 0, 0));
    lbl->setFontColor(CColor(200, 214, 229, 255));
    lbl->setFont(kNormalFontSmaller);
    f->addView(lbl);
}

} // namespace PolyGlide