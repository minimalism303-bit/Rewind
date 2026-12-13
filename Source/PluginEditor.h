#pragma once
#include "PluginProcessor.h"

class WaveView : public juce::Component
{
public:
    explicit WaveView (RewindProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
    bool dragHover = false;
    bool dragging = false;
private:
    RewindProcessor& proc;
    juce::Image cache;
    const Rendered* cachedFor = nullptr;
};

struct BigLnF : public juce::LookAndFeel_V4
{
    juce::Font getLabelFont (juce::Label& l) override { return juce::FontOptions (l.getFont().getHeight() > 15.0f ? l.getFont().getHeight() : 15.5f); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (16.0f); }
    juce::Font getPopupMenuFont() override { return juce::FontOptions (16.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::FontOptions (16.0f, juce::Font::bold); }
};

class DragOut : public juce::Component
{
public:
    explicit DragOut (RewindProcessor& p) : proc (p) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
private:
    RewindProcessor& proc;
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
    void fileDragEnter (const juce::StringArray&, int, int) override { wave.dragHover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { wave.dragHover = false; repaint(); }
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

    void setupKnob (Knob&, const juce::String& id, const juce::String& name, juce::Colour);
    void setupCombo (Combo&, const juce::String& id, const juce::String& name);
    void setupToggle (Toggle&, const juce::String& id, const juce::String& name);

    RewindProcessor& proc;
    BigLnF lnf;
    WaveView wave;
    DragOut dragOut;
    juce::TextButton loadBtn { "LOAD SAMPLE" }, playBtn { "PLAY" }, stopBtn { "STOP" };
    juce::Label nameLabel;
    std::unique_ptr<juce::FileChooser> chooser;

    Knob lush, fade, riserVol, noiseVol, fStart, fEnd, fRes, duckDepth, delayFb, delayMix, hitVol, master;
    Combo length, fType, duckRate, delayTime;
    Toggle noiseOn, duckOn, delayOn;

    struct Panel { juce::String title; juce::Colour col; juce::Rectangle<int> r; };
    std::vector<Panel> panels;

    float lastKey = -1.0f;
    int settleTicks = 0;
};
