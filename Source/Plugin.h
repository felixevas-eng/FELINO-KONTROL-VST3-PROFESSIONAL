#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"

namespace felino {
inline constexpr const char* ids[numParams] = {"claridad", "nasal", "carton", "fr", "sub", "peso", "aire",
    "gate", "ds", "comp", "power", "lowCut", "highCut", "in", "out", "phase", "bypass"};
// claridad, nasal, carton, fr, sub, peso, aire, gate, ds, comp, power, lowCut, highCut
struct Preset { const char* name; std::array<float, 13> v; };
inline constexpr std::array<Preset, 15> factory {{
    {"Vocal Clean",        {70, 50, 30, 60, 65, 70, 55, -60, -20, 3.0f, 4, 20, 20000}},
    {"Vocal Bright",       {78, 45, 35, 58, 45, 48, 70, -60, -26, 3.0f, 3, 80, 20000}},
    {"Vocal Warm",         {52, 35, 25, 46, 58, 70, 45, -62, -22, 2.5f, 3, 50, 16000}},
    {"Vocal Power",        {70, 45, 40, 62, 52, 66, 55, -55, -24, 4.5f, 6, 70, 19000}},
    {"Vocal Studio",       {62, 35, 30, 52, 50, 55, 62, -65, -24, 3.0f, 3, 60, 20000}},
    {"Vocal Radio",        {76, 40, 55, 68, 40, 62, 45, -50, -28, 5.0f, 5, 100, 12000}},
    {"Vocal Live",         {68, 45, 45, 58, 40, 52, 50, -48, -22, 3.5f, 3, 110, 16000}},
    {"Vocal Professional", {64, 38, 35, 55, 50, 56, 60, -62, -24, 3.2f, 3.5f, 70, 20000}},
    {"Vocal Presence",     {80, 40, 35, 66, 46, 52, 56, -60, -26, 3.0f, 3, 80, 20000}},
    {"Vocal Deep",         {55, 35, 35, 46, 68, 74, 48, -60, -22, 3.0f, 3, 35, 18000}},
    {"Vocal Natural",      {55, 20, 15, 50, 50, 52, 54, -70, -18, 2.0f, 1.5f, 50, 20000}},
    {"Vocal Modern",       {72, 45, 45, 58, 54, 56, 72, -58, -28, 4.0f, 5, 75, 20000}},
    {"Vocal Smooth",       {48, 45, 30, 44, 50, 60, 52, -62, -30, 2.5f, 2.5f, 60, 18000}},
    {"Vocal Air",          {62, 35, 30, 52, 45, 48, 82, -62, -30, 2.5f, 2.5f, 80, 20000}},
    {"Vocal Custom",       {50, 0, 0, 50, 50, 50, 50, -90, 0, 1.0f, 0, 20, 20000}},
}};
}

class KontrolProcessor : public juce::AudioProcessor {
public:
    KontrolProcessor();
    const juce::String getName() const override { return "FELINO KONTROL"; }
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    bool supportsDoublePrecisionProcessing() const override { return true; }
    void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer&) override { run(b); }
    void processBlock(juce::AudioBuffer<double>& b, juce::MidiBuffer&) override { run(b); }
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter("bypass"); }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    static juce::File userFolder();
    juce::StringArray presetNames() const;
    bool loadPreset(const juce::String&);
    bool savePreset(const juce::String&);
    juce::String presetName() const { return apvts.state.getProperty("preset", "Vocal Clean"); }
    void setParam(int id, float value);
    float value(int id) const { return apvts.getRawParameterValue(felino::ids[id])->load(); }

    juce::AudioProcessorValueTreeState apvts;
    felino::Engine engine;
private:
    felino::Values values() const;
    template <typename F> void run(juce::AudioBuffer<F>&);
};

class KontrolPanel : public juce::Component {
public:
    explicit KontrolPanel(KontrolProcessor&);
    ~KontrolPanel() override;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
private:
    void choose(const juce::String&);
    void step(int);
    void settingsMenu();
    void saveDialog();
    KontrolProcessor& proc;
    juce::Image background, blue, orange, cutThumb;
    juce::Typeface::Ptr face;
    juce::Slider controls[13];          // 0-10 y 13-14 del motor (sin CUT)
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachments[13];
    juce::TextButton hot[6];
    std::unique_ptr<juce::ParameterAttachment> cut[2], phaseWatch;
    int dragged = -1;
    std::unique_ptr<juce::AlertWindow> dialog;
};

class KontrolEditor : public juce::AudioProcessorEditor {
public:
    explicit KontrolEditor(KontrolProcessor&);
    void resized() override;
    KontrolPanel panel;
};
