#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "RiserEngine.h"

inline juce::String fr (const char* s) { return juce::String::fromUTF8 (s); }

class RessacProcessor : public juce::AudioProcessor,
                        private juce::AudioProcessorValueTreeState::Listener,
                        private juce::Thread
{
public:
    enum CaptureState { idle = 0, armed, recording, done };

    RessacProcessor();
    ~RessacProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Ressac"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return std::numeric_limits<double>::infinity(); }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==============================================================================
    // Source
    void armCapture();
    void stopCapture();
    CaptureState getCaptureState() const { return (CaptureState) capState.load(); }
    double getCaptureSeconds() const;
    void finishCaptureIfDone();                       // fil de messages
    juce::String loadFile (const juce::File&);        // renvoie un message d'erreur, vide si OK
    void setSource (ressac::Stereo, double rate, const juce::String& name);
    juce::String getSourceName() const;
    double getSourceSeconds() const;

    // Résultat
    int getRenderCount() const { return renderCount.load(); }
    bool isRendering() const { return rendering.load(); }
    bool hasRender() const;
    void getDisplay (juce::AudioBuffer<float>& dest, int& impactSample, double& rate) const;
    juce::File writeRenderToFile();

    // Écoute
    void togglePreview();
    void setPreviewDry (bool dry);                   // false = effet (Après), true = source seule (Avant)
    bool isPreviewDry() const { return previewDry.load(); }
    bool isPreviewing() const { return previewPos.load() >= 0; }
    int getPreviewPosition() const { return previewPos.load(); }

    double getBpm() const { return hostBpm.load(); }
    double getRiserSeconds (double bpm) const;

    // Préréglages
    juce::StringArray getPresetNames() const;
    void loadPreset (int index);
    bool saveUserPreset (const juce::String& name);
    static juce::File getPresetFolder();
    static juce::File getRenderFolder();

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterChanged (const juce::String&, float) override { renderFlag = true; }
    void run() override;
    ressac::Params snapshotParams (double rate, double bpm) const;
    float raw (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    void applyValues (const juce::NamedValueSet&);

    // Capture (écrite par le fil audio)
    juce::AudioBuffer<float> captureBuffer;
    std::atomic<int> capState { idle }, capLen { 0 };
    std::atomic<double> currentRate { 48000.0 }, hostBpm { 120.0 };

    // Source (protégée par sourceLock)
    juce::CriticalSection sourceLock;
    ressac::Stereo source;
    double sourceRate = 48000.0;
    juce::String sourceName;

    // Résultat
    juce::CriticalSection resultLock;
    juce::AudioBuffer<float> riserBuf, displayBuf;
    int impact = 0;
    double resultRate = 48000.0;
    std::atomic<int> renderCount { 0 };
    std::atomic<bool> renderFlag { false }, rendering { false };

    // Écoute (lue par le fil audio)
    juce::SpinLock previewLock;
    juce::AudioBuffer<float> preview, previewSource;
    std::atomic<bool> previewDry { false };
    double previewRate = 0.0;
    std::atomic<int> previewPos { -1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RessacProcessor)
};
