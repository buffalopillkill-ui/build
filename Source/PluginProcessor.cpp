#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

juce::AudioProcessorValueTreeState::ParameterLayout ChessSynthAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "volume", 1 }, "Volume",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.7f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "chaos", 1 }, "Chaos",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.3f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "decay", 1 }, "Decay",
        juce::NormalisableRange<float>(0.2f, 3.0f, 0.001f), 1.0f));
    return layout;
}

ChessSynthAudioProcessor::ChessSynthAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "STATE", createLayout())
{
    volumeParam = apvts.getRawParameterValue("volume");
    chaosParam  = apvts.getRawParameterValue("chaos");
    decayParam  = apvts.getRawParameterValue("decay");
}

void ChessSynthAudioProcessor::prepareToPlay(double sr, int)
{
    sampleRate = sr;
    reverb.setSampleRate(sr);
    reverb.reset();
    for (auto& v : voices) v.active = false;
    lastGain = volumeParam->load();
}

bool ChessSynthAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void ChessSynthAudioProcessor::pushEvent(const chess::PlayedMove& e)
{
    int s1, n1, s2, n2;
    fifo.prepareToWrite(1, s1, n1, s2, n2);
    if (n1 > 0)
    {
        fifoData[(size_t) s1] = e;
        fifo.finishedWrite(1);
    }
}

ChessSynthAudioProcessor::Voice& ChessSynthAudioProcessor::allocVoice()
{
    for (auto& v : voices)
        if (!v.active) return v;
    Voice* oldest = &voices[0];
    for (auto& v : voices)
        if (v.age > oldest->age) oldest = &v;
    return *oldest;
}

void ChessSynthAudioProcessor::startVoice(int type, double freq, float gain, float pan, float tau,
                                          float drive, float noise, double octavesPerSecond)
{
    Voice& v = allocVoice();
    v = Voice();
    v.active = true;
    v.type = type;
    v.freq = freq;
    v.env = 1.0f;
    v.gain = gain;
    v.panL = std::cos(pan * juce::MathConstants<float>::halfPi);
    v.panR = std::sin(pan * juce::MathConstants<float>::halfPi);
    v.drive = drive;
    v.noise = noise;
    const double tauSamples = juce::jmax(0.02, (double) tau) * sampleRate;
    v.decayMul = (float) std::exp(-1.0 / tauSamples);
    v.attInc = (float) (1.0 / (0.002 * sampleRate));
    v.freqMul = std::pow(2.0, octavesPerSecond / sampleRate);
}

void ChessSynthAudioProcessor::trigger(const chess::PlayedMove& e)
{
    static const int scale[8] = { 0, 2, 3, 5, 7, 8, 10, 12 }; // natural minor across the files
    const int file = e.to & 7, rank = e.to >> 3;
    int midi = 36 + scale[file] + 12 * (rank / 2);

    static const int   typeOffset[6] = { 12, 12, 12, -12, 0, -12 };
    static const float typeTau[6]    = { 0.35f, 1.0f, 1.2f, 0.6f, 1.8f, 2.5f };
    static const float typeGain[6]   = { 0.35f, 0.30f, 0.30f, 0.35f, 0.20f, 0.40f };

    const int t = juce::jlimit(0, 5, e.piece);
    midi = juce::jmax(24, midi + typeOffset[t]);

    const float chaos = chaosNow;
    const float decay = decayNow;
    const float pan = (float) file / 7.0f;
    auto hz = [](int m) { return 440.0 * std::pow(2.0, (m - 69) / 12.0); };

    // random pitch drift grows with chaos (octaves per second)
    double glide = (rng.nextFloat() * 2.0f - 1.0f) * chaos * 1.5;
    float drive = chaos * 4.0f;

    if (e.capture)
    {
        drive += 4.0f;
        glide -= 0.8; // pitch dive on captures
        startVoice(7, 1000.0, 0.45f, pan, 0.25f * decay, 0.0f, 0.0f, 0.0); // noise burst
    }

    startVoice(t, hz(midi), typeGain[t], pan, typeTau[t] * decay, drive, 0.0f, glide);

    if (e.castle)
        startVoice(3, hz(midi + 7), 0.30f, 1.0f - pan, 0.8f * decay, drive, 0.0f, glide);

    if (e.promo)
    {
        startVoice(4, hz(midi + 12), 0.22f, pan, 2.0f * decay, drive + 1.0f, 0.0f, 0.0);
        startVoice(6, hz(midi), 0.20f, 0.5f, 0.6f * decay, 0.0f, 0.0f, 2.0);
    }

    if (e.check)
        startVoice(6, hz(midi + 12), 0.25f, 0.5f, 0.5f * decay, 0.0f, 0.0f, 2.2); // rising sweep

    if (e.mate)
    {
        static const int chord[7] = { 0, 3, 7, 10, 12, 15, 19 };
        for (int i = 0; i < 7; ++i)
            startVoice(4, hz(36 + chord[i]), 0.18f, (float) i / 6.0f, 3.5f * decay, 5.0f, 0.0f, 0.0);
        startVoice(7, 1000.0, 0.7f, 0.5f, 1.2f * decay, 0.0f, 0.0f, 0.0);
        startVoice(5, hz(24), 0.5f, 0.5f, 4.0f * decay, 3.0f, 0.0f, -0.3);
    }
}

float ChessSynthAudioProcessor::renderVoice(Voice& v)
{
    const double sr = sampleRate;
    float x = 0.0f;
    const double twoPi = juce::MathConstants<double>::twoPi;

    v.freq = juce::jlimit(15.0, 12000.0, v.freq * v.freqMul);

    switch (v.type)
    {
        case 0: // pawn: plucky sine
            x = (float) (std::sin(twoPi * v.p1) + 0.4 * std::sin(4.0 * juce::MathConstants<double>::pi * v.p1));
            v.p1 += v.freq / sr;
            break;
        case 1: // knight: FM bell
        {
            const double mod = std::sin(twoPi * v.p2);
            x = (float) std::sin(twoPi * v.p1 + 5.0 * v.env * mod);
            v.p1 += v.freq / sr;
            v.p2 += v.freq * 3.5 / sr;
            break;
        }
        case 2: // bishop: vibrato triangle
        {
            const double vib = 1.0 + 0.004 * std::sin(twoPi * v.lfo);
            v.lfo += 5.5 / sr;
            x = (float) (4.0 * std::abs(v.p1 - 0.5) - 1.0);
            v.p1 += v.freq * vib / sr;
            break;
        }
        case 3: // rook: low filtered square
        {
            const float sq = v.p1 < 0.5 ? 1.0f : -1.0f;
            v.lp += 0.15f * (sq - v.lp);
            x = v.lp * 1.3f;
            v.p1 += v.freq / sr;
            break;
        }
        case 4: // queen: supersaw
        {
            static const double det[5] = { -0.012, -0.006, 0.0, 0.006, 0.012 };
            float s = 0.0f;
            for (int i = 0; i < 5; ++i)
            {
                s += (float) (2.0 * v.saw[i] - 1.0);
                v.saw[i] += v.freq * (1.0 + det[i]) / sr;
                if (v.saw[i] >= 1.0) v.saw[i] -= 1.0;
            }
            v.lp += 0.35f * (s / 5.0f - v.lp);
            x = v.lp * 1.5f;
            break;
        }
        case 5: // king: sub bass
            x = (float) (std::sin(twoPi * v.p1) + 0.25 * std::sin(2.0 * twoPi * v.p1));
            v.p1 += v.freq * 0.5 / sr;
            break;
        case 6: // sweep
            x = (float) (std::sin(twoPi * v.p1) + 0.3 * std::sin(2.0 * twoPi * v.p1));
            v.p1 += v.freq / sr;
            break;
        default: // noise burst (high-passed)
        {
            const float n = rng.nextFloat() * 2.0f - 1.0f;
            v.lp += 0.2f * (n - v.lp);
            x = n - v.lp;
            break;
        }
    }

    if (v.p1 >= 1.0) v.p1 -= std::floor(v.p1);
    if (v.p2 >= 1.0) v.p2 -= std::floor(v.p2);
    if (v.lfo >= 1.0) v.lfo -= std::floor(v.lfo);

    if (v.drive > 0.0f)
        x = std::tanh(x * (1.0f + v.drive));

    v.att = juce::jmin(1.0f, v.att + v.attInc);
    const float out = x * v.env * v.gain * v.att;

    v.env *= v.decayMul;
    ++v.age;
    if (v.env < 0.0008f) v.active = false;
    return out;
}

void ChessSynthAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    chaosNow = chaosParam->load();
    decayNow = decayParam->load();

    // pick up chess moves from the editor
    const int ready = fifo.getNumReady();
    if (ready > 0)
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead(ready, s1, n1, s2, n2);
        for (int i = 0; i < n1; ++i) trigger(fifoData[(size_t) (s1 + i)]);
        for (int i = 0; i < n2; ++i) trigger(fifoData[(size_t) (s2 + i)]);
        fifo.finishedRead(n1 + n2);
    }

    const int n = buffer.getNumSamples();
    float* L = buffer.getWritePointer(0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : buffer.getWritePointer(0);

    for (int i = 0; i < n; ++i)
    {
        float l = 0.0f, r = 0.0f;
        for (auto& v : voices)
        {
            if (!v.active) continue;
            const float s = renderVoice(v);
            l += s * v.panL;
            r += s * v.panR;
        }
        L[i] = l;
        R[i] = r;
    }

    juce::Reverb::Parameters rp;
    rp.roomSize = 0.5f + 0.4f * chaosNow;
    rp.damping = 0.4f;
    rp.wetLevel = 0.15f + 0.3f * chaosNow;
    rp.dryLevel = 0.85f;
    rp.width = 1.0f;
    rp.freezeMode = 0.0f;
    reverb.setParameters(rp);
    reverb.processStereo(L, R, n);

    const float g = volumeParam->load();
    buffer.applyGainRamp(0, n, lastGain, g);
    lastGain = g;

    for (int i = 0; i < n; ++i)
    {
        L[i] = std::tanh(L[i]);
        R[i] = std::tanh(R[i]);
    }
}

juce::AudioProcessorEditor* ChessSynthAudioProcessor::createEditor()
{
    return new ChessSynthAudioProcessorEditor(*this);
}

void ChessSynthAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary(*xml, destData);
}

void ChessSynthAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType()))
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChessSynthAudioProcessor();
}
