#include "PluginEditor.h"

namespace col
{
    const juce::Colour bg     { 0xff12151c };
    const juce::Colour panel  { 0xff1d2230 };
    const juce::Colour riser  { 0xfff2b53c };
    const juce::Colour hit    { 0xff3c8cf2 };
    const juce::Colour noise  { 0xffd9d9d9 };
    const juce::Colour filter { 0xff3cf2a6 };
    const juce::Colour duck   { 0xfff2593c };
    const juce::Colour delay  { 0xffb46cf2 };
    const juce::Colour text   { 0xffc9cfdb };
}

//============================== WaveView ==============================
void WaveView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff0b0d12));
    g.fillRoundedRectangle (b, 6.0f);

    auto r = proc.getRendered();
    if (r == nullptr)
    {
        g.setColour (col::text.withAlpha (0.6f));
        g.setFont (18.0f);
        g.drawText ("Drag & drop a sample here (or click LOAD SAMPLE)", getLocalBounds(), juce::Justification::centred);
    }
    else
    {
        const int L = r->riser.getNumSamples(), H = r->hit.getNumSamples();
        const int W = juce::jmax (1, getWidth()), Ht = juce::jmax (1, getHeight());
        const int split = (int) ((double) L / (L + H) * W);

        if (cachedFor != r.get() || cache.getWidth() != W || cache.getHeight() != Ht)
        {
            cache = juce::Image (juce::Image::ARGB, W, Ht, true);
            juce::Graphics ig (cache);
            const float mid = Ht * 0.5f;
            const double perPx = (double) (L + H) / W;
            for (int x = 0; x < W; ++x)
            {
                const int a = (int) (x * perPx), e = juce::jmin (L + H, (int) ((x + 1) * perPx) + 1);
                const int step = juce::jmax (1, (e - a) / 64);
                float pk = 0.0f;
                for (int i = a; i < e; i += step)
                {
                    const float v = i < L ? std::abs (r->riser.getSample (0, i)) : std::abs (r->hit.getSample (0, i - L));
                    pk = juce::jmax (pk, v);
                }
                ig.setColour (x < split ? col::riser : col::hit);
                const float hh = juce::jmin (1.0f, pk) * (mid - 6.0f);
                ig.drawVerticalLine (x, mid - hh, mid + hh + 1.0f);
            }
            cachedFor = r.get();
        }
        g.setColour (col::riser.withAlpha (0.07f));
        g.fillRect (0, 0, split, Ht);
        g.drawImageAt (cache, 0, 0);
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.drawVerticalLine (split, 0.0f, (float) Ht);

        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.setColour (col::riser); g.drawText ("RISER", 8, Ht - 22, 80, 18, juce::Justification::left);
        g.setColour (col::hit);   g.drawText ("HIT", W - 88, Ht - 22, 80, 18, juce::Justification::right);

        const float prog = proc.playProgress.load();
        if (prog >= 0.0f)
        {
            const float x = prog <= 1.0f ? prog * split : split + (prog - 1.0f) * (W - split);
            g.setColour (juce::Colours::white);
            g.drawVerticalLine ((int) x, 0.0f, (float) Ht);
        }
    }

    if (dragHover)
    {
        g.setColour (col::riser);
        g.drawRoundedRectangle (b.reduced (2.0f), 6.0f, 3.0f);
    }
}

void WaveView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6 || proc.getRendered() == nullptr) return;
    dragging = true;
    auto f = proc.exportWav();
    if (f.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

//============================== DragOut ==============================
void DragOut::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (col::hit.withAlpha (isMouseOver() ? 0.35f : 0.18f));
    g.fillRoundedRectangle (b, 5.0f);
    g.setColour (col::hit);
    g.drawRoundedRectangle (b, 5.0f, 1.5f);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText ("DRAG TO FL", getLocalBounds(), juce::Justification::centred);
}

void DragOut::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    dragging = true;
    auto f = proc.exportWav();
    if (f.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

//============================== Editor ==============================
RewindEditor::RewindEditor (RewindProcessor& p)
    : AudioProcessorEditor (&p), proc (p), wave (p), dragOut (p)
{
    lnf.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    lnf.setColour (juce::Slider::textBoxTextColourId, col::text);
    lnf.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0b0d12));
    lnf.setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff3a4152));
    lnf.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2a3040));
    lnf.setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1d2230));
    setLookAndFeel (&lnf);

    for (auto* c : { (juce::Component*) &wave, (juce::Component*) &dragOut, (juce::Component*) &loadBtn,
                     (juce::Component*) &playBtn, (juce::Component*) &stopBtn, (juce::Component*) &nameLabel })
        addAndMakeVisible (c);

    nameLabel.setFont (juce::FontOptions (16.0f));
    nameLabel.setJustificationType (juce::Justification::centredRight);
    nameLabel.setColour (juce::Label::textColourId, col::text);
    loadBtn.setColour (juce::TextButton::buttonColourId, col::riser.withAlpha (0.25f));
    playBtn.setColour (juce::TextButton::buttonColourId, col::riser.withAlpha (0.25f));
    stopBtn.setColour (juce::TextButton::buttonColourId, col::hit.withAlpha (0.25f));

    loadBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Load sample", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  auto f = fc.getResult();
                                  if (f.existsAsFile()) { proc.loadSample (f); lastKey = proc.offlineKey(); }
                              });
    };
    playBtn.onClick = [this] { proc.triggerPreview(); };
    stopBtn.onClick = [this] { proc.stopPlayback(); };

    setupCombo (length, "length", "LENGTH");
    setupKnob (lush, "lush", "LUSH", col::riser);
    setupKnob (fade, "fade", "FADE IN", col::riser);
    setupKnob (riserVol, "riserVol", "RISER VOL", col::riser);

    setupToggle (noiseOn, "noiseOn", "ON");
    setupKnob (noiseVol, "noiseVol", "NOISE VOL", col::noise);

    setupCombo (fType, "fType", "TYPE");
    setupKnob (fStart, "fStart", "START", col::filter);
    setupKnob (fEnd, "fEnd", "END", col::filter);
    setupKnob (fRes, "fRes", "RES", col::filter);

    setupToggle (duckOn, "duckOn", "ON");
    setupCombo (duckRate, "duckRate", "SPEED");
    setupKnob (duckDepth, "duckDepth", "DEPTH", col::duck);

    setupToggle (delayOn, "delayOn", "ON");
    setupCombo (delayTime, "delayTime", "TIME");
    setupKnob (delayFb, "delayFb", "FEEDBACK", col::delay);
    setupKnob (delayMix, "delayMix", "MIX", col::delay);

    setupKnob (hitVol, "hitVol", "HIT VOL", col::hit);
    setupKnob (master, "master", "MASTER", juce::Colours::white);

    panels = { { "RISER  (offline render)", col::riser, {} }, { "NOISE", col::noise, {} },
               { "FILTER SWEEP", col::filter, {} },       { "VOLUME DUCK", col::duck, {} },
               { "DELAY  (ping-pong)", col::delay, {} },   { "OUTPUT", col::hit, {} } };

    lastKey = proc.offlineKey();
    setSize (1000, 600);
    startTimerHz (30);
}

RewindEditor::~RewindEditor() { setLookAndFeel (nullptr); }

void RewindEditor::setupKnob (Knob& k, const juce::String& id, const juce::String& name, juce::Colour c)
{
    k.s.setColour (juce::Slider::rotarySliderFillColourId, c);
    k.s.setColour (juce::Slider::thumbColourId, c);
    k.s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 86, 24);
    k.l.setText (name, juce::dontSendNotification);
    k.l.setJustificationType (juce::Justification::centred);
    k.l.setColour (juce::Label::textColourId, col::text);
    k.l.setFont (juce::FontOptions (15.5f, juce::Font::bold));
    addAndMakeVisible (k.s); addAndMakeVisible (k.l);
    k.a = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.s);
}

void RewindEditor::setupCombo (Combo& c, const juce::String& id, const juce::String& name)
{
    if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c.c.addItemList (prm->choices, 1);
    c.l.setText (name, juce::dontSendNotification);
    c.l.setJustificationType (juce::Justification::centred);
    c.l.setColour (juce::Label::textColourId, col::text);
    c.l.setFont (juce::FontOptions (15.5f, juce::Font::bold));
    addAndMakeVisible (c.c); addAndMakeVisible (c.l);
    c.a = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c.c);
}

void RewindEditor::setupToggle (Toggle& t, const juce::String& id, const juce::String& name)
{
    t.b.setButtonText (name);
    t.b.setColour (juce::ToggleButton::textColourId, col::text);
    t.b.setColour (juce::ToggleButton::tickColourId, col::riser);
    addAndMakeVisible (t.b);
    t.a = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, t.b);
}

void RewindEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);
    g.setColour (col::riser);
    g.setFont (juce::FontOptions (34.0f, juce::Font::bold));
    g.drawText ("REWIND", 20, 8, 170, 44, juce::Justification::centredLeft);

    for (auto& p : panels)
    {
        g.setColour (col::panel);
        g.fillRoundedRectangle (p.r.toFloat(), 8.0f);
        g.setColour (p.col);
        g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
        g.drawText (p.title, p.r.getX() + 12, p.r.getY() + 6, p.r.getWidth() - 80, 24, juce::Justification::centredLeft);
    }
    g.setColour (col::text.withAlpha (0.45f));
    g.setFont (juce::FontOptions (14.0f));
    g.drawText ("Drag the waveform or DRAG TO FL into the playlist  |  MIDI note = trigger  |  saved in Documents/Rewind Exports",
                20, getHeight() - 22, 900, 18, juce::Justification::centredLeft);
}

void RewindEditor::resized()
{
    loadBtn.setBounds (200, 14, 140, 32);
    playBtn.setBounds (350, 14, 70, 32);
    stopBtn.setBounds (428, 14, 70, 32);
    dragOut.setBounds (508, 14, 170, 32);
    nameLabel.setBounds (690, 14, 290, 32);
    wave.setBounds (20, 58, 960, 140);

    const int y1 = 210, h1 = 175, y2 = 395, h2 = 175;
    panels[0].r = { 20, y1, 420, h1 };
    panels[1].r = { 450, y1, 160, h1 };
    panels[2].r = { 620, y1, 360, h1 };
    panels[3].r = { 20, y2, 300, h2 };
    panels[4].r = { 330, y2, 390, h2 };
    panels[5].r = { 730, y2, 250, h2 };

    auto content = [] (juce::Rectangle<int> r) { return r.reduced (8).withTrimmedTop (28); };
    auto placeKnob = [] (Knob& k, juce::Rectangle<int> r)
    {
        k.l.setBounds (r.removeFromTop (20));
        k.s.setBounds (r.reduced (2));
    };
    auto placeCombo = [] (Combo& c, juce::Rectangle<int> r)
    {
        c.l.setBounds (r.removeFromTop (20));
        c.c.setBounds (r.withSizeKeepingCentre (r.getWidth() - 6, 32).withY (r.getY() + 34));
    };
    auto toggleAt = [] (Toggle& t, juce::Rectangle<int> panel) { t.b.setBounds (panel.getRight() - 70, panel.getY() + 5, 64, 26); };

    {
        auto r = content (panels[0].r); const int w = r.getWidth() / 4;
        placeCombo (length, r.removeFromLeft (w));
        placeKnob (lush, r.removeFromLeft (w));
        placeKnob (fade, r.removeFromLeft (w));
        placeKnob (riserVol, r);
    }
    {
        toggleAt (noiseOn, panels[1].r);
        placeKnob (noiseVol, content (panels[1].r));
    }
    {
        auto r = content (panels[2].r); const int w = r.getWidth() / 4;
        placeCombo (fType, r.removeFromLeft (w + 10));
        placeKnob (fStart, r.removeFromLeft (w - 4));
        placeKnob (fEnd, r.removeFromLeft (w - 3));
        placeKnob (fRes, r);
    }
    {
        toggleAt (duckOn, panels[3].r);
        auto r = content (panels[3].r);
        placeCombo (duckRate, r.removeFromLeft (r.getWidth() / 2 + 30));
        placeKnob (duckDepth, r);
    }
    {
        toggleAt (delayOn, panels[4].r);
        auto r = content (panels[4].r); const int w = r.getWidth() / 3;
        placeCombo (delayTime, r.removeFromLeft (w));
        placeKnob (delayFb, r.removeFromLeft (w));
        placeKnob (delayMix, r);
    }
    {
        auto r = content (panels[5].r);
        placeKnob (hitVol, r.removeFromLeft (r.getWidth() / 2));
        placeKnob (master, r);
    }
}

bool RewindEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg")) return true;
    return false;
}

void RewindEditor::filesDropped (const juce::StringArray& files, int, int)
{
    wave.dragHover = false;
    for (auto& f : files)
        if (proc.loadSample (juce::File (f))) { lastKey = proc.offlineKey(); break; }
    repaint();
}

void RewindEditor::timerCallback()
{
    // re-render the riser when Lush / Length / Fade / tempo change (debounced)
    const float key = proc.offlineKey();
    if (key != lastKey)
    {
        lastKey = key;
        settleTicks = 5;
    }
    else if (settleTicks > 0 && --settleTicks == 0)
    {
        proc.render();
    }

    const auto nm = proc.sampleName.isEmpty() ? juce::String ("No sample loaded") : proc.sampleName;
    if (nameLabel.getText() != nm) nameLabel.setText (nm, juce::dontSendNotification);
    wave.repaint();
}
