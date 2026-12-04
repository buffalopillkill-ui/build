#include "PluginEditor.h"

static void setupKnob(juce::Slider& s)
{
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 18);
}

ChessSynthAudioProcessorEditor::ChessSynthAudioProcessorEditor(ChessSynthAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setSize(620, 800);

    addAndMakeVisible(newGameButton);
    addAndMakeVisible(undoButton);
    addAndMakeVisible(autoPlayButton);
    for (auto* s : { &volume, &chaos, &decay })
    {
        setupKnob(*s);
        addAndMakeVisible(*s);
    }

    volumeAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "volume", volume);
    chaosAttach  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "chaos", chaos);
    decayAttach  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "decay", decay);

    newGameButton.onClick = [this]
    {
        audioProcessor.game.reset();
        selected = -1; lastFrom = lastTo = -1; targets.clear();
        repaint();
    };
    undoButton.onClick = [this]
    {
        if (audioProcessor.game.undo())
        {
            selected = -1; lastFrom = lastTo = -1; targets.clear();
            repaint();
        }
    };
    autoPlayButton.onClick = [this]
    {
        if (autoPlayButton.getToggleState()) startTimer(280);
        else stopTimer();
    };
}

ChessSynthAudioProcessorEditor::~ChessSynthAudioProcessorEditor()
{
    stopTimer();
}

void ChessSynthAudioProcessorEditor::resized()
{
    boardArea = { 38, 84, cell * 8, cell * 8 };
    newGameButton.setBounds(40, 30, 110, 32);
    undoButton.setBounds(160, 30, 90, 32);
    autoPlayButton.setBounds(270, 30, 240, 32);

    const int y = 700, w = 110, h = 100;
    volume.setBounds(110 - w / 2, y, w, h);
    chaos.setBounds(310 - w / 2, y, w, h);
    decay.setBounds(510 - w / 2, y, w, h);
}

juce::Rectangle<int> ChessSynthAudioProcessorEditor::squareBounds(int sq) const
{
    const int f = sq & 7, r = sq >> 3;
    return { boardArea.getX() + f * cell, boardArea.getY() + (7 - r) * cell, cell, cell };
}

int ChessSynthAudioProcessorEditor::squareAt(juce::Point<int> p) const
{
    if (!boardArea.contains(p)) return -1;
    const int f = (p.x - boardArea.getX()) / cell;
    const int r = 7 - (p.y - boardArea.getY()) / cell;
    return r * 8 + f;
}

void ChessSynthAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff1b1b22));

    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(juce::FontOptions(22.0f, juce::Font::bold)));
    g.drawText("CHESS SYNTH", getWidth() - 220, 30, 180, 32, juce::Justification::centredRight);

    const auto& pos = audioProcessor.game.pos;

    for (int sq = 0; sq < 64; ++sq)
    {
        const auto r = squareBounds(sq);
        const bool light = (((sq & 7) + (sq >> 3)) % 2) == 1;
        g.setColour(light ? juce::Colour(0xfff0d9b5) : juce::Colour(0xffb58863));
        g.fillRect(r);

        if (sq == lastFrom || sq == lastTo)
        {
            g.setColour(juce::Colour(0x55ffe14d));
            g.fillRect(r);
        }
        if (sq == selected)
        {
            g.setColour(juce::Colour(0x8800ccff));
            g.fillRect(r);
        }
    }

    static const juce::juce_wchar glyph[7] = { 0, 0x265F, 0x265E, 0x265D, 0x265C, 0x265B, 0x265A };
    g.setFont(juce::Font(juce::FontOptions("Segoe UI Symbol", (float) cell * 0.78f, juce::Font::plain)));

    for (int sq = 0; sq < 64; ++sq)
    {
        const int piece = pos.b[(size_t) sq];
        if (piece == 0) continue;
        const bool white = piece > 0;
        const auto r = squareBounds(sq);
        const auto txt = juce::String::charToString(glyph[std::abs(piece)]);

        g.setColour(white ? juce::Colours::black : juce::Colour(0xffe8e8e8));
        for (int dx = -1; dx <= 1; ++dx)
            for (int dy = -1; dy <= 1; ++dy)
                if (dx != 0 || dy != 0)
                    g.drawText(txt, r.translated(dx, dy), juce::Justification::centred, false);

        g.setColour(white ? juce::Colour(0xfffafafa) : juce::Colour(0xff101010));
        g.drawText(txt, r, juce::Justification::centred, false);
    }

    for (auto& m : targets)
    {
        const auto r = squareBounds(m.to);
        g.setColour(juce::Colour(0x99205020));
        const float d = m.capture || m.enPassant ? (float) cell * 0.8f : (float) cell * 0.3f;
        g.fillEllipse(r.toFloat().withSizeKeepingCentre(d, d));
    }

    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(juce::FontOptions(18.0f)));
    g.drawText(audioProcessor.game.status(), 38, 640, boardArea.getWidth(), 28, juce::Justification::centred);

    g.setFont(juce::Font(juce::FontOptions(15.0f)));
    g.setColour(juce::Colours::lightgrey);
    g.drawText("Volume", volume.getX(), 680, volume.getWidth(), 20, juce::Justification::centred);
    g.drawText("Chaos",  chaos.getX(),  680, chaos.getWidth(),  20, juce::Justification::centred);
    g.drawText("Decay",  decay.getX(),  680, decay.getWidth(),  20, juce::Justification::centred);
}

void ChessSynthAudioProcessorEditor::doMove(const chess::Move& m)
{
    auto& game = audioProcessor.game;
    const auto played = game.play(m);
    audioProcessor.pushEvent(played);
    lastFrom = m.from;
    lastTo = m.to;
}

void ChessSynthAudioProcessorEditor::mouseDown(const juce::MouseEvent& e)
{
    const int sq = squareAt(e.getPosition());
    if (sq < 0) return;

    auto& game = audioProcessor.game;
    if (game.over()) return;

    if (selected >= 0)
    {
        for (auto& m : targets)
        {
            if (m.to != sq) continue;
            if (m.promo != 0 && m.promo != chess::QUEEN) continue; // auto-queen
            const chess::Move chosen = m;
            targets.clear();
            selected = -1;
            doMove(chosen);
            repaint();
            return;
        }
    }

    const int piece = game.pos.b[(size_t) sq];
    const bool mine = piece != 0 && ((piece > 0) == game.pos.whiteToMove);
    targets.clear();
    selected = -1;
    if (mine)
    {
        selected = sq;
        for (auto& m : game.legalMoves())
            if (m.from == sq) targets.push_back(m);
    }
    repaint();
}

void ChessSynthAudioProcessorEditor::timerCallback()
{
    auto& game = audioProcessor.game;

    if (game.over() || game.plies() > 160)
    {
        if (++pauseTicks > 8)
        {
            pauseTicks = 0;
            game.reset();
            selected = -1; lastFrom = lastTo = -1; targets.clear();
            repaint();
        }
        return;
    }

    auto moves = game.legalMoves();
    if (moves.empty()) return;

    // slightly prefer captures and checks so the random games get dramatic
    std::vector<chess::Move> pool;
    for (auto& m : moves)
    {
        pool.push_back(m);
        if (m.capture || m.enPassant) { pool.push_back(m); pool.push_back(m); }
    }
    chess::Move m = pool[(size_t) uiRng.nextInt((int) pool.size())];
    if (m.promo != 0) m.promo = chess::QUEEN;

    selected = -1;
    targets.clear();
    doMove(m);
    repaint();
}
