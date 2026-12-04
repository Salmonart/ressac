#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace look
{
const juce::Colour bg       { 0xff12141a };
const juce::Colour panel    { 0xff1b1e27 };
const juce::Colour outline  { 0xff2c313d };
const juce::Colour text     { 0xffe6e8ee };
const juce::Colour dim      { 0xff8b92a3 };
const juce::Colour accentA  { 0xff58e0c4 };
const juce::Colour accentB  { 0xff7d8bff };
const juce::Colour warn     { 0xffff7a6b };
}

class RessacLook : public juce::LookAndFeel_V4
{
public:
    RessacLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::Font (13.5f); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::Font (13.5f); }
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }
};

//==============================================================================
class WaveView : public juce::Component
{
public:
    explicit WaveView (RessacProcessor& p) : proc (p) {}
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override { rebuildPeaks(); }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { draggingOut = false; }
    bool isDraggingOut() const { return draggingOut; }

private:
    void rebuildPeaks();
    RessacProcessor& proc;
    juce::AudioBuffer<float> data;
    std::vector<float> peaks;
    int impact = 0;
    double rate = 48000.0;
    bool draggingOut = false;
};

//==============================================================================
class RessacEditor : public juce::AudioProcessorEditor,
                     public juce::FileDragAndDropTarget,
                     private juce::Timer
{
public:
    explicit RessacEditor (RessacProcessor&);
    ~RessacEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return ! wave.isDraggingOut(); }
    void filesDropped (const juce::StringArray&, int, int) override;
    void timerCallback() override;

private:
    using APVTS = juce::AudioProcessorValueTreeState;
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<APVTS::SliderAttachment> attachment;
    };

    void addKnob (const char* id, const juce::String& name, int kind);
    void refreshPresets();
    void savePreset();
    void setMessage (const juce::String&, bool isError);
    void setMode (int index);

    RessacProcessor& proc;
    RessacLook lookAndFeel;
    WaveView wave;

    juce::TextButton captureButton, loadButton, previewButton, abButton, savePresetButton, folderButton, voiceButton, instrumentButton;
    juce::ComboBox presetBox, lengthBox, pulseBox;
    juce::Label statusLabel, lengthLabel, fxLabel;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<juce::TextButton> fxButtons;
    juce::OwnedArray<APVTS::ButtonAttachment> buttonAttachments;
    std::unique_ptr<APVTS::ComboBoxAttachment> lengthAttachment, pulseAttachment;
    std::unique_ptr<juce::FileChooser> chooser;

    int lastRenderCount = -1;
    juce::String message;
    bool messageIsError = false;
    int messageTicks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RessacEditor)
};
