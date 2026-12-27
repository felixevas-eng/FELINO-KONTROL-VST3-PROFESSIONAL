#include "Plugin.h"
#include <iostream>
using namespace felino;

static int failures = 0;
static void check(bool ok, const juce::String& what) {
    std::cout << (ok ? "  OK    " : "  FALLO ") << what << std::endl;
    if (! ok) ++failures;
}
static Values flat() {
    Values v{};
    for (int i = 0; i <= highCut; ++i) v[(size_t) i] = factory[14].v[(size_t) i];
    return v;
}
// nivel de salida en dB respecto a la entrada, con un seno
static double response(const Values& v, double sr, double hz, double amp) {
    Engine e; e.prepare(sr, v);
    std::vector<double> x((size_t) sr);
    for (size_t n = 0; n < x.size(); ++n) x[n] = amp * std::sin(juce::MathConstants<double>::twoPi * hz * (double) n / sr);
    e.process(x.data(), (double*) nullptr, (int) x.size());
    double sum = 0;
    for (size_t n = x.size() / 2; n < x.size(); ++n) sum += x[n] * x[n];
    return juce::Decibels::gainToDecibels(std::sqrt(sum / (double) (x.size() / 2)) / (amp / std::sqrt(2.0)), -200.0);
}

int main(int argc, char**) {
    juce::ScopedJuceInitialiser_GUI gui;
    for (double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        std::cout << sr << " Hz" << std::endl;
        check(std::abs(response(flat(), sr, 700, 0.1)) < 0.3, "ajuste neutro sin cambios de nivel");
        auto v = flat(); v[nasal] = 100;
        check(response(v, sr, 1000, 0.05) < -6, "NASAL atenua 1 kHz");
        v = flat(); v[carton] = 100;
        check(response(v, sr, 400, 0.05) < -8, "CARTON atenua 400 Hz");
        v = flat(); v[air] = 100;
        check(response(v, sr, 15000, 0.05) > 5, "AIRE realza agudos");
        v = flat(); v[gate] = -40;
        check(response(v, sr, 700, 0.002) < -40, "GATE cierra con ruido bajo");
        v = flat(); v[deess] = -40;
        check(response(v, sr, 8000, 0.2) < -8, "DS reduce sibilancias");
        v = flat(); v[comp] = 8;
        check(response(v, sr, 700, 0.8) < response(v, sr, 700, 0.05) - 8, "COMP reduce la dinamica");
        v = flat(); v[lowCut] = 500;
        check(response(v, sr, 60, 0.05) < -30, "CUT filtra graves");

        v = flat(); v[power] = 12; v[input] = 24;
        Engine e; e.prepare(sr, v);
        juce::Random rng(1);
        std::vector<float> l((size_t) sr), r((size_t) sr);
        for (size_t i = 0; i < l.size(); ++i) { l[i] = rng.nextFloat() * 2 - 1; r[i] = rng.nextFloat() * 2 - 1; }
        e.process(l.data(), r.data(), (int) l.size());
        float peak = 0;
        for (float s : l) peak = std::max(peak, std::abs(s));
        check(std::isfinite(peak) && peak <= 0.945f, "sin clipping con ganancia maxima");

        v = flat(); Engine a, b; a.prepare(sr, v); v[phase] = 1; b.prepare(sr, v);
        std::vector<double> p(2048, 0.0), q(2048, 0.0); p[5] = q[5] = 0.2;
        a.process(p.data(), (double*) nullptr, 2048); b.process(q.data(), (double*) nullptr, 2048);
        double diff = 0;
        for (size_t i = 0; i < p.size(); ++i) diff = std::max(diff, std::abs(p[i] + q[i]));
        check(diff < 1e-9, "PHASE invierte la polaridad");
        v = flat(); v[bypass] = 1; a.prepare(sr, v);
        std::fill(p.begin(), p.end(), 0.0); p[5] = 0.5;
        a.process(p.data(), (double*) nullptr, 2048);
        check(std::abs(p[(size_t) (5 + a.latency())] - 0.5) < 1e-9, "bypass alineado con la latencia");
    }
    KontrolProcessor pr; pr.prepareToPlay(48000, 512);
    bool all = true;
    for (auto& f : factory) {
        if (juce::String(f.name) == "Vocal Custom") continue;
        all &= pr.loadPreset(f.name);
        for (int i = 0; i <= highCut; ++i) all &= std::abs(pr.value(i) - f.v[(size_t) i]) < 0.15f;
    }
    check(all, "presets de fabrica aplican sus valores");
    pr.loadPreset("Vocal Deep"); pr.setParam(output, -3);
    juce::MemoryBlock state; pr.getStateInformation(state);
    KontrolProcessor other; other.setStateInformation(state.getData(), (int) state.getSize());
    check(other.presetName() == "Vocal Deep" && std::abs(other.value(output) + 3) < 0.15f, "estado guardado y recuperado");
    check(pr.savePreset("prueba_kontrol"), "guardar preset");
    pr.loadPreset("Vocal Air");
    check(pr.loadPreset("prueba_kontrol") && std::abs(pr.value(sub) - 68) < 0.15f, "recuperar preset");
    KontrolProcessor::userFolder().getChildFile("prueba_kontrol.felino").deleteFile();

    if (argc > 1) {
        pr.loadPreset("Vocal Clean"); pr.setParam(output, 0);
        std::unique_ptr<juce::AudioProcessorEditor> editor(pr.createEditor());
        editor->setSize(1533, 1026);
        const auto image = editor->createComponentSnapshot(editor->getLocalBounds());
        auto file = juce::File::getCurrentWorkingDirectory().getChildFile("captura.png"); file.deleteFile();
        juce::FileOutputStream stream(file); juce::PNGImageFormat().writeImageToStream(image, stream);
    }
    std::cout << (failures == 0 ? "TODAS LAS PRUEBAS PASAN" : "HAY FALLOS") << std::endl;
    return failures == 0 ? 0 : 1;
}
