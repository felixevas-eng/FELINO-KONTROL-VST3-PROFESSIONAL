#include "Plugin.h"
using namespace felino;

static juce::AudioProcessorValueTreeState::ParameterLayout layout() {
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    // recorrido por tramos: el valor inicial cae donde está el control en el diseño
    auto add = [&l](int id, const char* name, float a, float b, float def, float at) {
        juce::NormalisableRange<float> range(a, b, 0.1f);
        if (def > a && def < b) range = juce::NormalisableRange<float>(a, b,
            [def, at](float s, float e, float p) { return p < at ? s + (def - s) * p / at : def + (e - def) * (p - at) / (1 - at); },
            [def, at](float s, float e, float v) { return juce::jlimit(0.0f, 1.0f, v < def ? at * (v - s) / (def - s) : at + (1 - at) * (v - def) / (e - def)); },
            [](float s, float e, float v) { return juce::jlimit(s, e, std::round(v * 10.0f) / 10.0f); });
        l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ids[id], 1}, name, range, def));
    };
    add(clarity, "Claridad", 0, 100, 70, 0.7f); add(nasal, "Nasal", 0, 100, 50, 0.5f);
    add(carton, "Carton", 0, 100, 30, 0.3f);    add(fr, "FR", 0, 100, 60, 0.6f);
    add(sub, "Sub", 0, 100, 65, 0.65f);         add(weight, "Peso", 0, 100, 70, 0.7f);
    add(air, "Aire", 0, 100, 55, 0.55f);        add(gate, "Gate", -90, -10, -60, 0.51f);
    add(deess, "De-Esser", -60, 0, -20, 0.85f); add(comp, "Comp", 1, 8, 3, 0.8f);
    add(power, "Power", 0, 12, 4, 0.75f);       add(lowCut, "Cut bajo", 20, 1000, 20, 0.001f);
    add(highCut, "Cut alto", 1000, 20000, 20000, 0.999f);
    add(input, "In", -24, 24, 0, 0.5f);         add(output, "Out", -24, 24, 0, 0.5f);
    l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ids[phase], 1}, "Phase", false));
    l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ids[bypass], 1}, "Bypass", false));
    return l;
}

KontrolProcessor::KontrolProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "KONTROL", layout()) {}

Values KontrolProcessor::values() const {
    Values v{};
    for (int i = 0; i < numParams; ++i) v[(size_t) i] = value(i);
    return v;
}
void KontrolProcessor::prepareToPlay(double sr, int) { engine.prepare(sr, values()); setLatencySamples(engine.latency()); }
bool KontrolProcessor::isBusesLayoutSupported(const BusesLayout& b) const {
    const auto out = b.getMainOutputChannelSet();
    return b.getMainInputChannelSet() == out
        && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}
template <typename F> void KontrolProcessor::run(juce::AudioBuffer<F>& b) {
    juce::ScopedNoDenormals noDenormals;
    if (b.getNumChannels() == 0) return;
    engine.set(values());
    engine.process(b.getWritePointer(0), b.getNumChannels() > 1 ? b.getWritePointer(1) : nullptr, b.getNumSamples());
}
juce::AudioProcessorEditor* KontrolProcessor::createEditor() { return new KontrolEditor(*this); }
void KontrolProcessor::getStateInformation(juce::MemoryBlock& data) {
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary(*xml, data);
}
void KontrolProcessor::setStateInformation(const void* data, int size) {
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType())) apvts.replaceState(juce::ValueTree::fromXml(*xml));
}
void KontrolProcessor::setParam(int id, float v) {
    auto* p = apvts.getParameter(ids[id]);
    p->beginChangeGesture(); p->setValueNotifyingHost(p->convertTo0to1(v)); p->endChangeGesture();
}
juce::File KontrolProcessor::userFolder() {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("FelinoKontrol");
}
juce::StringArray KontrolProcessor::presetNames() const {
    juce::StringArray names;
    for (auto& p : factory) names.add(p.name);
    auto files = userFolder().findChildFiles(juce::File::findFiles, false, "*.felino");
    files.sort();
    for (auto& f : files) names.addIfNotAlreadyThere(f.getFileNameWithoutExtension());
    return names;
}
bool KontrolProcessor::loadPreset(const juce::String& name) {
    // un archivo de usuario tiene prioridad (así se guarda "Vocal Custom")
    if (auto xml = juce::parseXML(userFolder().getChildFile(name + ".felino"))) {
        for (int i = 0; i <= highCut; ++i)
            if (xml->hasAttribute(ids[i])) setParam(i, (float) xml->getDoubleAttribute(ids[i]));
    } else {
        const Preset* found = nullptr;
        for (auto& p : factory) if (name == p.name) found = &p;
        if (found == nullptr) return false;
        for (int i = 0; i <= highCut; ++i) setParam(i, found->v[(size_t) i]);
    }
    apvts.state.setProperty("preset", name, nullptr);
    return true;
}
bool KontrolProcessor::savePreset(const juce::String& raw) {
    const auto name = juce::File::createLegalFileName(raw).trim();
    if (name.isEmpty()) return false;
    for (auto& p : factory)
        if (name.equalsIgnoreCase(p.name) && name != "Vocal Custom") return false;
    juce::XmlElement xml("KontrolPreset");
    for (int i = 0; i <= highCut; ++i) xml.setAttribute(ids[i], (double) value(i));
    if (! userFolder().createDirectory() || ! xml.writeTo(userFolder().getChildFile(name + ".felino"))) return false;
    apvts.state.setProperty("preset", name, nullptr);
    return true;
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KontrolProcessor(); }
