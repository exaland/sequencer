#include "PluginEditor.h"

static void setParam (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, float v)
{
    if (auto* p = apvts.getParameter (id))
    {
        const float n = p->convertTo0to1 (v);
        if (std::abs (n - p->getValue()) < 1e-5f) return;
        p->beginChangeGesture(); p->setValueNotifyingHost (n); p->endChangeGesture();
    }
}

// --------------------------------------------------------- LookAndFeel
SeqLookAndFeel::SeqLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, Col::cell);
    setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::textColourId, juce::Colours::white);
    setColour (juce::ComboBox::arrowColourId, Col::accent);
    setColour (juce::PopupMenu::backgroundColourId, Col::panel);
    setColour (juce::PopupMenu::textColourId, Col::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Col::accent.withAlpha (0.3f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TextButton::textColourOffId, Col::text);
    setColour (juce::TextButton::textColourOnId, Col::bg);
}

void SeqLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (8.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float ang = a0 + pos * (a1 - a0);
    const auto col = s.findColour (juce::Slider::rotarySliderFillColourId);

    g.setColour (Col::cell.darker (0.3f));
    g.fillEllipse (c.x - r + 5, c.y - r + 5, 2 * r - 10, 2 * r - 10);

    juce::Path track, val;
    track.addCentredArc (c.x, c.y, r, r, 0.f, a0, a1, true);
    val.addCentredArc (c.x, c.y, r, r, 0.f, a0, ang, true);
    g.setColour (Col::cell);
    g.strokePath (track, juce::PathStrokeType (4.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col.withAlpha (0.25f));
    g.strokePath (val, juce::PathStrokeType (8.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col);
    g.strokePath (val, juce::PathStrokeType (4.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float rr = r - 11.f;
    g.setColour (juce::Colours::white);
    g.fillEllipse (c.x + rr * std::sin (ang) - 2.5f, c.y - rr * std::cos (ang) - 2.5f, 5.f, 5.f);
}

void SeqLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hl, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.f);
    const bool on = b.getToggleState();
    g.setColour (on ? Col::accent.withAlpha (hl ? 1.f : 0.9f) : Col::cell.brighter (hl ? 0.1f : 0.f));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (on ? Col::bg : Col::text);
    g.setFont (juce::FontOptions (11.f, juce::Font::bold));
    g.drawText (b.getButtonText(), r, juce::Justification::centred);
}

void SeqLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hl, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.f);
    const bool on = b.getToggleState();
    if (on)
    {
        g.setColour (Col::accent.withAlpha (0.25f)); g.fillRoundedRectangle (r.expanded (2.f), 9.f);
        g.setColour (Col::accent);
    }
    else g.setColour (Col::cell.brighter (down ? 0.2f : hl ? 0.08f : 0.f));
    g.fillRoundedRectangle (r, 7.f);
}

// ---------------------------------------------------------------- StepGrid
StepGrid::StepGrid (StepSequencerProcessor& p) : proc (p), apvts (p.apvts) { startTimerHz (30); }

void StepGrid::timerCallback()
{
    const int s = proc.currentStep.load();
    if (s != lastShownStep) { lastShownStep = s; repaint(); }
}

float StepGrid::colWidth() const { return (getWidth() - labelW) / (float) kMaxSteps; }

juce::Rectangle<float> StepGrid::laneRect (int lane) const
{
    const float fr[] = { 0.40f, 0.22f, 0.16f, 0.12f };
    const float gap = 8.f, totalH = (float) getHeight() - gap * (NumLanes - 1);
    float y = 0.f;
    for (int i = 0; i < lane; ++i) y += fr[i] * totalH / 0.9f + gap;
    return { labelW, y, getWidth() - labelW, fr[lane] * totalH / 0.9f };
}

int StepGrid::colAt (float x) const { return juce::jlimit (0, kMaxSteps - 1, (int) ((x - labelW) / colWidth())); }

int StepGrid::laneAt (float y) const
{
    for (int i = 0; i < NumLanes; ++i)
        if (y <= laneRect (i).getBottom() + 4.f) return i;
    return NumLanes - 1;
}

void StepGrid::paint (juce::Graphics& g)
{
    const float cw = colWidth();
    const int length = (int) get ("length"), cur = proc.currentStep.load();
    const char* names[] = { "PITCH", "VELOCITY", "GATE", "ON" };

    for (int lane = 0; lane < NumLanes; ++lane)
    {
        auto r = laneRect (lane);
        g.setColour (Col::panel);
        g.fillRoundedRectangle (r.withLeft (0.f), 8.f);
        g.setColour (Col::text.withAlpha (0.7f));
        g.setFont (juce::FontOptions (11.f, juce::Font::bold));
        g.drawText (names[lane], 0, (int) r.getY(), (int) labelW - 6, (int) r.getHeight(), juce::Justification::centredRight);

        if (lane == Pitch)
        {
            g.setColour (Col::text.withAlpha (0.25f));
            g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight());
        }

        for (int i = 0; i < kMaxSteps; ++i)
        {
            auto c = juce::Rectangle<float> (labelW + i * cw, r.getY(), cw, r.getHeight()).reduced (3.f, 3.f);
            const bool on = get ("on" + juce::String (i)) > 0.5f, inRange = i < length;
            const float alpha = inRange ? (on ? 1.f : 0.35f) : 0.15f;
            const auto colour = (i / 4) % 2 ? Col::accent2 : Col::accent;

            g.setColour (Col::cell.withAlpha (inRange ? 1.f : 0.4f));
            g.fillRoundedRectangle (c, 4.f);
            g.setGradientFill (juce::ColourGradient (colour.withAlpha (alpha), 0, c.getY(), colour.darker (0.7f).withAlpha (alpha), 0, c.getBottom(), false));

            if (lane == Pitch)
            {
                const float v = get ("pitch" + juce::String (i)), t = (v + 24.f) / 48.f;
                const float yv = c.getBottom() - t * c.getHeight(), y0 = c.getCentreY();
                g.fillRoundedRectangle (c.getX(), juce::jmin (yv, y0), c.getWidth(), juce::jmax (3.f, std::abs (yv - y0)), 3.f);
                g.setColour (juce::Colours::white.withAlpha (alpha));
                g.setFont (11.f);
                g.drawText (juce::String ((int) v), c.toNearestInt().withHeight (14), juce::Justification::centred);
            }
            else if (lane == Velocity || lane == Gate)
            {
                const float t = lane == Velocity ? get ("vel" + juce::String (i)) / 127.f
                                                 : (get ("gate" + juce::String (i)) - 0.05f) / 0.95f;
                g.fillRoundedRectangle (c.getX(), c.getBottom() - t * c.getHeight(), c.getWidth(), t * c.getHeight(), 3.f);
            }
            else
                g.fillRoundedRectangle (c.reduced (0.f, c.getHeight() * (on ? 0.f : 0.38f)), 4.f);

            if (i == cur)
            {
                g.setColour (juce::Colours::white.withAlpha (0.85f));
                g.drawRoundedRectangle (c, 4.f, 1.5f);
            }
        }
    }
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    dragLane = laneAt (e.position.y);
    if (dragLane == OnOff) dragOn = get ("on" + juce::String (colAt (e.position.x))) < 0.5f;
    apply (e);
}

void StepGrid::mouseDrag (const juce::MouseEvent& e) { apply (e); }

void StepGrid::apply (const juce::MouseEvent& e)
{
    if (dragLane < 0) return;
    const auto s = juce::String (colAt (e.position.x));
    const auto r = laneRect (dragLane);
    const float t = 1.f - juce::jlimit (0.f, 1.f, (e.position.y - r.getY()) / r.getHeight());

    switch (dragLane)
    {
        case Pitch:    setParam (apvts, "pitch" + s, std::round (-24.f + t * 48.f)); break;
        case Velocity: setParam (apvts, "vel" + s, std::round (1.f + t * 126.f)); break;
        case Gate:     setParam (apvts, "gate" + s, 0.05f + t * 0.95f); break;
        case OnOff:    setParam (apvts, "on" + s, dragOn ? 1.f : 0.f); break;
    }
    repaint();
}

// ---------------------------------------------------------------- DrumGrid
DrumGrid::DrumGrid (StepSequencerProcessor& p) : proc (p), apvts (p.apvts) { startTimerHz (30); }

void DrumGrid::paint (juce::Graphics& g)
{
    const float cw = colWidth(), rh = rowHeight();
    const int length = (int) get ("length"), cur = proc.currentStep.load();

    g.setColour (Col::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.f);

    // step numbers
    g.setFont (juce::FontOptions (11.f, juce::Font::bold));
    for (int s = 0; s < kMaxSteps; ++s)
    {
        g.setColour (s == cur ? Col::accent : Col::text.withAlpha (s % 4 == 0 ? 0.8f : 0.35f));
        g.drawText (juce::String (s + 1), (int) (labelW + s * cw), 2, (int) cw, (int) headerH - 2, juce::Justification::centred);
    }

    for (int r = 0; r < kDrumRows; ++r)
    {
        const float y = headerH + r * rh;
        const auto col = Col::drum[r];
        const bool muted = get ("dmute" + juce::String (r)) > 0.5f;

        // mute button
        auto m = juce::Rectangle<float> (10.f, y + (rh - 24.f) * 0.5f, 24.f, 24.f);
        g.setColour (muted ? juce::Colour (0xffe0475b) : Col::cell);
        g.fillRoundedRectangle (m, 6.f);
        g.setColour (muted ? juce::Colours::white : Col::text.withAlpha (0.6f));
        g.drawText ("M", m, juce::Justification::centred);

        // pad
        auto pad = juce::Rectangle<float> (42.f, y + 4.f, 86.f, rh - 8.f);
        const bool down = padDown == r;
        if (down) { g.setColour (col.withAlpha (0.35f)); g.fillRoundedRectangle (pad.expanded (3.f), 9.f); }
        g.setGradientFill (juce::ColourGradient (col.withAlpha (muted ? 0.3f : 1.f), 0, pad.getY(),
                                                 col.darker (0.5f).withAlpha (muted ? 0.3f : 1.f), 0, pad.getBottom(), false));
        g.fillRoundedRectangle (down ? pad.reduced (1.5f) : pad, 8.f);
        g.setColour (Col::bg);
        g.setFont (juce::FontOptions (13.f, juce::Font::bold));
        g.drawText (kDrumNames[r], pad, juce::Justification::centred);

        // level
        auto lv = juce::Rectangle<float> (138.f, y + rh * 0.5f - 3.f, 44.f, 6.f);
        g.setColour (Col::cell); g.fillRoundedRectangle (lv, 3.f);
        g.setColour (col.withAlpha (muted ? 0.3f : 1.f));
        g.fillRoundedRectangle (lv.withWidth (lv.getWidth() * get ("dlev" + juce::String (r))), 3.f);

        // cells
        for (int s = 0; s < kMaxSteps; ++s)
        {
            auto c = juce::Rectangle<float> (labelW + s * cw, y, cw, rh).reduced (2.5f);
            const int v = (int) get ("d" + juce::String (r) + "_" + juce::String (s));
            const bool inRange = s < length;
            g.setColour (((s / 4) % 2 ? Col::cell.brighter (0.1f) : Col::cell).withAlpha (inRange ? 1.f : 0.4f));
            g.fillRoundedRectangle (c, 5.f);
            if (v > 0)
            {
                const float a = (v == 1 ? 0.45f : v == 2 ? 0.8f : 1.f) * (muted ? 0.3f : 1.f) * (inRange ? 1.f : 0.3f);
                if (v == 3 && ! muted) { g.setColour (col.withAlpha (0.28f)); g.fillRoundedRectangle (c.expanded (2.f), 7.f); }
                g.setGradientFill (juce::ColourGradient (col.brighter (0.2f).withAlpha (a), 0, c.getY(), col.darker (0.4f).withAlpha (a), 0, c.getBottom(), false));
                g.fillRoundedRectangle (c, 5.f);
                if (v == 3) { g.setColour (juce::Colours::white.withAlpha (0.35f * a)); g.fillRoundedRectangle (c.reduced (4.f, 0.f).withHeight (2.f).translated (0.f, 3.f), 1.f); }
            }
        }
    }

    if (cur >= 0)
    {
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillRoundedRectangle (labelW + cur * cw, headerH, cw, getHeight() - headerH - 2.f, 5.f);
        g.setColour (Col::accent.withAlpha (0.9f));
        g.fillRoundedRectangle (labelW + cur * cw + 4.f, headerH - 3.f, cw - 8.f, 2.f, 1.f);
    }
}

void DrumGrid::setLevelFromX (int row, float x)
{
    setParam (apvts, "dlev" + juce::String (row), juce::jlimit (0.f, 1.f, (x - 138.f) / 44.f));
}

void DrumGrid::mouseDown (const juce::MouseEvent& e)
{
    dragLevelRow = dragCellValue = -1;
    if (e.position.y < headerH) return;
    const int row = juce::jlimit (0, kDrumRows - 1, (int) ((e.position.y - headerH) / rowHeight()));

    if (e.position.x < labelW)
    {
        if (e.position.x < 38.f)
        {
            const auto id = "dmute" + juce::String (row);
            setParam (apvts, id, get (id) > 0.5f ? 0.f : 1.f);
        }
        else if (e.position.x < 132.f) { padDown = row; proc.triggerPad (row); }
        else { dragLevelRow = row; setLevelFromX (row, e.position.x); }
        repaint();
        return;
    }

    const int col = juce::jlimit (0, kMaxSteps - 1, (int) ((e.position.x - labelW) / colWidth()));
    const int cur = (int) get ("d" + juce::String (row) + "_" + juce::String (col));
    // click cycles: off -> normal -> accent -> off. Alt = ghost (soft). Right click = erase.
    if (e.mods.isPopupMenu()) dragCellValue = 0;
    else if (e.mods.isAltDown()) dragCellValue = cur == 1 ? 0 : 1;
    else dragCellValue = cur == 0 || cur == 1 ? 2 : cur == 2 ? 3 : 0;
    paintCell (e);
}

void DrumGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (dragLevelRow >= 0) { setLevelFromX (dragLevelRow, e.position.x); repaint(); }
    else if (dragCellValue >= 0) paintCell (e);
}

void DrumGrid::mouseUp (const juce::MouseEvent&) { padDown = -1; dragLevelRow = dragCellValue = -1; repaint(); }

void DrumGrid::paintCell (const juce::MouseEvent& e)
{
    if (e.position.y < headerH || e.position.x < labelW) return;
    const int row = juce::jlimit (0, kDrumRows - 1, (int) ((e.position.y - headerH) / rowHeight()));
    const int col = juce::jlimit (0, kMaxSteps - 1, (int) ((e.position.x - labelW) / colWidth()));
    setParam (apvts, "d" + juce::String (row) + "_" + juce::String (col), (float) dragCellValue);
    repaint();
}

// ------------------------------------------------------------------ Editor
StepSequencerEditor::StepSequencerEditor (StepSequencerProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      modeAttach (*p.apvts.getParameter ("mode"), [this] (float v) { drumMode = v > 0.5f; updateMode(); }),
      grid (p), drumGrid (p)
{
    setLookAndFeel (&laf);

    addCombo (rate, "RATE", "rate");
    addCombo (dir, "DIRECTION", "dir");
    addKnob (length, "LENGTH", "length");
    addKnob (swing, "SWING", "swing");
    addKnob (root, "ROOT", "root");
    addKnob (cutoff, "CUTOFF", "cutoff");
    addKnob (vol, "VOLUME", "vol");
    swing.s.setColour (juce::Slider::rotarySliderFillColourId, Col::accent2);
    cutoff.s.setColour (juce::Slider::rotarySliderFillColourId, Col::accent2);

    root.s.textFromValueFunction = [] (double v) { return juce::MidiMessage::getMidiNoteName ((int) v, true, true, 3); };
    root.s.updateText();
    cutoff.s.setTextValueSuffix (" Hz");
    swing.s.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + "%"; };
    swing.s.updateText();

    addAndMakeVisible (freeRun); addAndMakeVisible (synthOn);
    freeA = std::make_unique<BA> (proc.apvts, "free", freeRun);
    synthA = std::make_unique<BA> (proc.apvts, "synth", synthOn);

    for (auto* b : { &melodicTab, &drumTab }) { addAndMakeVisible (*b); b->setClickingTogglesState (false); }
    melodicTab.onClick = [this] { modeAttach.setValueAsCompleteGesture (0.f); };
    drumTab.onClick = [this] { modeAttach.setValueAsCompleteGesture (1.f); };

    patternLabel.setText ("PATTERN", juce::dontSendNotification);
    patternLabel.setColour (juce::Label::textColourId, Col::text.withAlpha (0.7f));
    patternLabel.setFont (juce::FontOptions (11.f, juce::Font::bold));
    patternBox.setTextWhenNothingSelected ("Load a pattern...");
    for (int i = 0; i < kNumDrumPatterns; ++i) patternBox.addItem (kDrumPatterns[i].name, i + 1);
    patternBox.addSeparator();
    patternBox.addItem ("Randomize", 100);
    patternBox.addItem ("Clear", 101);
    patternBox.onChange = [this]
    {
        const int id = patternBox.getSelectedId();
        if (id == 100) randomizeDrums();
        else if (id == 101) applyPattern (-1);
        else if (id > 0) applyPattern (id - 1);
        patternBox.setSelectedId (0, juce::dontSendNotification);
    };
    addAndMakeVisible (patternBox); addAndMakeVisible (patternLabel);

    addAndMakeVisible (grid); addAndMakeVisible (drumGrid);
    modeAttach.sendInitialUpdate();
    setSize (1020, 640);
}

void StepSequencerEditor::applyPattern (int index)
{
    for (int r = 0; r < kDrumRows; ++r)
        for (int s = 0; s < kMaxSteps; ++s)
            setParam (proc.apvts, "d" + juce::String (r) + "_" + juce::String (s),
                      index < 0 ? 0.f : (float) charToLevel (kDrumPatterns[index].rows[r][s]));
    drumGrid.repaint();
}

void StepSequencerEditor::randomizeDrums()
{
    static const float prob[kDrumRows] = { 0.22f, 0.18f, 0.10f, 0.55f, 0.12f, 0.08f, 0.08f, 0.03f };
    auto& rnd = juce::Random::getSystemRandom();
    for (int r = 0; r < kDrumRows; ++r)
        for (int s = 0; s < kMaxSteps; ++s)
        {
            float v = rnd.nextFloat() < prob[r] ? (rnd.nextFloat() < 0.2f ? 3.f : 2.f) : 0.f;
            if (r == 0 && s == 0) v = 3.f;
            if (r == 1 && (s == 4 || s == 12)) v = 3.f;
            setParam (proc.apvts, "d" + juce::String (r) + "_" + juce::String (s), v);
        }
    drumGrid.repaint();
}

void StepSequencerEditor::updateMode()
{
    melodicTab.setToggleState (! drumMode, juce::dontSendNotification);
    drumTab.setToggleState (drumMode, juce::dontSendNotification);
    melodicTab.setColour (juce::TextButton::textColourOffId, drumMode ? Col::text : Col::bg);
    drumTab.setColour (juce::TextButton::textColourOffId, drumMode ? Col::bg : Col::text);
    grid.setVisible (! drumMode);
    drumGrid.setVisible (drumMode);
    root.s.setVisible (! drumMode); root.l.setVisible (! drumMode);
    cutoff.s.setVisible (! drumMode); cutoff.l.setVisible (! drumMode);
    patternBox.setVisible (drumMode); patternLabel.setVisible (drumMode);
    resized();
    repaint();
}

void StepSequencerEditor::addKnob (Knob& k, const juce::String& name, const juce::String& id)
{
    k.s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    k.s.setColour (juce::Slider::rotarySliderFillColourId, Col::accent);
    k.s.setColour (juce::Slider::textBoxTextColourId, Col::text);
    k.s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.l.setText (name, juce::dontSendNotification);
    k.l.setJustificationType (juce::Justification::centred);
    k.l.setColour (juce::Label::textColourId, Col::text.withAlpha (0.7f));
    k.l.setFont (juce::FontOptions (11.f, juce::Font::bold));
    addAndMakeVisible (k.s); addAndMakeVisible (k.l);
    k.a = std::make_unique<SA> (proc.apvts, id, k.s);
}

void StepSequencerEditor::addCombo (Combo& c, const juce::String& name, const juce::String& id)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c.c.addItemList (p->choices, 1);
    c.l.setText (name, juce::dontSendNotification);
    c.l.setColour (juce::Label::textColourId, Col::text.withAlpha (0.7f));
    c.l.setFont (juce::FontOptions (11.f, juce::Font::bold));
    addAndMakeVisible (c.c); addAndMakeVisible (c.l);
    c.a = std::make_unique<CA> (proc.apvts, id, c.c);
}

void StepSequencerEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (Col::bg.brighter (0.08f), 0, 0, Col::bg.darker (0.3f), 0, (float) getHeight(), false));
    g.fillAll();

    g.setColour (Col::panel.darker (0.2f));
    g.fillRect (0, 0, getWidth(), 64);

    g.setColour (Col::accent);
    g.setFont (juce::FontOptions (24.f, juce::Font::bold));
    g.drawText ("STEP", 22, 10, 70, 30, juce::Justification::left);
    g.setColour (juce::Colours::white);
    g.drawText ("SEQ", 76, 10, 60, 30, juce::Justification::left);
    g.setColour (Col::text.withAlpha (0.5f));
    g.setFont (11.f);
    g.drawText (drumMode ? "DRUM MACHINE" : "MELODIC SEQUENCER", 22, 38, 200, 16, juce::Justification::left);

    g.setColour (Col::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat().withTrimmedTop (74.f).withHeight (116.f).reduced (14.f, 0.f), 10.f);

    if (drumMode)
    {
        g.setColour (Col::text.withAlpha (0.55f));
        g.setFont (11.f);
        g.drawText ("Click: on > accent > off   |   Drag: paint   |   Alt+click: ghost note   |   Right-click: erase   |   Click a pad to play it   |   M: mute   |   Drag the bar: level",
                    20, getHeight() - 24, getWidth() - 40, 16, juce::Justification::centred);
    }
}

void StepSequencerEditor::resized()
{
    const int cx = getWidth() / 2;
    melodicTab.setBounds (cx - 130, 17, 124, 30);
    drumTab.setBounds (cx + 6, 17, 124, 30);

    auto top = getLocalBounds().withTrimmedTop (74).withHeight (116).reduced (30, 8);

    auto tg = top.removeFromRight (110);
    freeRun.setBounds (tg.removeFromTop (30).translated (0, 22));
    synthOn.setBounds (tg.removeFromTop (30).translated (0, 22));

    auto placeCombo = [&] (Combo& c)
    {
        auto a = top.removeFromLeft (118).reduced (4, 0);
        c.l.setBounds (a.removeFromTop (16).translated (0, 10));
        c.c.setBounds (a.removeFromTop (30).translated (0, 14));
    };
    placeCombo (rate); placeCombo (dir);

    auto place = [&] (Knob& k)
    {
        if (! k.s.isVisible()) return;
        auto a = top.removeFromLeft (92);
        k.l.setBounds (a.removeFromTop (16));
        k.s.setBounds (a);
    };
    place (length); place (swing); place (root); place (cutoff); place (vol);

    if (drumMode)
    {
        auto a = top.removeFromLeft (190).reduced (6, 0);
        patternLabel.setBounds (a.removeFromTop (16).translated (0, 10));
        patternBox.setBounds (a.removeFromTop (30).translated (0, 14));
    }

    auto area = getLocalBounds().withTrimmedTop (200).reduced (16, 0).withTrimmedBottom (drumMode ? 32 : 16);
    grid.setBounds (area);
    drumGrid.setBounds (area);
}
