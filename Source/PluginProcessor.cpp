#include "PluginProcessor.h"
#include "PluginEditor.h"

//============================== Engine ==============================
void Engine::prepare (double sampleRate)
{
    sr = sampleRate;
    juce::dsp::ProcessSpec spec { sr, 512, 2 };
    filter.prepare (spec);
    filter.reset();
    dl.setSize (2, (int) (sr * 4.0) + 1);
    dl.clear();
    w = 0;
    playing = false;
}

void Engine::trigger (float velocity)
{
    playing = true; pos = 0; vel = velocity; duckPhase = 0.0;
    filter.reset();
}

float Engine::progress (const Rendered& r) const
{
    if (! playing) return -1.0f;
    const int L = r.riser.getNumSamples(), H = r.hit.getNumSamples();
    if (pos < L) return L > 0 ? (float) pos / (float) L : 1.0f;
    return 1.0f + (H > 0 ? (float) (pos - L) / (float) H : 0.0f);
}

void Engine::process (float* outL, float* outR, int n, const Rendered& r, const Settings& s)
{
    const int L = r.riser.getNumSamples(), H = r.hit.getNumSamples();
    const float* rl = L > 0 ? r.riser.getReadPointer (0) : nullptr;
    const float* rr = L > 0 ? r.riser.getReadPointer (1) : nullptr;
    const float* hl = H > 0 ? r.hit.getReadPointer (0) : nullptr;
    const float* hr = H > 0 ? r.hit.getReadPointer (1) : nullptr;

    switch (s.filterType)
    {
        case 2:  filter.setType (juce::dsp::StateVariableTPTFilterType::highpass); break;
        case 3:  filter.setType (juce::dsp::StateVariableTPTFilterType::bandpass); break;
        default: filter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);  break;
    }
    filter.setResonance (s.fRes);

    const int dlSize = dl.getNumSamples();
    const int delaySamples = juce::jlimit (1, dlSize - 1, (int) (s.delayBeats * 60.0 / s.bpm * sr));
    float* d0 = dl.getWritePointer (0);
    float* d1 = dl.getWritePointer (1);
    const double nyq = sr * 0.45;

    for (int i = 0; i < n; ++i)
    {
        float dryL = 0, dryR = 0, sendL = 0, sendR = 0;

        if (playing)
        {
            if (pos < L)
            {
                const float prog = (float) pos / (float) L;
                float a = rl[pos], b = rr[pos];

                if (s.noiseOn)
                {
                    const float env = prog * prog;
                    a += (rng.nextFloat() * 2.0f - 1.0f) * s.noiseGain * env;
                    b += (rng.nextFloat() * 2.0f - 1.0f) * s.noiseGain * env;
                }

                if (s.filterType > 0)
                {
                    if ((pos & 31) == 0)
                    {
                        const double fc = s.fStart * std::pow ((double) s.fEnd / s.fStart, (double) prog);
                        filter.setCutoffFrequency ((float) juce::jlimit (20.0, nyq, fc));
                    }
                    a = filter.processSample (0, a);
                    b = filter.processSample (1, b);
                }

                if (s.duckOn)
                {
                    static const double base[] = { 1, 2, 4, 8, 1, 2 };
                    double cyclesPerBeat = base[juce::jlimit (0, 5, s.duckRate)];
                    if (s.duckRate >= 4) cyclesPerBeat *= std::pow (2.0, 3.0 * prog); // accelerate x8 over the riser
                    duckPhase += cyclesPerBeat * s.bpm / 60.0 / sr;
                    duckPhase -= std::floor (duckPhase);
                    const double att = 0.03;
                    const double env = duckPhase < att ? duckPhase / att
                                                       : std::pow (1.0 - (duckPhase - att) / (1.0 - att), 2.0);
                    const float g = 1.0f - s.duckDepth * (float) env;
                    a *= g; b *= g;
                }

                const float g = s.riserGain * vel;
                dryL = sendL = a * g;
                dryR = sendR = b * g;
            }
            else if (pos < L + H)
            {
                const int k = pos - L;
                dryL = hl[k] * s.hitGain * vel;
                dryR = hr[k] * s.hitGain * vel;
            }
            else
            {
                playing = false;
            }
            if (playing) ++pos;
        }

        float outA = dryL, outB = dryR;
        if (s.delayOn)
        {
            int ri = w - delaySamples; if (ri < 0) ri += dlSize;
            const float yL = d0[ri], yR = d1[ri];
            d0[w] = sendL + yR * s.delayFb;   // ping-pong
            d1[w] = sendR + yL * s.delayFb;
            outA += yL * s.delayMix;
            outB += yR * s.delayMix;
        }
        else
        {
            d0[w] = d1[w] = 0.0f;
        }
        if (++w >= dlSize) w = 0;

        outL[i] += outA * s.master;
        outR[i] += outB * s.master;
    }
}

//============================== Processor ==============================
RewindProcessor::RewindProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    formats.registerBasicFormats();
}

juce::AudioProcessorValueTreeState::ParameterLayout RewindProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> v;
    auto db = [] (float lo, float hi) { return NormalisableRange<float> (lo, hi, 0.1f); };
    auto hz = NormalisableRange<float> (20.0f, 20000.0f, 1.0f, 0.25f);

    v.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { "lush", 1 }, "Lush", 0.0f, 1.0f, 0.5f));
    v.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "length", 1 }, "Length", lengthNames(), 3));
    v.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { "fade", 1 }, "Fade In", 0.0f, 1.0f, 1.0f));
    v.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { "riserVol", 1 }, "Riser Vol", db (-48, 6), -6.0f));
    v.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { "hitVol", 1 }, "Hit Vol", db (-48, 6), -6.0f));
    v.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { "master", 1 }, "Master", db (-48, 6), 0.0f));

    v.push_back (std::make_unique<AudioParameterBool>   (ParameterID { "noiseOn", 1 }, "Noise On", false));
    v.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { "noiseVol", 1 }, "Noise Vol", db (-48, 0), -18.0f));

    v.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "fType", 1 }, "Filter", StringArray { "Off", "Low-pass", "High-pass", "Band-pass" }, 0));
    v.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { "fStart", 1 }, "Filter Start", hz, 300.0f));
    v.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { "fEnd", 1 }, "Filter End", hz, 18000.0f));
    v.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { "fRes", 1 }, "Resonance", NormalisableRange<float> (0.5f, 8.0f, 0.01f, 0.5f), 0.9f));

    v.push_back (std::make_unique<AudioParameterBool>   (ParameterID { "duckOn", 1 }, "Duck On", false));
    v.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "duckRate", 1 }, "Duck Speed",
                     StringArray { "1/4", "1/8", "1/16", "1/32", "Accel 1/4 > 1/32", "Accel 1/8 > 1/64" }, 1));
    v.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { "duckDepth", 1 }, "Duck Depth", 0.0f, 1.0f, 0.8f));

    v.push_back (std::make_unique<AudioParameterBool>   (ParameterID { "delayOn", 1 }, "Delay On", false));
    v.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "delayTime", 1 }, "Delay Time",
                     StringArray { "1/4", "1/8", "1/8 dotted", "1/16", "1/4 dotted" }, 1));
    v.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { "delayFb", 1 }, "Feedback", 0.0f, 0.9f, 0.4f));
    v.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { "delayMix", 1 }, "Delay Mix", 0.0f, 1.0f, 0.3f));
    return { v.begin(), v.end() };
}

Settings RewindProcessor::readSettings() const
{
    using D = juce::Decibels;
    Settings s;
    s.riserGain = D::decibelsToGain (p ("riserVol"), -47.9f);
    s.hitGain   = D::decibelsToGain (p ("hitVol"), -47.9f);
    s.master    = D::decibelsToGain (p ("master"), -47.9f);
    s.noiseOn   = p ("noiseOn") > 0.5f;
    s.noiseGain = D::decibelsToGain (p ("noiseVol"), -47.9f);
    s.filterType = (int) p ("fType");
    s.fStart = p ("fStart"); s.fEnd = p ("fEnd"); s.fRes = p ("fRes");
    s.duckOn = p ("duckOn") > 0.5f; s.duckRate = (int) p ("duckRate"); s.duckDepth = p ("duckDepth");
    static const float beats[] = { 1.0f, 0.5f, 0.75f, 0.25f, 1.5f };
    s.delayOn = p ("delayOn") > 0.5f;
    s.delayBeats = beats[juce::jlimit (0, 4, (int) p ("delayTime"))];
    s.delayFb = p ("delayFb"); s.delayMix = p ("delayMix");
    s.bpm = juce::jmax (20.0, hostBpm.load());
    return s;
}

bool RewindProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void RewindProcessor::prepareToPlay (double sampleRate, int)
{
    const bool changed = sampleRate != currentSR;
    currentSR = sampleRate;
    {
        const juce::SpinLock::ScopedLockType l (lock);
        engine.prepare (sampleRate);
    }
    if (changed || rendered == nullptr) render();
}

void RewindProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    buffer.clear();
    const int n = buffer.getNumSamples();

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm())
                hostBpm = *b;

    const juce::SpinLock::ScopedTryLockType tl (lock);
    if (! tl.isLocked() || rendered == nullptr || buffer.getNumChannels() < 2) { midi.clear(); return; }

    const auto s = readSettings();
    if (stopFlag.exchange (false)) engine.stop();
    if (previewFlag.exchange (false)) engine.trigger (1.0f);

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);
    int start = 0;
    for (const auto m : midi)
    {
        const auto msg = m.getMessage();
        const int at = juce::jlimit (0, n, m.samplePosition);
        if (msg.isNoteOn())
        {
            engine.process (L + start, R + start, at - start, *rendered, s);
            start = at;
            engine.trigger (msg.getFloatVelocity());
        }
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
        {
            engine.process (L + start, R + start, at - start, *rendered, s);
            start = at;
            engine.stop();
        }
    }
    engine.process (L + start, R + start, n - start, *rendered, s);
    playProgress = engine.progress (*rendered);
    midi.clear();
}

bool RewindProcessor::loadSample (const juce::File& f)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (f));
    if (reader == nullptr || reader->lengthInSamples <= 0) return false;
    const int len = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 60.0));
    juce::AudioBuffer<float> b ((int) juce::jmax (1u, reader->numChannels), len + 16);
    b.clear();
    reader->read (&b, 0, len, 0, true, true);
    source = std::move (b);
    sourceSR = reader->sampleRate;
    sampleFile = f;
    sampleName = f.getFileName();
    render();
    return true;
}

float RewindProcessor::offlineKey() const
{
    return p ("lush") * 1000.0f + p ("length") * 7.0f + p ("fade") * 13.0f + (float) hostBpm.load() * 0.001f;
}

void RewindProcessor::render()
{
    if (source.getNumSamples() == 0) return;
    const double sr = currentSR;
    const double ratio = sourceSR / sr;
    const int n = juce::jmax (1, (int) ((source.getNumSamples() - 16) / ratio));

    juce::AudioBuffer<float> s (2, n);
    for (int ch = 0; ch < 2; ++ch)
    {
        juce::LagrangeInterpolator interp;
        interp.process (ratio, source.getReadPointer (juce::jmin (ch, source.getNumChannels() - 1)), s.getWritePointer (ch), n);
    }

    static const int beatsTable[] = { 1, 2, 4, 8, 16, 32 };
    const int beats = beatsTable[juce::jlimit (0, 5, (int) p ("length"))];
    const double bpm = juce::jmax (20.0, hostBpm.load());
    const int Lr = juce::jlimit (64, (int) (sr * 60.0), (int) (beats * 60.0 / bpm * sr));

    // sample + reverb tail, then reverse -> swell that ends on the attack
    const int total = n + Lr;
    juce::AudioBuffer<float> y (2, total);
    y.clear();
    for (int ch = 0; ch < 2; ++ch) y.copyFrom (ch, 0, s, ch, 0, n);

    const float lush = p ("lush");
    if (lush > 0.001f)
    {
        juce::Reverb rv;
        juce::Reverb::Parameters rp;
        rp.roomSize = 0.5f + 0.49f * lush;
        rp.damping = 0.35f;
        rp.wetLevel = lush;
        rp.dryLevel = 1.0f - 0.6f * lush;
        rp.width = 1.0f;
        rv.setParameters (rp);
        rv.setSampleRate (sr);
        rv.processStereo (y.getWritePointer (0), y.getWritePointer (1), total);
    }
    y.reverse (0, total);

    auto r = std::make_shared<Rendered>();
    r->sr = sr;
    r->riser.setSize (2, Lr);
    for (int ch = 0; ch < 2; ++ch) r->riser.copyFrom (ch, 0, y, ch, total - Lr, Lr);

    const int fadeLen = (int) (p ("fade") * Lr);
    for (int i = 0; i < fadeLen; ++i)
    {
        const float x = (float) i / (float) fadeLen;
        const float g = x * x;
        r->riser.setSample (0, i, r->riser.getSample (0, i) * g);
        r->riser.setSample (1, i, r->riser.getSample (1, i) * g);
    }
    r->hit = std::move (s);

    const float hitPk = r->hit.getMagnitude (0, r->hit.getNumSamples());
    const float rPk = r->riser.getMagnitude (0, Lr);
    if (rPk > 0.0001f && hitPk > 0.0001f) r->riser.applyGain (hitPk / rPk);

    {
        const juce::SpinLock::ScopedLockType l (lock);
        std::swap (rendered, r);
    }
}

juce::File RewindProcessor::exportWav()
{
    auto r = getRendered();
    if (r == nullptr) return {};
    Engine e;
    e.prepare (r->sr);
    e.trigger (1.0f);
    const auto s = readSettings();
    const int total = r->riser.getNumSamples() + r->hit.getNumSamples() + (int) (r->sr * (s.delayOn ? 3.0 : 0.05));
    juce::AudioBuffer<float> out (2, total);
    out.clear();
    e.process (out.getWritePointer (0), out.getWritePointer (1), total, *r, s);

    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Rewind Exports");
    dir.createDirectory();
    auto f = dir.getNonexistentChildFile ("Rewind_" + juce::File (sampleName).getFileNameWithoutExtension(), ".wav");

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream());
    if (os == nullptr) return {};
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (os.get(), r->sr, 2, 24, {}, 0));
    if (writer == nullptr) return {};
    os.release();
    writer->writeFromAudioSampleBuffer (out, 0, total);
    return f;
}

void RewindProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto st = apvts.copyState();
    st.setProperty ("sample", sampleFile.getFullPathName(), nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary (*xml, dest);
}

void RewindProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto st = juce::ValueTree::fromXml (*xml);
        apvts.replaceState (st);
        const auto path = st.getProperty ("sample").toString();
        if (juce::File::isAbsolutePath (path) && juce::File (path).existsAsFile()) loadSample (juce::File (path));
    }
}

juce::AudioProcessorEditor* RewindProcessor::createEditor() { return new RewindEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RewindProcessor(); }
