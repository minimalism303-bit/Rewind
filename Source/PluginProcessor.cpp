#include "PluginProcessor.h"
#include "PluginEditor.h"

//============================== Chain ==============================
void Chain::prepare (double sampleRate)
{
    sr = sampleRate;
    juce::dsp::ProcessSpec spec { sr, (juce::uint32) maxBlock, 2 };
    filter.prepare (spec);
    filter.reset();
    dl.setSize (2, (int) (sr * 4.0) + 1);
    dl.clear();
    w = 0;
    reverb.setSampleRate (sr);
    reverb.reset();
    follower = 0.0f;
    duckPhase = 0.0;
}

void Chain::trigger()
{
    filter.reset();
    duckPhase = 0.0;
    ctr = 0;
}

void Chain::process (const float* inL, const float* inR, const float* prog,
                     float* outL, float* outR, int n, const ChainSettings& s, double bpm, bool rising)
{
    switch (s.filterType)
    {
        case 2:  filter.setType (juce::dsp::StateVariableTPTFilterType::highpass); break;
        case 3:  filter.setType (juce::dsp::StateVariableTPTFilterType::bandpass); break;
        default: filter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);  break;
    }
    filter.setResonance (s.fRes);

    const int dlSize = dl.getNumSamples();
    const int delaySamples = juce::jlimit (1, dlSize - 1, (int) (s.delayBeats * 60.0 / bpm * sr));
    float* d0 = dl.getWritePointer (0);
    float* d1 = dl.getWritePointer (1);
    const double nyq = sr * 0.45;
    const float att = std::exp (-1.0f / (0.003f * (float) sr));
    const float rel = std::exp (-1.0f / (rw::revDuckRelease (s.revDuckSpeed) * (float) sr));

    for (int i = 0; i < n; ++i)
    {
        float a = 0.0f, b = 0.0f;
        const float pr = prog[i];
        if (pr >= 0.0f)
        {
            a = inL[i]; b = inR[i];
            if (s.noiseOn)
            {
                const float e = rising ? pr * pr : (1.0f - pr) * (1.0f - pr);
                a += (rng.nextFloat() * 2.0f - 1.0f) * s.noiseGain * e;
                b += (rng.nextFloat() * 2.0f - 1.0f) * s.noiseGain * e;
            }
            if (s.filterType > 0)
            {
                if ((ctr++ & 31) == 0)
                {
                    const double fc = s.fStart * std::pow ((double) s.fEnd / s.fStart, (double) pr);
                    filter.setCutoffFrequency ((float) juce::jlimit (20.0, nyq, fc));
                }
                a = filter.processSample (0, a);
                b = filter.processSample (1, b);
            }
            if (s.duckOn)
            {
                duckPhase += rw::duckCyclesPerBeat (s.duckRate, pr) * bpm / 60.0 / sr;
                duckPhase -= std::floor (duckPhase);
                const float g = rw::duckGain (duckPhase, s.duckDepth);
                a *= g; b *= g;
            }
            a *= s.vol; b *= s.vol;
        }

        float oa = a, ob = b;
        if (s.delayOn)
        {
            int ri = w - delaySamples; if (ri < 0) ri += dlSize;
            const float yL = d0[ri], yR = d1[ri];
            d0[w] = a + yR * s.delayFb;   // ping-pong
            d1[w] = b + yL * s.delayFb;
            oa += yL * s.delayMix;
            ob += yR * s.delayMix;
        }
        else
        {
            d0[w] = d1[w] = 0.0f;
        }
        if (++w >= dlSize) w = 0;

        // reverb duck: follows the dry signal, only pushes the reverb down
        const float lvl = juce::jmax (std::abs (a), std::abs (b));
        follower = lvl > follower ? att * follower + (1.0f - att) * lvl
                                  : rel * follower + (1.0f - rel) * lvl;
        gDuck[i] = 1.0f - s.revDuck * juce::jlimit (0.0f, 1.0f, follower * 3.0f);

        dryL[i] = oa; dryR[i] = ob;
        revL[i] = oa; revR[i] = ob;
    }

    if (s.revOn)
    {
        juce::Reverb::Parameters rp;
        rp.roomSize = s.revSize;
        rp.damping = s.revDamp;
        rp.width = s.revWidth;
        rp.wetLevel = 0.35f;
        rp.dryLevel = 0.0f;
        rp.freezeMode = 0.0f;
        reverb.setParameters (rp);
        reverb.processStereo (revL, revR, n);
        for (int i = 0; i < n; ++i)
        {
            outL[i] += dryL[i] + revL[i] * s.revMix * gDuck[i];
            outR[i] += dryR[i] + revR[i] * s.revMix * gDuck[i];
        }
    }
    else
    {
        for (int i = 0; i < n; ++i) { outL[i] += dryL[i]; outR[i] += dryR[i]; }
    }
}

//============================== Engine ==============================
void Engine::prepare (double sampleRate)
{
    sr = sampleRate;
    riserChain.prepare (sr);
    hitChain.prepare (sr);
    playing = false;
}

void Engine::trigger (float velocity)
{
    playing = true; pos = 0; vel = velocity;
    riserChain.trigger();
    hitChain.trigger();
}

float Engine::progress (const Rendered& r) const
{
    if (! playing) return -1.0f;
    const int L = r.riser.getNumSamples(), H = r.hit.getNumSamples();
    if (pos < L) return L > 0 ? (float) pos / (float) L : 1.0f;
    return 1.0f + (H > 0 ? (float) (pos - L) / (float) H : 0.0f);
}

void Engine::process (float* outL, float* outR, int n, const Rendered& r, const Settings& s, int mask)
{
    const int L = r.riser.getNumSamples(), H = r.hit.getNumSamples();
    int done = 0;
    while (done < n)
    {
        const int m = juce::jmin (Chain::maxBlock, n - done);
        for (int i = 0; i < m; ++i)
        {
            rL[i] = rR[i] = hL[i] = hR[i] = 0.0f;
            pR[i] = pH[i] = -1.0f;
            oL[i] = oR[i] = 0.0f;
            if (playing)
            {
                if (pos < L)
                {
                    rL[i] = r.riser.getSample (0, pos) * vel;
                    rR[i] = r.riser.getSample (1, pos) * vel;
                    pR[i] = (float) pos / (float) L;
                }
                else if (pos < L + H)
                {
                    const int k = pos - L;
                    hL[i] = r.hit.getSample (0, k) * vel;
                    hR[i] = r.hit.getSample (1, k) * vel;
                    pH[i] = (float) k / (float) H;
                }
                if (++pos >= L + H) playing = false;
            }
        }
        if (mask & 1) riserChain.process (rL, rR, pR, oL, oR, m, s.riser, s.bpm, true);
        if (mask & 2) hitChain.process (hL, hR, pH, oL, oR, m, s.hit, s.bpm, false);
        for (int i = 0; i < m; ++i)
        {
            outL[done + i] += oL[i] * s.master;
            outR[done + i] += oR[i] * s.master;
        }
        done += m;
    }
}

//============================== Processor ==============================
RewindProcessor::RewindProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    formats.registerBasicFormats();
}

static void addChainParams (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& v,
                            const juce::String& pre, const juce::String& nm, bool isRiser)
{
    using namespace juce;
    auto db = [] (float lo, float hi) { return NormalisableRange<float> (lo, hi, 0.1f); };
    auto hz = NormalisableRange<float> (20.0f, 20000.0f, 1.0f, 0.25f);
    auto add = [&] (std::unique_ptr<RangedAudioParameter> p) { v.push_back (std::move (p)); };

    add (std::make_unique<AudioParameterFloat>  (ParameterID { pre + "vol", 1 }, nm + " Vol", db (-48, 6), -6.0f));
    add (std::make_unique<AudioParameterBool>   (ParameterID { pre + "noiseOn", 1 }, nm + " Noise On", false));
    add (std::make_unique<AudioParameterFloat>  (ParameterID { pre + "noiseVol", 1 }, nm + " Noise Vol", db (-48, 0), -18.0f));
    add (std::make_unique<AudioParameterChoice> (ParameterID { pre + "fType", 1 }, nm + " Filter", StringArray { "Off", "Low-pass", "High-pass", "Band-pass" }, 0));
    add (std::make_unique<AudioParameterFloat>  (ParameterID { pre + "fStart", 1 }, nm + " Filter Start", hz, isRiser ? 300.0f : 18000.0f));
    add (std::make_unique<AudioParameterFloat>  (ParameterID { pre + "fEnd", 1 }, nm + " Filter End", hz, isRiser ? 18000.0f : 800.0f));
    add (std::make_unique<AudioParameterFloat>  (ParameterID { pre + "fRes", 1 }, nm + " Resonance", NormalisableRange<float> (0.5f, 8.0f, 0.01f, 0.5f), 0.9f));
    add (std::make_unique<AudioParameterBool>   (ParameterID { pre + "duckOn", 1 }, nm + " Duck On", false));
    add (std::make_unique<AudioParameterChoice> (ParameterID { pre + "duckRate", 1 }, nm + " Duck Speed",
             StringArray { "1/4", "1/8", "1/16", "1/32", "Accel 1/4>1/32", "Accel 1/8>1/64" }, 1));
    add (std::make_unique<AudioParameterFloat>  (ParameterID { pre + "duckDepth", 1 }, nm + " Duck Depth", 0.0f, 1.0f, 0.8f));
    add (std::make_unique<AudioParameterBool>   (ParameterID { pre + "delayOn", 1 }, nm + " Delay On", false));
    add (std::make_unique<AudioParameterChoice> (ParameterID { pre + "delayTime", 1 }, nm + " Delay Time",
             StringArray { "1/4", "1/8", "1/8 dotted", "1/16", "1/4 dotted", "1/4 triplet", "1/8 triplet" }, 1));
    add (std::make_unique<AudioParameterFloat>  (ParameterID { pre + "delayFb", 1 }, nm + " Feedback", 0.0f, 0.9f, 0.4f));
    add (std::make_unique<AudioParameterFloat>  (ParameterID { pre + "delayMix", 1 }, nm + " Delay Mix", 0.0f, 1.0f, 0.3f));
    add (std::make_unique<AudioParameterBool>   (ParameterID { pre + "revOn", 1 }, nm + " Reverb On", false));
    add (std::make_unique<AudioParameterFloat>  (ParameterID { pre + "revSize", 1 }, nm + " Reverb Size", 0.0f, 1.0f, 0.7f));
    add (std::make_unique<AudioParameterFloat>  (ParameterID { pre + "revDamp", 1 }, nm + " Reverb Damp", 0.0f, 1.0f, 0.4f));
    add (std::make_unique<AudioParameterFloat>  (ParameterID { pre + "revWidth", 1 }, nm + " Reverb Width", 0.0f, 1.0f, 1.0f));
    add (std::make_unique<AudioParameterFloat>  (ParameterID { pre + "revMix", 1 }, nm + " Reverb Mix", 0.0f, 1.0f, 0.35f));
    add (std::make_unique<AudioParameterFloat>  (ParameterID { pre + "rduck", 1 }, nm + " Reverb Duck", 0.0f, 1.0f, 0.0f));
    add (std::make_unique<AudioParameterChoice> (ParameterID { pre + "rduckSpeed", 1 }, nm + " Reverb Duck Speed",
             StringArray { "Fast", "Med", "Slow", "Long" }, 1));
}

juce::AudioProcessorValueTreeState::ParameterLayout RewindProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> v;
    v.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "length", 1 }, "Length",
                     StringArray { "1 beat", "2 beats", "4 beats", "8 beats", "16 beats", "32 beats" }, 3));
    v.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "stretch", 1 }, "Stretch", StringArray { "Keep pitch", "Tape" }, 0));
    v.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { "lush", 1 }, "Lush", 0.0f, 1.0f, 0.5f));
    v.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { "fade", 1 }, "Fade In", 0.0f, 1.0f, 1.0f));
    v.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { "master", 1 }, "Master", NormalisableRange<float> (-48.0f, 6.0f, 0.1f), 0.0f));
    addChainParams (v, "r_", "Riser", true);
    addChainParams (v, "h_", "Hit", false);
    return { v.begin(), v.end() };
}

ChainSettings RewindProcessor::readChain (const juce::String& pre) const
{
    using D = juce::Decibels;
    static const float beats[] = { 1.0f, 0.5f, 0.75f, 0.25f, 1.5f, 2.0f / 3.0f, 1.0f / 3.0f };
    ChainSettings c;
    c.vol = D::decibelsToGain (p (pre + "vol"), -47.9f);
    c.noiseOn = p (pre + "noiseOn") > 0.5f;
    c.noiseGain = D::decibelsToGain (p (pre + "noiseVol"), -47.9f);
    c.filterType = (int) p (pre + "fType");
    c.fStart = p (pre + "fStart"); c.fEnd = p (pre + "fEnd"); c.fRes = p (pre + "fRes");
    c.duckOn = p (pre + "duckOn") > 0.5f; c.duckRate = (int) p (pre + "duckRate"); c.duckDepth = p (pre + "duckDepth");
    c.delayOn = p (pre + "delayOn") > 0.5f;
    c.delayBeats = beats[juce::jlimit (0, 6, (int) p (pre + "delayTime"))];
    c.delayFb = p (pre + "delayFb"); c.delayMix = p (pre + "delayMix");
    c.revOn = p (pre + "revOn") > 0.5f;
    c.revSize = p (pre + "revSize"); c.revDamp = p (pre + "revDamp"); c.revWidth = p (pre + "revWidth"); c.revMix = p (pre + "revMix");
    c.revDuck = p (pre + "rduck"); c.revDuckSpeed = (int) p (pre + "rduckSpeed");
    return c;
}

Settings RewindProcessor::readSettings() const
{
    Settings s;
    s.riser = readChain ("r_");
    s.hit = readChain ("h_");
    s.master = juce::Decibels::decibelsToGain (p ("master"), -47.9f);
    s.bpm = juce::jmax (20.0, hostBpm.load());
    return s;
}

bool RewindProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void RewindProcessor::prepareToPlay (double sampleRate, int)
{
    const bool changed = std::abs (sampleRate - currentSR) > 0.5;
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
        if (msg.isNoteOn() || msg.isAllNotesOff() || msg.isAllSoundOff())
        {
            engine.process (L + start, R + start, at - start, *rendered, s);
            start = at;
            if (msg.isNoteOn()) engine.trigger (msg.getFloatVelocity());
            else engine.stop();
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
    return p ("lush") * 1000.0f + p ("length") * 7.0f + p ("fade") * 13.0f + p ("stretch") * 101.0f
           + (float) hostBpm.load() * 0.001f;
}

// pitch-preserving overlap-add stretch (smeary on purpose - suits risers)
static void olaStretch (const float* in, int inLen, float* out, int outLen, double sr)
{
    const int G = sr > 60000.0 ? 4096 : 2048;
    const int Ho = G / 4;
    const double Hi = (double) Ho * (double) inLen / (double) outLen;
    std::vector<float> win ((size_t) G), norm ((size_t) outLen, 0.0f);
    for (int j = 0; j < G; ++j) win[(size_t) j] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) j / (float) G);
    std::fill (out, out + outLen, 0.0f);
    for (int k = 0;; ++k)
    {
        const int o = k * Ho - G / 2;
        if (o >= outLen) break;
        const int ip = (int) (k * Hi) - G / 2;
        for (int j = 0; j < G; ++j)
        {
            const int oi = o + j, ii = ip + j;
            if (oi < 0 || oi >= outLen) continue;
            const float x = (ii >= 0 && ii < inLen) ? in[ii] : 0.0f;
            out[oi] += x * win[(size_t) j];
            norm[(size_t) oi] += win[(size_t) j];
        }
    }
    for (int i = 0; i < outLen; ++i)
        if (norm[(size_t) i] > 1.0e-3f) out[i] /= norm[(size_t) i];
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
    const int Lr = juce::jlimit (256, (int) (sr * 60.0), (int) (beats * 60.0 / bpm * sr));

    // 1) sample + reverb tail
    const float lush = p ("lush");
    const int tail = (int) (lush * 2.5 * sr);
    const int m = n + tail;
    juce::AudioBuffer<float> y (2, m);
    y.clear();
    for (int ch = 0; ch < 2; ++ch) y.copyFrom (ch, 0, s, ch, 0, n);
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
        rv.processStereo (y.getWritePointer (0), y.getWritePointer (1), m);
    }

    // 2) reverse -> swell that ends on the attack
    y.reverse (0, m);

    // 3) stretch the whole reversed sound to exactly the riser length
    auto r = std::make_shared<Rendered>();
    r->sr = sr;
    r->riser.setSize (2, Lr);
    const bool tape = (int) p ("stretch") == 1;
    for (int ch = 0; ch < 2; ++ch)
    {
        if (tape)
        {
            std::vector<float> padded ((size_t) m + 16, 0.0f);
            std::copy (y.getReadPointer (ch), y.getReadPointer (ch) + m, padded.begin());
            juce::LagrangeInterpolator interp;
            interp.process ((double) m / (double) Lr, padded.data(), r->riser.getWritePointer (ch), Lr);
        }
        else
        {
            olaStretch (y.getReadPointer (ch), m, r->riser.getWritePointer (ch), Lr, sr);
        }
    }

    // 4) fade in
    const int fadeLen = (int) (p ("fade") * Lr);
    for (int i = 0; i < fadeLen; ++i)
    {
        const float x = (float) i / (float) fadeLen;
        r->riser.setSample (0, i, r->riser.getSample (0, i) * x * x);
        r->riser.setSample (1, i, r->riser.getSample (1, i) * x * x);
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

juce::File RewindProcessor::exportWav (int mask)
{
    auto r = getRendered();
    if (r == nullptr) return {};
    const auto s = readSettings();
    const int L = r->riser.getNumSamples(), H = r->hit.getNumSamples();
    const int tailLen = (int) (r->sr * 5.0);

    Engine e;
    e.prepare (r->sr);
    e.trigger (1.0f);
    const int total = L + H + tailLen;
    juce::AudioBuffer<float> out (2, total);
    out.clear();
    e.process (out.getWritePointer (0), out.getWritePointer (1), total, *r, s, mask);

    int start = mask == 2 ? L : 0;
    int end = total;
    // trim trailing silence
    while (end > start + 1 && std::abs (out.getSample (0, end - 1)) < 1.0e-4f && std::abs (out.getSample (1, end - 1)) < 1.0e-4f) --end;
    if (mask == 1) end = juce::jmax (end, L);
    const int len = juce::jmax (1, end - start);

    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Rewind Exports");
    dir.createDirectory();
    const juce::String tag = mask == 1 ? "_Riser" : mask == 2 ? "_Hit" : "_Full";
    auto f = dir.getNonexistentChildFile ("Rewind_" + juce::File (sampleName).getFileNameWithoutExtension() + tag, ".wav");

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream());
    if (os == nullptr) return {};
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (os.get(), r->sr, 2, 24, {}, 0));
    if (writer == nullptr) return {};
    os.release();
    writer->writeFromAudioSampleBuffer (out, start, len);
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
