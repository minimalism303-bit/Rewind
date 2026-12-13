#pragma once
#include <JuceHeader.h>

struct Rendered
{
    juce::AudioBuffer<float> riser, hit;
    double sr = 44100.0;
};

struct ChainSettings
{
    float vol = 1.0f;
    bool noiseOn = false; float noiseGain = 0.0f;
    int filterType = 0; float fStart = 300, fEnd = 18000, fRes = 0.7f;
    bool duckOn = false; int duckRate = 1; float duckDepth = 0.8f;
    bool delayOn = false; float delayBeats = 0.5f, delayFb = 0.4f, delayMix = 0.3f;
    bool revOn = false; float revSize = 0.6f, revDamp = 0.4f, revWidth = 1.0f, revMix = 0.3f;
    float revDuck = 0.0f; int revDuckSpeed = 1;
};

struct Settings
{
    ChainSettings riser, hit;
    float master = 1.0f;
    double bpm = 120.0;
};

// helpers shared by the engine and the waveform display
namespace rw
{
    inline double duckCyclesPerBeat (int rate, float prog)
    {
        static const double base[] = { 1, 2, 4, 8, 1, 2 };
        double c = base[juce::jlimit (0, 5, rate)];
        if (rate >= 4) c *= std::pow (2.0, 3.0 * prog);
        return c;
    }
    inline float duckGain (double phase, float depth)
    {
        const double att = 0.03;
        const double env = phase < att ? phase / att : std::pow (1.0 - (phase - att) / (1.0 - att), 2.0);
        return 1.0f - depth * (float) env;
    }
    inline float revDuckRelease (int speed)
    {
        static const float s[] = { 0.06f, 0.18f, 0.45f, 1.0f };
        return s[juce::jlimit (0, 3, speed)];
    }
}

class Chain
{
public:
    static constexpr int maxBlock = 512;
    void prepare (double sampleRate);
    void trigger();
    // prog[i] < 0 -> no source at that sample (tails still ring out)
    void process (const float* inL, const float* inR, const float* prog,
                  float* outL, float* outR, int n, const ChainSettings& s, double bpm, bool rising);
private:
    double sr = 44100.0;
    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::AudioBuffer<float> dl;
    int w = 0, ctr = 0;
    juce::Random rng;
    double duckPhase = 0.0;
    juce::Reverb reverb;
    float follower = 0.0f;
    float dryL[maxBlock], dryR[maxBlock], revL[maxBlock], revR[maxBlock], gDuck[maxBlock];
};

class Engine
{
public:
    void prepare (double sampleRate);
    void trigger (float velocity);
    void stop() { playing = false; }
    bool isPlaying() const { return playing; }
    float progress (const Rendered& r) const;
    void process (float* outL, float* outR, int n, const Rendered& r, const Settings& s, int mask = 3);
private:
    Chain riserChain, hitChain;
    double sr = 44100.0;
    bool playing = false;
    int pos = 0;
    float vel = 1.0f;
    float rL[Chain::maxBlock], rR[Chain::maxBlock], hL[Chain::maxBlock], hR[Chain::maxBlock],
          pR[Chain::maxBlock], pH[Chain::maxBlock], oL[Chain::maxBlock], oR[Chain::maxBlock];
};

class RewindProcessor : public juce::AudioProcessor
{
public:
    RewindProcessor();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Rewind"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    bool loadSample (const juce::File&);
    void render();
    juce::File exportWav (int mask); // 1 = riser, 2 = hit, 3 = both
    void triggerPreview() { previewFlag = true; }
    void stopPlayback()   { stopFlag = true; }
    std::shared_ptr<Rendered> getRendered() { const juce::SpinLock::ScopedLockType l (lock); return rendered; }
    float offlineKey() const;
    float p (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }

    juce::AudioProcessorValueTreeState apvts;
    juce::String sampleName;
    std::atomic<float> playProgress { -1.0f };
    std::atomic<double> hostBpm { 120.0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    ChainSettings readChain (const juce::String& pre) const;
    Settings readSettings() const;

    juce::AudioFormatManager formats;
    juce::AudioBuffer<float> source;
    double sourceSR = 44100.0, currentSR = 44100.0;
    juce::File sampleFile;

    juce::SpinLock lock;
    std::shared_ptr<Rendered> rendered;
    Engine engine;
    std::atomic<bool> previewFlag { false }, stopFlag { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RewindProcessor)
};
