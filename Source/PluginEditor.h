#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

class ChessSynthAudioProcessorEditor : public juce::AudioProcessorEditor,
                                       private juce::Timer
{
public:
    explicit ChessSynthAudioProcessorEditor(ChessSynthAudioProcessor&);
    ~ChessSynthAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void doMove(const chess::Move& m);
    int squareAt(juce::Point<int> p) const;
    juce::Rectangle<int> squareBounds(int sq) const;

    ChessSynthAudioProcessor& audioProcessor;

    int selected = -1;
    int lastFrom = -1, lastTo = -1;
    int cell = 68;
    int pauseTicks = 0;
    std::vector<chess::Move> targets;
    juce::Rectangle<int> boardArea;
    juce::Random uiRng;

    juce::TextButton newGameButton { "New Game" };
    juce::TextButton undoButton { "Undo" };
    juce::ToggleButton autoPlayButton { "Auto-play (random moves)" };
    juce::Slider volume, chaos, decay;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> volumeAttach, chaosAttach, decayAttach;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChessSynthAudioProcessorEditor)
};
