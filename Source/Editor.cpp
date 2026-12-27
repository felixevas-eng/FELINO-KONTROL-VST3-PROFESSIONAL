#include "Plugin.h"
#include <BinaryData.h>
using namespace felino;

namespace {
struct Invisible : juce::LookAndFeel_V4 {
    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool) override {
        if (over || b.hasKeyboardFocus(false)) {
            g.setColour(juce::Colour(0x2208a8ff)); g.fillRoundedRectangle(b.getLocalBounds().toFloat().reduced(4), 8);
        }
    }
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override {}
    void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {}
    void drawLinearSlider(juce::Graphics&, int, int, int, int, float, float, float,
                          juce::Slider::SliderStyle, juce::Slider&) override {}
};
Invisible& invisible() { static Invisible l; return l; }
const int param[13] = {clarity, nasal, carton, fr, sub, weight, air, input, output, gate, deess, comp, power};
const float centre[9][2] = {{189,290},{488,290},{790,290},{136,577},{370,577},{601,577},{833,577},{1174,845},{1328,845}};
const float sliderX[4] = {1043, 1169, 1297, 1424};
constexpr float top = 238, bottom = 578, cutLeft = 57, cutRight = 431;
float cutPosition(float hz) { return cutLeft + (cutRight - cutLeft) * std::log(hz / 20.0f) / std::log(1000.0f); }
juce::String hertz(float f) {
    return f < 1000 ? juce::String(juce::roundToInt(f)) + " Hz" : juce::String(f / 1000.0f, 1) + " kHz";
}
}

KontrolPanel::KontrolPanel(KontrolProcessor& p) : proc(p) {
    auto image = [](const char* data, int size) { return juce::ImageCache::getFromMemory(data, size); };
    background = image(BinaryData::background_png, BinaryData::background_pngSize);
    blue = image(BinaryData::thumb_blue_png, BinaryData::thumb_blue_pngSize);
    orange = image(BinaryData::thumb_orange_png, BinaryData::thumb_orange_pngSize);
    cutThumb = image(BinaryData::thumb_cut_png, BinaryData::thumb_cut_pngSize);
    face = juce::Typeface::createSystemTypefaceFor(BinaryData::RobotoCondensedBold_ttf,
                                                   BinaryData::RobotoCondensedBold_ttfSize);
    for (int i = 0; i < 13; ++i) {
        auto& s = controls[i];
        s.setLookAndFeel(&invisible());
        s.setSliderStyle(i < 9 ? juce::Slider::RotaryVerticalDrag : juce::Slider::LinearVertical);
        s.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
        addAndMakeVisible(s);
        if (i < 9) {
            const int r = i < 3 ? 105 : i < 7 ? 80 : 65;
            s.setBounds((int) centre[i][0] - r, (int) centre[i][1] - r, 2 * r, 2 * r);
        } else s.setBounds((int) sliderX[i - 9] - 45, (int) top - 12, 90, (int) (bottom - top) + 24);
        auto* q = proc.apvts.getParameter(ids[param[i]]);
        attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, ids[param[i]], s);
        s.setDoubleClickReturnValue(true, q->convertFrom0to1(q->getDefaultValue()));
        s.setTitle(q->getName(32));
        s.onValueChange = [this] { repaint(); };
    }
    const juce::Rectangle<int> areas[6] = {{714, 26, 362, 58}, {1102, 26, 78, 58}, {1198, 26, 78, 58},
                                           {1296, 26, 78, 58}, {1405, 26, 82, 58}, {1421, 806, 92, 80}};
    const char* titles[6] = {"Presets", "Anterior", "Siguiente", "Guardar", "Ajustes", "Phase"};
    for (int i = 0; i < 6; ++i) {
        hot[i].setLookAndFeel(&invisible()); hot[i].setBounds(areas[i]); hot[i].setTitle(titles[i]);
        addAndMakeVisible(hot[i]);
    }
    hot[0].onClick = [this] {
        juce::PopupMenu m;
        const auto names = proc.presetNames();
        for (int i = 0; i < names.size(); ++i) m.addItem(i + 1, names[i], true, names[i] == proc.presetName());
        juce::Component::SafePointer<KontrolPanel> safe(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(hot[0]).withParentComponent(getParentComponent()),
                        [safe, names](int r) { if (safe != nullptr && r > 0) safe->choose(names[r - 1]); });
    };
    hot[1].onClick = [this] { step(-1); };
    hot[2].onClick = [this] { step(1); };
    hot[3].onClick = [this] { saveDialog(); };
    hot[4].onClick = [this] { settingsMenu(); };
    hot[5].onClick = [this] { proc.setParam(phase, proc.value(phase) > 0.5f ? 0.0f : 1.0f); };
    for (int i = 0; i < 2; ++i)
        cut[i] = std::make_unique<juce::ParameterAttachment>(*proc.apvts.getParameter(ids[lowCut + i]),
                                                             [this](float) { repaint(); });
    phaseWatch = std::make_unique<juce::ParameterAttachment>(*proc.apvts.getParameter(ids[phase]),
                                                             [this](float) { repaint(); });
    setSize(1533, 1026);
}
KontrolPanel::~KontrolPanel() {
    for (auto& s : controls) s.setLookAndFeel(nullptr);
    for (auto& b : hot) b.setLookAndFeel(nullptr);
}

void KontrolPanel::mouseDown(const juce::MouseEvent& e) {
    if (! juce::Rectangle<float>(25, 800, 440, 60).contains(e.position)) return;
    dragged = std::abs(e.position.x - cutPosition(proc.value(lowCut)))
            < std::abs(e.position.x - cutPosition(proc.value(highCut))) ? 0 : 1;
    cut[dragged]->beginGesture();
    mouseDrag(e);
}
void KontrolPanel::mouseDrag(const juce::MouseEvent& e) {
    if (dragged < 0) return;
    const float x = juce::jlimit(cutLeft, cutRight, e.position.x);
    const float hz = 20.0f * std::pow(1000.0f, (x - cutLeft) / (cutRight - cutLeft));
    cut[dragged]->setValueAsPartOfGesture(dragged == 0 ? juce::jlimit(20.0f, 1000.0f, hz)
                                                       : juce::jlimit(1000.0f, 20000.0f, hz));
    repaint();
}
void KontrolPanel::mouseUp(const juce::MouseEvent&) {
    if (dragged >= 0) cut[dragged]->endGesture();
    dragged = -1;
}
void KontrolPanel::choose(const juce::String& name) { proc.loadPreset(name); repaint(); }
void KontrolPanel::step(int d) {
    const auto n = proc.presetNames();
    choose(n[(std::max(0, n.indexOf(proc.presetName())) + d + n.size()) % n.size()]);
}
void KontrolPanel::settingsMenu() {
    juce::PopupMenu m;
    m.addItem(1, "Restaurar el preset actual");
    m.addItem(2, "Restablecer IN, OUT y PHASE");
    m.addItem(3, "Bypass", true, proc.value(bypass) > 0.5f);
    m.addSeparator();
    m.addItem(4, juce::String::fromUTF8("Tamaño normal (760 px)"));
    m.addItem(5, juce::String::fromUTF8("Tamaño grande (1140 px)"));
    juce::Component::SafePointer<KontrolPanel> safe(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(hot[4]).withParentComponent(getParentComponent()),
                    [safe](int r) {
        if (safe == nullptr) return;
        auto& pr = safe->proc;
        if (r == 1) safe->choose(pr.presetName());
        if (r == 2) { pr.setParam(input, 0); pr.setParam(output, 0); pr.setParam(phase, 0); }
        if (r == 3) pr.setParam(bypass, pr.value(bypass) > 0.5f ? 0.0f : 1.0f);
        if (r >= 4) if (auto* ed = safe->getParentComponent())
            ed->setSize(r == 4 ? 760 : 1140, juce::roundToInt((r == 4 ? 760 : 1140) * 1026.0 / 1533.0));
        safe->repaint();
    });
}
void KontrolPanel::saveDialog() {
    dialog = std::make_unique<juce::AlertWindow>("Guardar preset", "Nombre del preset:", juce::MessageBoxIconType::NoIcon);
    dialog->addTextEditor("name", "Vocal Custom");
    dialog->addButton("Guardar", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancelar", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    getParentComponent()->addAndMakeVisible(*dialog);
    dialog->centreWithSize(dialog->getWidth(), dialog->getHeight());
    juce::Component::SafePointer<KontrolPanel> safe(this);
    dialog->enterModalState(true, juce::ModalCallbackFunction::create([safe](int r) {
        if (safe == nullptr || safe->dialog == nullptr) return;
        safe->dialog->setVisible(false);
        if (r == 1 && ! safe->proc.savePreset(safe->dialog->getTextEditorContents("name")))
            juce::NativeMessageBox::showAsync(juce::MessageBoxOptions().withTitle("FELINO KONTROL")
                .withMessage("No se pudo guardar. Usa otro nombre.").withButton("OK"), nullptr);
        safe->repaint();
    }), false);
}

void KontrolPanel::paint(juce::Graphics& g) {
    g.drawImageAt(background, 0, 0);
    auto font = [this](float h) { return juce::Font(juce::FontOptions(face).withHeight(h)); };
    auto pill = [&](const juce::String& s, float x, float y, float w) {
        g.setColour(juce::Colour(0xff030406)); g.fillRoundedRectangle(x - w / 2, y - 18, w, 36, 16);
        g.setColour(juce::Colour(0xfff4f6fa)); g.setFont(font(36));
        g.drawFittedText(s, juce::Rectangle<float>(x - w / 2, y - 19, w, 38).toNearestInt(), juce::Justification::centred, 1);
    };
    // indicadores de las perillas
    for (int i = 0; i < 9; ++i) {
        const float pos = (float) controls[i].valueToProportionOfLength(controls[i].getValue());
        const float defaultPos = proc.apvts.getParameter(ids[param[i]])->getDefaultValue();
        // en el valor inicial el punto queda donde lo muestra el diseño (arriba)
        const float angle = juce::degreesToRadians(270.0f * (pos - defaultPos));
        const float radius = i < 3 ? 51.0f : i < 7 ? 41.0f : 33.0f, size = i < 3 ? 17.0f : 13.0f;
        const auto c = juce::Point<float>(centre[i][0], centre[i][1]).getPointOnCircumference(radius, angle);
        const auto colour = i < 3 ? juce::Colour(0xff1f9bff) : i < 7 ? juce::Colour(0xffbcd8ff) : juce::Colours::white;
        g.setColour(colour.withAlpha(0.3f)); g.fillEllipse(juce::Rectangle<float>(size + 7, size + 7).withCentre(c));
        g.setColour(colour);                 g.fillEllipse(juce::Rectangle<float>(size, size).withCentre(c));
    }
    const float px[9] = {189, 487, 789, 137, 371, 602, 835, 1174, 1328};
    for (int i = 0; i < 9; ++i) {
        const double v = controls[i].getValue();
        pill(i < 7 ? juce::String(juce::roundToInt(v)) + " %" : juce::String(v, 1) + " dB",
             px[i], i < 3 ? 396.0f : i < 7 ? 675.0f : 944.0f, i < 7 ? 120.0f : 112.0f);
    }
    // deslizadores
    const float vx[4] = {1043, 1176, 1300, 1430};
    for (int i = 0; i < 4; ++i) {
        auto& s = controls[9 + i];
        const float y = bottom - (bottom - top) * (float) s.valueToProportionOfLength(s.getValue());
        g.drawImageAt(i == 3 ? orange : blue, (int) sliderX[i] - 34, juce::roundToInt(y) - 27);
        const double v = s.getValue();
        pill(i == 2 ? juce::String(v, 1) + ":1" : juce::String(v, i == 3 ? 1 : 0) + " dB", vx[i], 636, 100);
    }
    // barra CUT
    const float a = cutPosition(proc.value(lowCut)), b = cutPosition(proc.value(highCut));
    g.setColour(juce::Colour(0xdd05070a));
    g.fillRect(cutLeft, 819.0f, a - cutLeft, 21.0f);
    g.fillRect(b, 819.0f, cutRight - b, 21.0f);
    g.drawImageAt(cutThumb, juce::roundToInt(a) - 27, 802);
    g.drawImageAt(cutThumb, juce::roundToInt(b) - 27, 802);
    pill(hertz(proc.value(lowCut)) + " - " + hertz(proc.value(highCut)), 243, 885, 250);
    // preset
    g.setColour(juce::Colour(0xfff4f6fa)); g.setFont(font(36));
    g.drawFittedText(proc.presetName(), 730, 36, 276, 40, juce::Justification::centredLeft, 1);
    if (proc.value(phase) > 0.5f) {
        g.setColour(juce::Colour(0x55ff9a10)); g.fillRoundedRectangle(1428, 812, 80, 68, 10);
        g.setColour(juce::Colour(0xffffa520)); g.drawRoundedRectangle(1428, 812, 80, 68, 10, 4);
    }
    if (proc.value(bypass) > 0.5f) {
        g.setColour(juce::Colour(0xffffa520)); g.setFont(font(30));
        g.drawText("BYPASS", 1000, 682, 500, 26, juce::Justification::centred);
    }
}

KontrolEditor::KontrolEditor(KontrolProcessor& p) : AudioProcessorEditor(p), panel(p) {
    addAndMakeVisible(panel);
    setResizable(true, true);
    setResizeLimits(760, 509, 1533, 1026);
    getConstrainer()->setFixedAspectRatio(1533.0 / 1026.0);
    const int w = juce::jlimit(760, 1533, (int) p.apvts.state.getProperty("editorWidth", 760));
    setSize(w, juce::roundToInt(w * 1026.0 / 1533.0));
}
void KontrolEditor::resized() {
    panel.setTransform(juce::AffineTransform::scale((float) getWidth() / 1533.0f));
    static_cast<KontrolProcessor&>(processor).apvts.state.setProperty("editorWidth", getWidth(), nullptr);
}
