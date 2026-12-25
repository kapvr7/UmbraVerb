#include <juce_audio_utils/juce_audio_utils.h>
#include "Reverb.h"
using APVTS = juce::AudioProcessorValueTreeState;

struct Knob { const char* id; const char* name; float lo, hi, def, mid; const char* unit; };
static const Knob knobs[] = {
    {"mix", "Mix", 0, 100, 35, 50, " %"},          {"predelay", "Predelay", 0, 500, 20, 80, " ms"},
    {"decay", "Decay", .2f, 30, 2.5f, 3, " s"},    {"size", "Size", 0, 100, 50, 50, " %"},
    {"diffusion", "Diffusion", 0, 100, 80, 50, " %"}, {"modrate", "Mod rate", .05f, 5, .7f, 1, " Hz"},
    {"moddepth", "Mod depth", 0, 100, 40, 50, " %"}, {"bassmult", "Bass decay", .25f, 4, 1.2f, 1, " x"},
    {"bassfreq", "Bass freq", 100, 2000, 400, 500, " Hz"}, {"damping", "Damping", 500, 20000, 6000, 4000, " Hz"},
    {"locut", "Low cut", 10, 1000, 20, 150, " Hz"}, {"hicut", "High cut", 1000, 20000, 16000, 6000, " Hz"},
    {"width", "Width", 0, 150, 100, 75, " %"}};
static const juce::StringArray modes {"Room", "Chamber", "Plate", "Hall", "Ambient"}, colours {"Modern", "Warm", "Vintage"};

static APVTS::ParameterLayout layout() {
    APVTS::ParameterLayout l;
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"mode", 1}, "Mode", modes, 3));
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"colour", 1}, "Colour", colours, 0));
    for (auto& k : knobs) {
        juce::NormalisableRange<float> r(k.lo, k.hi, .01f);
        if (k.mid > k.lo && k.mid < k.hi) r.setSkewForCentre(k.mid);
        l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{k.id, 1}, k.name, r, k.def,
              juce::AudioParameterFloatAttributes().withLabel(k.unit)));
    }
    return l;
}

struct Processor : juce::AudioProcessor {
    APVTS state {*this, nullptr, "state", layout()};
    umbra::Reverb reverb;
    Processor() : AudioProcessor(BusesProperties().withInput("In", juce::AudioChannelSet::stereo())
                                                  .withOutput("Out", juce::AudioChannelSet::stereo())) {}
    float get(const char* id) { return state.getRawParameterValue(id)->load(); }
    void prepareToPlay(double sr, int) override { reverb.prepare(sr); }
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& b) const override {
        return b.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
            && b.getMainInputChannelSet() == juce::AudioChannelSet::stereo();
    }
    void processBlock(juce::AudioBuffer<float>& a, juce::MidiBuffer&) override {
        juce::ScopedNoDenormals nd;
        umbra::Params p {(int)get("mode"), (int)get("colour"), get("mix") / 100, get("predelay"), get("decay"),
            get("size") / 100, get("diffusion") / 100, get("modrate"), get("moddepth") / 100, get("bassmult"),
            get("bassfreq"), get("damping"), get("locut"), get("hicut"), get("width") / 100};
        reverb.process(a.getWritePointer(0), a.getWritePointer(1), a.getNumSamples(), p);
    }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Umbra Verb"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 30; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& m) override {
        if (auto x = state.copyState().createXml()) copyXmlToBinary(*x, m);
    }
    void setStateInformation(const void* d, int n) override {
        if (auto x = getXmlFromBinary(d, n)) state.replaceState(juce::ValueTree::fromXml(*x));
    }
};

static const juce::Colour bg {0xff12141c}, panel {0xff1b1e2a}, text {0xffe6e8f2}, dim {0xff8b90a8}, accent {0xff9d8cff};

struct Look : juce::LookAndFeel_V4 {
    Look() {
        setColour(juce::Slider::textBoxTextColourId, dim);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Label::textColourId, text);
        setColour(juce::ComboBox::backgroundColourId, panel);
        setColour(juce::ComboBox::outlineColourId, accent.withAlpha(.35f));
        setColour(juce::ComboBox::textColourId, text);
        setColour(juce::PopupMenu::backgroundColourId, panel);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha(.3f));
    }
    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1,
                          juce::Slider&) override {
        auto r = juce::Rectangle<int>(x, y, w, h).toFloat().reduced(8);
        const float rad = juce::jmin(r.getWidth(), r.getHeight()) / 2, a = a0 + pos * (a1 - a0);
        const auto c = r.getCentre();
        auto arc = [&](float to, juce::Colour col) {
            juce::Path p; p.addCentredArc(c.x, c.y, rad, rad, 0, a0, to, true);
            g.setColour(col);
            g.strokePath(p, juce::PathStrokeType(4, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        arc(a1, panel.brighter(.2f));
        arc(a, accent);
        g.setColour(panel);
        g.fillEllipse(juce::Rectangle<float>(rad * 1.4f, rad * 1.4f).withCentre(c));
        g.setColour(text);
        g.drawLine({c.getPointOnCircumference(rad * .3f, a), c.getPointOnCircumference(rad * .66f, a)}, 2.5f);
    }
};

struct Editor : juce::AudioProcessorEditor {
    Look look;
    juce::ComboBox mode, colour;
    juce::Slider sliders[13];
    juce::Label labels[13];
    std::unique_ptr<APVTS::ComboBoxAttachment> modeA, colourA;
    std::unique_ptr<APVTS::SliderAttachment> att[13];
    Editor(Processor& p) : AudioProcessorEditor(p) {
        setLookAndFeel(&look);
        mode.addItemList(modes, 1); colour.addItemList(colours, 1);
        addAndMakeVisible(mode); addAndMakeVisible(colour);
        modeA = std::make_unique<APVTS::ComboBoxAttachment>(p.state, "mode", mode);
        colourA = std::make_unique<APVTS::ComboBoxAttachment>(p.state, "colour", colour);
        for (int i = 0; i < 13; ++i) {
            auto& s = sliders[i];
            s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 90, 18);
            addAndMakeVisible(s);
            att[i] = std::make_unique<APVTS::SliderAttachment>(p.state, knobs[i].id, s);
            s.setTextValueSuffix(knobs[i].unit);
            s.setNumDecimalPlacesToDisplay(knobs[i].hi <= 30 ? 2 : 0);
            s.updateText();
            labels[i].setText(knobs[i].name, juce::dontSendNotification);
            labels[i].setJustificationType(juce::Justification::centred);
            addAndMakeVisible(labels[i]);
        }
        setSize(770, 360);
    }
    ~Editor() override { setLookAndFeel(nullptr); }
    void paint(juce::Graphics& g) override {
        g.fillAll(bg);
        g.setColour(text);
        g.setFont(juce::Font(juce::FontOptions(24.f, juce::Font::bold)));
        g.drawText("Umbra Verb", 24, 14, 250, 36, juce::Justification::centredLeft);
    }
    void resized() override {
        mode.setBounds(470, 18, 140, 30); colour.setBounds(620, 18, 126, 30);
        for (int i = 0; i < 13; ++i) {
            const int col = i % 7, row = i / 7, x = 14 + col * 106, y = 70 + row * 140;
            labels[i].setBounds(x, y, 106, 20);
            sliders[i].setBounds(x, y + 20, 106, 110);
        }
    }
};
juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
