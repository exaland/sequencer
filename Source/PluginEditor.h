#pragma once
#include "PluginProcessor.h"

namespace Col
{
    const juce::Colour bg     { 0xff14151a };
    const juce::Colour panel  { 0xff1e2027 };
    const juce::Colour cell   { 0xff2a2d36 };
    const juce::Colour accent { 0xff58e0d0 };
    const juce::Colour accent2{ 0xffb07cff };
    const juce::Colour text   { 0xffb9bec9 };
    const juce::Colour drum[kDrumRows] = { juce::Colour (0xffff8a3d), juce::Colour (0xffff5c8a), juce::Colour (0xffb07cff), juce::Colour (0xffffd84d),
                                           juce::Colour (0xff58e0d0), juce::Colour (0xff7be07b), juce::Colour (0xff5aa8ff), juce::Colour (0xffff5555) };
}

class SeqLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SeqLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
};

class StepGrid : public juce::Component, private juce::Timer
{
public:
    explicit StepGrid (StepSequencerProcessor& p);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    enum Lane { Pitch, Velocity, Gate, OnOff, NumLanes };
    juce::Rectangle<float> laneRect (int lane) const;
    float colWidth() const;
    int colAt (float x) const;
    int laneAt (float y) const;
    void apply (const juce::MouseEvent&);
    float get (const juce::String& id) const { return *apvts.getRawParameterValue (id); }
    void timerCallback() override;

    StepSequencerProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;
    int dragLane = -1, lastShownStep = -2;
    bool dragOn = true;
    static constexpr float labelW = 56.f;
};

class DrumGrid : public juce::Component, private juce::Timer
{
public:
    explicit DrumGrid (StepSequencerProcessor& p);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    float colWidth() const { return (getWidth() - labelW - 8.f) / (float) kMaxSteps; }
    float rowHeight() const { return (getHeight() - headerH) / (float) kDrumRows; }
    float get (const juce::String& id) const { return *apvts.getRawParameterValue (id); }
    void setLevelFromX (int row, float x);
    void paintCell (const juce::MouseEvent&);
    void timerCallback() override { if (isShowing()) repaint(); }

    StepSequencerProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;
    int dragLevelRow = -1, padDown = -1, dragCellValue = -1;
    static constexpr float labelW = 190.f, headerH = 20.f;
};

class StepSequencerEditor : public juce::AudioProcessorEditor
{
public:
    explicit StepSequencerEditor (StepSequencerProcessor&);
    ~StepSequencerEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob { juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
                  juce::Label l; std::unique_ptr<SA> a; };
    struct Combo { juce::ComboBox c; juce::Label l; std::unique_ptr<CA> a; };

    void addKnob (Knob&, const juce::String& name, const juce::String& id);
    void addCombo (Combo&, const juce::String& name, const juce::String& id);
    void applyPattern (int index);
    void randomizeDrums();
    void updateMode();

    SeqLookAndFeel laf;
    StepSequencerProcessor& proc;
    Combo rate, dir;
    Knob length, swing, root, cutoff, vol;
    juce::ToggleButton freeRun { "FREE RUN" }, synthOn { "SYNTH" };
    juce::TextButton melodicTab { "MELODIC" }, drumTab { "DRUMS" };
    juce::ComboBox patternBox;
    juce::Label patternLabel;
    std::unique_ptr<BA> freeA, synthA;
    juce::ParameterAttachment modeAttach;
    bool drumMode = true;
    StepGrid grid;
    DrumGrid drumGrid;
};
