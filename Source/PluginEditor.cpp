#include "PluginEditor.h"

namespace col
{
    const juce::Colour riser  { 0xffff5546 };
    const juce::Colour hit    { 0xff4fb3ff };
    const juce::Colour white  { 0xffeeeef0 };
    const juce::Colour text   { 0xffd6d7db };
    const juce::Colour dim    { 0xff8a8c93 };
    const juce::Colour card   { 0xff1b1c20 };
    const juce::Colour edge   { 0xff303238 };
    const juce::Colour well   { 0xff0c0d10 };
}

//============================== Look and feel ==============================
RewindLnF::RewindLnF()
{
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxTextColourId, col::text);
    setColour (juce::Label::textColourId, col::text);
    setColour (juce::ComboBox::textColourId, col::white);
    setColour (juce::ComboBox::arrowColourId, col::text);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1d1e23));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff3a3c44));
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::TextButton::textColourOffId, col::white);
    setColour (juce::TextButton::textColourOnId, col::white);
}

void RewindLnF::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
    const float ang = a0 + pos * (a1 - a0);

    // recessed well
    g.setColour (col::well);
    g.fillEllipse (c.x - R, c.y - R, 2 * R, 2 * R);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawEllipse (c.x - R, c.y - R, 2 * R, 2 * R, 1.0f);

    // arc
    const float arcR = R - 4.0f;
    const float thick = juce::jmax (3.0f, R * 0.09f);
    juce::Path track;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, a0, a1, true);
    g.setColour (juce::Colour (0xff2a2c32));
    g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path val;
    val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, a0, ang, true);
    g.setColour (accent.withAlpha (0.25f));
    g.strokePath (val, juce::PathStrokeType (thick * 2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accent);
    g.strokePath (val, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // metal knob
    const float kr = R * 0.68f;
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (c.x - kr, c.y - kr + 3.0f, 2 * kr, 2 * kr);
    juce::ColourGradient grad (juce::Colour (0xfff2f2f3), c.x - kr * 0.3f, c.y - kr, juce::Colour (0xff85878d), c.x + kr * 0.3f, c.y + kr, false);
    g.setGradientFill (grad);
    g.fillEllipse (c.x - kr, c.y - kr, 2 * kr, 2 * kr);
    g.setColour (juce::Colour (0xff4a4c52));
    g.drawEllipse (c.x - kr, c.y - kr, 2 * kr, 2 * kr, 1.0f);

    juce::Path ptr;
    ptr.addRoundedRectangle (-1.6f, -kr * 0.92f, 3.2f, kr * 0.48f, 1.6f);
    g.setColour (juce::Colour (0xff17181b));
    g.fillPath (ptr, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
}

void RewindLnF::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hl, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    const auto accent = b.findColour (juce::ToggleButton::tickColourId);
    const float rad = r.getHeight() * 0.5f;
    g.setColour (on ? accent.withAlpha (0.18f) : juce::Colour (0xff121316));
    g.fillRoundedRectangle (r, rad);
    g.setColour (on ? accent : (hl ? col::dim : juce::Colour (0xff45474e)));
    g.drawRoundedRectangle (r, rad, 1.2f);
    const float d = 8.0f;
    if (on)
    {
        g.setColour (accent.withAlpha (0.4f));
        g.fillEllipse (r.getX() + 6.0f, r.getCentreY() - d, d * 2.0f, d * 2.0f);
    }
    g.setColour (on ? accent : juce::Colour (0xff3b3d44));
    g.fillEllipse (r.getX() + 10.0f, r.getCentreY() - d * 0.5f, d, d);
    g.setColour (on ? col::white : col::dim);
    g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
    g.drawText (on ? "ON" : "OFF", r.withTrimmedLeft (18.0f), juce::Justification::centred);
}

void RewindLnF::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg, bool hl, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    juce::ColourGradient grad (juce::Colour (0xff34363c), 0, r.getY(), juce::Colour (0xff1c1d21), 0, r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, 5.0f);
    if (hl || down) { g.setColour (juce::Colours::white.withAlpha (down ? 0.12f : 0.06f)); g.fillRoundedRectangle (r, 5.0f); }
    g.setColour (bg);
    g.drawRoundedRectangle (r, 5.0f, 1.3f);
}

void RewindLnF::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (juce::Colour (0xff111215));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (box.hasKeyboardFocus (false) ? col::dim : juce::Colour (0xff3d3f46));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 16.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 5.0f, ay - 3.0f, ax + 5.0f, ay - 3.0f, ax, ay + 3.5f);
    g.setColour (col::text);
    g.fillPath (arrow);
}

//============================== WaveView ==============================
float WaveView::liveGain (bool riserSide, float prog, double& phase, double secPerPx) const
{
    const juce::String pre = riserSide ? "r_" : "h_";
    float g = juce::Decibels::decibelsToGain (proc.p (pre + "vol"), -47.9f)
            * juce::Decibels::decibelsToGain (proc.p ("master"), -47.9f);
    if (proc.p (pre + "duckOn") > 0.5f)
    {
        phase += rw::duckCyclesPerBeat ((int) proc.p (pre + "duckRate"), prog) * proc.hostBpm.load() / 60.0 * secPerPx;
        phase -= std::floor (phase);
        g *= rw::duckGain (phase, proc.p (pre + "duckDepth"));
    }
    return g;
}

void WaveView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (col::well);
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);

    auto r = proc.getRendered();
    const int W = juce::jmax (1, getWidth()), Ht = juce::jmax (1, getHeight());

    if (r == nullptr)
    {
        g.setColour (col::text.withAlpha (0.6f));
        g.setFont (juce::FontOptions (19.0f));
        g.drawText ("Drag & drop a sample here  (or LOAD SAMPLE)", getLocalBounds(), juce::Justification::centred);
    }
    else
    {
        const int L = r->riser.getNumSamples(), H = r->hit.getNumSamples();
        if (peaksFor != r.get() || (int) peaks.size() != W)
        {
            peaks.assign ((size_t) W, 0.0f);
            const double perPx = (double) (L + H) / W;
            for (int x = 0; x < W; ++x)
            {
                const int a = (int) (x * perPx), e = juce::jmin (L + H, (int) ((x + 1) * perPx) + 1);
                const int step = juce::jmax (1, (e - a) / 96);
                float pk = 0.0f;
                for (int i = a; i < e; i += step)
                {
                    const float v = i < L ? juce::jmax (std::abs (r->riser.getSample (0, i)), std::abs (r->riser.getSample (1, i)))
                                          : juce::jmax (std::abs (r->hit.getSample (0, i - L)), std::abs (r->hit.getSample (1, i - L)));
                    pk = juce::jmax (pk, v);
                }
                peaks[(size_t) x] = pk;
            }
            split = (int) ((double) L / (L + H) * W);
            peaksFor = r.get();
        }

        const float mid = Ht * 0.5f, half = mid - 10.0f;
        const double secPerPx = (double) (L + H) / W / r->sr;
        double phR = 0.0, phH = 0.0;

        g.setColour (col::riser.withAlpha (0.05f));
        g.fillRect (0, 0, split, Ht);
        g.setColour (col::hit.withAlpha (0.04f));
        g.fillRect (split, 0, W - split, Ht);

        for (int x = 0; x < W; ++x)
        {
            const bool rs = x < split;
            const float prog = rs ? (split > 0 ? (float) x / split : 0.0f) : (float) (x - split) / juce::jmax (1, W - split);
            const float gain = liveGain (rs, prog, rs ? phR : phH, secPerPx);
            const float pk = peaks[(size_t) x];
            const auto c = rs ? col::riser : col::hit;
            const float raw = juce::jmin (1.0f, pk) * half;
            g.setColour (c.withAlpha (0.13f));
            g.drawVerticalLine (x, mid - raw, mid + raw + 1.0f);
            const float hh = juce::jmin (1.0f, pk * gain) * half;
            g.setColour (c);
            g.drawVerticalLine (x, mid - hh, mid + hh + 1.0f);
        }
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawVerticalLine (split, 4.0f, (float) Ht - 4.0f);

        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.setColour (col::riser); g.drawText ("RISER", 12, Ht - 26, 100, 20, juce::Justification::left);
        g.setColour (col::hit);   g.drawText ("HIT", W - 112, Ht - 26, 100, 20, juce::Justification::right);

        const float prog = proc.playProgress.load();
        if (prog >= 0.0f)
        {
            const float x = prog <= 1.0f ? prog * split : split + (prog - 1.0f) * (W - split);
            g.setColour (juce::Colours::white);
            g.fillRect (x - 1.0f, 0.0f, 2.0f, (float) Ht);
        }
    }

    if (dragHover)
    {
        g.setColour (col::riser);
        g.drawRoundedRectangle (b.reduced (2.0f), 8.0f, 3.0f);
    }
}

void WaveView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6 || proc.getRendered() == nullptr) return;
    dragging = true;
    auto f = proc.exportWav (e.getMouseDownX() < split ? 1 : 2);
    if (f.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

//============================== DragOut ==============================
void DragOut::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    juce::ColourGradient grad (accent.withAlpha (isMouseOver() ? 0.32f : 0.2f), 0, b.getY(),
                               accent.withAlpha (0.06f), 0, b.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (accent);
    g.drawRoundedRectangle (b, 6.0f, 1.5f);
    g.setColour (col::white);
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText (text, getLocalBounds(), juce::Justification::centred);
}

void DragOut::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    dragging = true;
    auto f = proc.exportWav (mask);
    if (f.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

//============================== Editor ==============================
RewindEditor::RewindEditor (RewindProcessor& p)
    : AudioProcessorEditor (&p), proc (p), wave (p),
      dragRiser (p, 1, "DRAG RISER  >  FL", col::riser),
      dragBoth (p, 3, "DRAG BOTH", col::white),
      dragHit (p, 2, "DRAG HIT  >  FL", col::hit)
{
    setLookAndFeel (&lnf);

    for (auto* c : { (juce::Component*) &wave, (juce::Component*) &dragRiser, (juce::Component*) &dragBoth,
                     (juce::Component*) &dragHit, (juce::Component*) &loadBtn, (juce::Component*) &playBtn,
                     (juce::Component*) &stopBtn, (juce::Component*) &nameLabel })
        addAndMakeVisible (c);

    nameLabel.setFont (juce::FontOptions (16.0f));
    nameLabel.setJustificationType (juce::Justification::centredRight);
    nameLabel.setColour (juce::Label::textColourId, col::text);
    loadBtn.setColour (juce::TextButton::buttonColourId, col::white.withAlpha (0.5f));
    playBtn.setColour (juce::TextButton::buttonColourId, col::riser);
    stopBtn.setColour (juce::TextButton::buttonColourId, col::hit);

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

    combo ("length", "LENGTH");
    combo ("stretch", "STRETCH");
    knob ("lush", "LUSH", col::white);
    knob ("fade", "FADE IN", col::white);
    knob ("master", "MASTER", col::white);

    buildChain ("r_", col::riser);
    buildChain ("h_", col::hit);

    lastKey = proc.offlineKey();
    setSize (1200, 800);
    startTimerHz (30);
}

RewindEditor::~RewindEditor() { setLookAndFeel (nullptr); }

RewindEditor::Knob& RewindEditor::knob (const juce::String& id, const juce::String& name, juce::Colour c)
{
    auto k = std::make_unique<Knob>();
    k->s.setColour (juce::Slider::rotarySliderFillColourId, c);
    k->s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 22);
    k->l.setText (name, juce::dontSendNotification);
    k->l.setJustificationType (juce::Justification::centred);
    k->l.setColour (juce::Label::textColourId, col::text);
    k->l.setFont (juce::FontOptions (14.5f, juce::Font::bold));
    addAndMakeVisible (k->s); addAndMakeVisible (k->l);
    k->a = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k->s);
    auto& ref = *k;
    knobs[id] = std::move (k);
    return ref;
}

RewindEditor::Combo& RewindEditor::combo (const juce::String& id, const juce::String& name)
{
    auto c = std::make_unique<Combo>();
    if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c->c.addItemList (prm->choices, 1);
    c->l.setText (name, juce::dontSendNotification);
    c->l.setJustificationType (juce::Justification::centred);
    c->l.setColour (juce::Label::textColourId, col::text);
    c->l.setFont (juce::FontOptions (14.5f, juce::Font::bold));
    addAndMakeVisible (c->c); addAndMakeVisible (c->l);
    c->a = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c->c);
    auto& ref = *c;
    combos[id] = std::move (c);
    return ref;
}

RewindEditor::Toggle& RewindEditor::toggle (const juce::String& id, juce::Colour c)
{
    auto t = std::make_unique<Toggle>();
    t->b.setColour (juce::ToggleButton::tickColourId, c);
    addAndMakeVisible (t->b);
    t->a = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, t->b);
    auto& ref = *t;
    toggles[id] = std::move (t);
    return ref;
}

void RewindEditor::buildChain (const juce::String& pre, juce::Colour c)
{
    knob (pre + "vol", "VOLUME", c);
    toggle (pre + "noiseOn", c);   knob (pre + "noiseVol", "LEVEL", c);
    combo (pre + "fType", {});
    knob (pre + "fStart", "START", c); knob (pre + "fEnd", "END", c); knob (pre + "fRes", "RES", c);
    toggle (pre + "duckOn", c);    combo (pre + "duckRate", "SPEED"); knob (pre + "duckDepth", "DEPTH", c);
    toggle (pre + "delayOn", c);   combo (pre + "delayTime", "TIME");
    knob (pre + "delayFb", "FEEDBACK", c); knob (pre + "delayMix", "MIX", c);
    toggle (pre + "revOn", c);
    knob (pre + "revSize", "SIZE", c); knob (pre + "revDamp", "DAMP", c);
    knob (pre + "revWidth", "WIDTH", c); knob (pre + "revMix", "MIX", c);
    knob (pre + "rduck", "AMOUNT", c); combo (pre + "rduckSpeed", "RELEASE");
}

void RewindEditor::placeKnob (const juce::String& id, juce::Rectangle<int> r)
{
    auto& k = *knobs[id];
    k.l.setBounds (r.removeFromTop (20));
    k.s.setBounds (r);
}

void RewindEditor::placeCombo (const juce::String& id, juce::Rectangle<int> r)
{
    auto& c = *combos[id];
    c.l.setBounds (r.removeFromTop (20));
    c.c.setBounds (r.withSizeKeepingCentre (r.getWidth() - 6, 30).withY (r.getY() + 4));
}

RewindEditor::Card& RewindEditor::addCard (const juce::String& title, juce::Rectangle<int> r, juce::Colour c, const juce::String& toggleId)
{
    cards.push_back ({ title, r, c });
    if (toggleId.isNotEmpty())
        toggles[toggleId]->b.setBounds (r.getRight() - 62, r.getY() + 6, 56, 24);
    return cards.back();
}

void RewindEditor::layoutChain (const juce::String& pre, juce::Rectangle<int> col, juce::Colour c)
{
    const int x = col.getX(), y = col.getY();
    auto content = [] (juce::Rectangle<int> r) { return r.reduced (10).withTrimmedTop (28); };

    // row 1
    auto lvl = addCard ("LEVEL", { x, y, 96, 150 }, c).r;
    placeKnob (pre + "vol", content (lvl));
    auto nz = addCard ("NOISE", { x + 104, y, 138, 150 }, c, pre + "noiseOn").r;
    placeKnob (pre + "noiseVol", content (nz));
    auto fl = addCard ("FILTER", { x + 250, y, 220, 150 }, c).r;
    combos[pre + "fType"]->c.setBounds (fl.getX() + 78, fl.getY() + 6, fl.getWidth() - 86, 26);
    combos[pre + "fType"]->l.setBounds (0, 0, 0, 0);
    {
        auto r = content (fl).withTrimmedTop (6); const int w = r.getWidth() / 3;
        placeKnob (pre + "fStart", r.removeFromLeft (w));
        placeKnob (pre + "fEnd", r.removeFromLeft (w));
        placeKnob (pre + "fRes", r);
    }
    // row 2
    auto dk = addCard ("VOL DUCK", { x, y + 158, 200, 150 }, c, pre + "duckOn").r;
    {
        auto r = content (dk);
        placeCombo (pre + "duckRate", r.removeFromLeft (r.getWidth() / 2 + 14));
        placeKnob (pre + "duckDepth", r);
    }
    auto dl = addCard ("DELAY", { x + 208, y + 158, 262, 150 }, c, pre + "delayOn").r;
    {
        auto r = content (dl); const int w = r.getWidth() / 3;
        placeCombo (pre + "delayTime", r.removeFromLeft (w + 10));
        placeKnob (pre + "delayFb", r.removeFromLeft (w - 5));
        placeKnob (pre + "delayMix", r);
    }
    // row 3
    auto rv = addCard ("REVERB", { x, y + 316, 290, 178 }, c, pre + "revOn").r;
    {
        auto r = content (rv); const int w = r.getWidth() / 4;
        placeKnob (pre + "revSize", r.removeFromLeft (w));
        placeKnob (pre + "revDamp", r.removeFromLeft (w));
        placeKnob (pre + "revWidth", r.removeFromLeft (w));
        placeKnob (pre + "revMix", r);
    }
    auto rd = addCard ("REVERB DUCK", { x + 298, y + 316, 172, 178 }, c).r;
    {
        auto r = content (rd);
        placeKnob (pre + "rduck", r.removeFromLeft (70));
        placeCombo (pre + "rduckSpeed", r);
    }
}

void RewindEditor::resized()
{
    cards.clear();
    loadBtn.setBounds (230, 14, 150, 36);
    playBtn.setBounds (390, 14, 84, 36);
    stopBtn.setBounds (482, 14, 84, 36);
    nameLabel.setBounds (600, 14, 580, 36);
    wave.setBounds (20, 62, 1160, 148);
    dragRiser.setBounds (20, 218, 470, 38);
    dragBoth.setBounds (500, 218, 200, 38);
    dragHit.setBounds (710, 218, 470, 38);

    layoutChain ("r_", { 20, 266, 470, 494 }, col::riser);
    layoutChain ("h_", { 710, 266, 470, 494 }, col::hit);

    auto src = addCard ("SOURCE", { 500, 266, 200, 308 }, col::white).r.reduced (10).withTrimmedTop (28);
    placeCombo ("length", src.removeFromTop (62));
    placeCombo ("stretch", src.removeFromTop (62));
    placeKnob ("lush", src.removeFromLeft (src.getWidth() / 2));
    placeKnob ("fade", src);
    auto ms = addCard ("MASTER", { 500, 582, 200, 178 }, col::white).r.reduced (10).withTrimmedTop (24);
    knobs["master"]->l.setBounds (0, 0, 0, 0);
    knobs["master"]->s.setBounds (ms);

    // brushed-metal backdrop, lighter centre strip
    backdrop = juce::Image (juce::Image::RGB, getWidth(), getHeight(), true);
    juce::Graphics g (backdrop);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1d1e22), 0, 0, juce::Colour (0xff0e0f12), 0, (float) getHeight(), false));
    g.fillAll();
    juce::Random rnd (7);
    for (int yy = 0; yy < getHeight(); ++yy)
    {
        g.setColour (juce::Colours::white.withAlpha (rnd.nextFloat() * 0.025f));
        g.drawHorizontalLine (yy, 0.0f, (float) getWidth());
    }
    juce::ColourGradient centre (juce::Colour (0xff3a3b41), 600.0f, 230.0f, juce::Colour (0x00000000), 600.0f, 800.0f, true);
    g.setGradientFill (centre);
    g.fillRect (480, 210, 240, 590);
}

void RewindEditor::paint (juce::Graphics& g)
{
    g.drawImageAt (backdrop, 0, 0);

    g.setColour (col::white);
    g.setFont (juce::FontOptions (32.0f).withKerningFactor (0.18f));
    g.drawText ("REWIND", 22, 12, 200, 40, juce::Justification::centredLeft);

    for (auto& c : cards)
    {
        auto r = c.r.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (r.translated (0.0f, 2.0f), 9.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff23242a), 0, r.getY(), col::card, 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (col::edge);
        g.drawRoundedRectangle (r.reduced (0.5f), 9.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + 8.0f, r.getRight() - 8.0f);

        g.setColour (c.c);
        g.fillEllipse (r.getX() + 12.0f, r.getY() + 14.0f, 7.0f, 7.0f);
        g.setColour (col::white);
        g.setFont (juce::FontOptions (15.5f, juce::Font::bold));
        g.drawText (c.title, (int) r.getX() + 26, (int) r.getY() + 6, (int) r.getWidth() - 34, 24, juce::Justification::centredLeft);
    }

    g.setColour (col::dim);
    g.setFont (juce::FontOptions (14.0f));
    g.drawText ("Drag the waveform (riser or hit side) or the DRAG buttons into FL  |  MIDI note = trigger  |  files also saved in Documents/Rewind Exports",
                20, getHeight() - 30, 1160, 22, juce::Justification::centredLeft);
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
    const float key = proc.offlineKey();
    if (std::abs (key - lastKey) > 1.0e-6f)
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
