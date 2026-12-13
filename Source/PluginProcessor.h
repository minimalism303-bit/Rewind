#pragma once
#include <JuceHeader.h>

struct Rendered
{
    juce::AudioBuffer<float> riser, hit;
    double sr = 44100.0;
};

struct Settings
{
    float riserGain = 1, hitGain = 1, master = 1;
    bool noiseOn = false; float noiseGain = 0;
    int filterType = 0; float fStart = 300, fEnd = 18000, fRes = 0.7f;
    bool duckOn = false; int duckRate = 0; float duckDepth = 0.8f;
    bool delayOn = false; float delayBeats = 0.5f, delayFb = 0.4f, delayMix = 0.3f;
    double bpm = 120.0;
};

class Engine
{
public:
    void prepare (double sampleRate);
    void trigger (float velocity);
    void stop() { playing = false; }
    bool isPlaying() const { return playing; }
    float progress (const Rendered& r) const;
    void process (float* outL, float* outR, int n, const Rendered& r, const Settings& s);

private:
    double sr = 44100.0;
    bool playing = false;
    int pos = 0;
    float vel = 1.0f;
    double duckPhase = 0.0;
    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::AudioBuffer<float> dl;
    int w = 0;
    juce::Random rng;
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
    double getTailLengthSeconds() const override { return 3.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    bool loadSample (const juce::File&);
    void render();
    juce::File exportWav();
    void triggerPreview() { previewFlag = true; }
    void stopPlayback()   { stopFlag = true; }
    std::shared_ptr<Rendered> getRendered() { const juce::SpinLock::ScopedLockType l (lock); return rendered; }
    float offlineKey() const;

    juce::AudioProcessorValueTreeState apvts;
    juce::String sampleName;
    std::atomic<float> playProgress { -1.0f };
    std::atomic<double> hostBpm { 120.0 };

    static juce::StringArray lengthNames() { return { "1 beat", "2 beats", "4 beats", "8 beats", "16 beats", "32 beats" }; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    Settings readSettings() const;
    float p (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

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
