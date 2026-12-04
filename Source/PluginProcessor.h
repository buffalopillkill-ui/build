#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "ChessEngine.h"

class ChessSynthAudioProcessor : public juce::AudioProcessor
{
public:
    ChessSynthAudioProcessor();
    ~ChessSynthAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Chess Synth"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Called from the message thread (editor). Audio thread picks events up.
    void pushEvent(const chess::PlayedMove& e);

    juce::AudioProcessorValueTreeState apvts;
    chess::Game game; // only touched from the message thread

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    struct Voice
    {
        bool active = false;
        int type = 0; // 0..5 = piece timbres, 6 = sweep, 7 = noise burst
        double freq = 440.0, p1 = 0.0, p2 = 0.0, lfo = 0.0;
        double saw[5] = { 0, 0.2, 0.4, 0.6, 0.8 };
        float env = 0.f, decayMul = 0.999f, gain = 0.f, panL = 0.7f, panR = 0.7f;
        float drive = 0.f, noise = 0.f, lp = 0.f, attInc = 0.01f, att = 0.f;
        double freqMul = 1.0;
        long age = 0;
    };

    void startVoice(int type, double freq, float gain, float pan, float tau,
                    float drive, float noise, double octavesPerSecond);
    Voice& allocVoice();
    void trigger(const chess::PlayedMove& e);
    float renderVoice(Voice& v);

    static constexpr int numVoices = 40;
    std::array<Voice, numVoices> voices;

    static constexpr int fifoSize = 64;
    juce::AbstractFifo fifo { fifoSize };
    std::array<chess::PlayedMove, fifoSize> fifoData;

    juce::Reverb reverb;
    juce::Random rng;
    double sampleRate = 44100.0;
    float lastGain = 0.7f;
    float chaosNow = 0.3f, decayNow = 1.0f;

    std::atomic<float>* volumeParam = nullptr;
    std::atomic<float>* chaosParam = nullptr;
    std::atomic<float>* decayParam = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChessSynthAudioProcessor)
};
