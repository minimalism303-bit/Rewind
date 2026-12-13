#pragma once
#include "PluginProcessor.h"

struct RewindLnF : public juce::LookAndFeel_V4
{
    RewindLnF();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getLabelFont (juce::Label&) override { return juce::FontOptions (15.0f); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (15.5f); }
    juce::Font getPopupMenuFont() override { return juce::FontOptions (16.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::FontOptions (15.5f, juce::Font::bold); }
};

class WaveView : public juce::Component
{
public:
    explicit WaveView (RewindProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
    bool dragHover = false;
private:
    float liveGain (bool riserSide, float prog, double& phase, double secPerPx) const;
    RewindProcessor& proc;
    std::vector<float> peaks;
    const Rendered* peaksFor = nullptr;
    int split = 0;
    bool dragging = false;
};

class DragOut : public juce::Component
{
public:
    DragOut (RewindProcessor& p, int m, juce::String t, juce::Colour c) : proc (p), mask (m), text (std::move (t)), accent (c)
    { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
private:
    RewindProcessor& proc;
    int mask;
    juce::String text;
    juce::Colour accent;
    bool dragging = false;
};

class RewindEditor : public juce::AudioProcessorEditor,
                     public juce::FileDragAndDropTarget,
                     private juce::Timer
{
public:
    explicit RewindEditor (RewindProcessor&);
    ~RewindEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { wave.dragHover = true; wave.repaint(); }
    void fileDragExit (const juce::StringArray&) override { wave.dragHover = false; wave.repaint(); }
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    void timerCallback() override;

    struct Knob
    {
        juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label l;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a;
    };
    struct Combo
    {
        juce::ComboBox c;
        juce::Label l;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> a;
    };
    struct Toggle
    {
        juce::ToggleButton b;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> a;
    };
    struct Card { juce::String title; juce::Rectangle<int> r; juce::Colour c; };

    Knob& knob (const juce::String& id, const juce::String& name, juce::Colour c);
    Combo& combo (const juce::String& id, const juce::String& name);
    Toggle& toggle (const juce::String& id, juce::Colour c);
    void buildChain (const juce::String& pre, juce::Colour c);
    void layoutChain (const juce::String& pre, juce::Rectangle<int> col, juce::Colour c);
    void placeKnob (const juce::String& id, juce::Rectangle<int> r);
    void placeCombo (const juce::String& id, juce::Rectangle<int> r);
    Card& addCard (const juce::String& title, juce::Rectangle<int> r, juce::Colour c, const juce::String& toggleId = {});

    RewindProcessor& proc;
    RewindLnF lnf;
    WaveView wave;
    DragOut dragRiser, dragBoth, dragHit;
    juce::TextButton loadBtn { "LOAD SAMPLE" }, playBtn { "PLAY" }, stopBtn { "STOP" };
    juce::Label nameLabel;
    std::unique_ptr<juce::FileChooser> chooser;

    std::map<juce::String, std::unique_ptr<Knob>> knobs;
    std::map<juce::String, std::unique_ptr<Combo>> combos;
    std::map<juce::String, std::unique_ptr<Toggle>> toggles;
    std::vector<Card> cards;
    juce::Image backdrop;

    float lastKey = -1.0f;
    int settleTicks = 0;
};
