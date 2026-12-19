#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

static constexpr int kMaxSteps = 16;
static constexpr int kDrumRows = 8;

// GM drum map: kick, snare, clap, closed hat, open hat, tom, rim, crash
inline const char* const kDrumNames[kDrumRows] = { "KICK", "SNARE", "CLAP", "C-HAT", "O-HAT", "TOM", "RIM", "CRASH" };
inline constexpr int kDrumNotes[kDrumRows] = { 36, 38, 39, 42, 46, 45, 37, 49 };

// '.' off, 'o' soft, 'x' normal, 'X' accent
struct DrumPattern { const char* name; const char* rows[kDrumRows]; };
inline const DrumPattern kDrumPatterns[] = {
    { "Rock",      { "X.......X.x.....", "....X.......X...", "................", "x.x.x.x.x.x.x.x.", "................", "................", "................", "X..............." } },
    { "House",     { "X...X...X...X...", "................", "....X.......X...", "o.o.o.o.o.o.o.o.", "..X...X...X...X.", "................", "................", "................" } },
    { "Hip-Hop",   { "X..x..x...X.....", "....X.......X...", "................", "x.x.x.x.x.x.x.xx", "..............X.", "................", "...........o....", "................" } },
    { "Trap",      { "X.....x....x....", "........X.......", "........X.......", "XoxoXoxoXoxoXoxo", "......X.......X.", "................", "................", "................" } },
    { "Breakbeat", { "X.x.......x..x..", "....X..o.o..X...", "................", "x.x.x.x.x.x.x.x.", "...........X....", "..............o.", "................", "................" } },
};
inline constexpr int kNumDrumPatterns = (int) (sizeof (kDrumPatterns) / sizeof (kDrumPatterns[0]));
inline int charToLevel (char c) { return c == 'X' ? 3 : c == 'x' ? 2 : c == 'o' ? 1 : 0; }
inline int levelToVelocity (int l) { return l >= 3 ? 127 : l == 2 ? 100 : 55; }

class SeqSound : public juce::SynthesiserSound
{
public:
    bool appliesToNote (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};

// Two detuned band-limited saws -> one-pole lowpass -> ADSR
class SeqVoice : public juce::SynthesiserVoice
{
public:
    explicit SeqVoice (std::atomic<float>* cutoffParam) : cutoff (cutoffParam) {}
    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<SeqSound*> (s) != nullptr; }

    void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int) override
    {
        freq = (float) juce::MidiMessage::getMidiNoteInHertz (midiNote);
        level = velocity;
        phase1 = 0.f; phase2 = 0.37f; lp = 0.f;
        adsr.setSampleRate (getSampleRate());
        adsr.setParameters ({ 0.004f, 0.14f, 0.55f, 0.12f });
        adsr.noteOn();
    }

    void stopNote (float, bool allowTailOff) override
    {
        if (allowTailOff) adsr.noteOff();
        else { adsr.reset(); clearCurrentNote(); }
    }

    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}

    void renderNextBlock (juce::AudioBuffer<float>& out, int start, int num) override
    {
        if (! isVoiceActive()) return;
        const float sr = (float) getSampleRate();
        const float a = 1.f - std::exp (-juce::MathConstants<float>::twoPi * cutoff->load() / sr);
        const float dt1 = freq / sr, dt2 = freq * 1.007f / sr;

        for (int i = 0; i < num; ++i)
        {
            if (! adsr.isActive()) { clearCurrentNote(); break; }
            const float env = adsr.getNextSample();
            const float s = 0.5f * (saw (phase1, dt1) + saw (phase2, dt2));
            lp += a * (s - lp);
            const float o = lp * env * level * 0.5f;
            for (int ch = 0; ch < out.getNumChannels(); ++ch)
                out.addSample (ch, start + i, o);
            phase1 += dt1; if (phase1 >= 1.f) phase1 -= 1.f;
            phase2 += dt2; if (phase2 >= 1.f) phase2 -= 1.f;
        }
    }

private:
    static float blep (float t, float dt)
    {
        if (t < dt)       { t /= dt;           return t + t - t * t - 1.f; }
        if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
        return 0.f;
    }
    static float saw (float p, float dt) { return 2.f * p - 1.f - blep (p, dt); }

    std::atomic<float>* cutoff;
    juce::ADSR adsr;
    float freq = 440.f, level = 1.f, phase1 = 0.f, phase2 = 0.f, lp = 0.f;
};

// Fully synthesised drum kit. The drum type is chosen from the MIDI note number.
class DrumVoice : public juce::SynthesiserVoice
{
public:
    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<SeqSound*> (s) != nullptr; }

    void startNote (int note, float velocity, juce::SynthesiserSound*, int) override
    {
        type = -1;
        for (int r = 0; r < kDrumRows; ++r) if (kDrumNotes[r] == note) type = r;
        level = velocity; t = 0.f; phase = 0.f; lp1 = lp2 = 0.f;
        for (auto& p : mp) p = 0.f;
    }

    void stopNote (float, bool allowTailOff) override
    {
        if (! allowTailOff) clearCurrentNote(); // drums ring out on their own
    }
    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}

    void renderNextBlock (juce::AudioBuffer<float>& out, int start, int num) override
    {
        if (! isVoiceActive()) return;
        if (type < 0) { clearCurrentNote(); return; }
        const float sr = (float) getSampleRate(), dt = 1.f / sr, tp = juce::MathConstants<float>::twoPi;
        static constexpr float len[kDrumRows] = { 0.6f, 0.4f, 0.35f, 0.1f, 0.6f, 0.5f, 0.08f, 1.6f };
        static constexpr float ratios[6] = { 1.f, 1.4471f, 1.6170f, 1.9265f, 2.5028f, 2.6637f };

        for (int i = 0; i < num; ++i)
        {
            if (t > len[type]) { clearCurrentNote(); break; }
            const float n = rnd.nextFloat() * 2.f - 1.f;
            float s = 0.f;
            switch (type)
            {
                case 0: // kick
                    phase += (42.f + 130.f * std::exp (-t * 38.f)) * dt;
                    s = std::sin (tp * phase) * std::exp (-t * 8.f) + 0.35f * n * std::exp (-t * 400.f);
                    break;
                case 1: // snare
                    phase += 190.f * dt;
                    lp1 += 0.55f * (n - lp1);
                    s = 0.55f * std::sin (tp * phase) * std::exp (-t * 30.f) + 0.8f * (n - lp1) * std::exp (-t * 17.f);
                    break;
                case 2: // clap
                {
                    lp1 += 0.35f * (n - lp1); lp2 += 0.12f * (lp1 - lp2);
                    float env = t > 0.033f ? std::exp (-(t - 0.033f) * 22.f) : 0.f;
                    for (float b : { 0.f, 0.011f, 0.022f }) if (t >= b && t < b + 0.011f) env = std::exp (-(t - b) * 120.f);
                    s = 2.2f * (lp1 - lp2) * env;
                    break;
                }
                case 3: case 4: case 7: // hats / crash: square metal + noise, high-passed
                {
                    float m = 0.f;
                    for (int k = 0; k < 6; ++k) { mp[k] += 330.f * ratios[k] * dt; if (mp[k] >= 1.f) mp[k] -= 1.f; m += mp[k] < 0.5f ? 1.f : -1.f; }
                    const float x = 0.12f * m + 0.5f * n;
                    lp1 += 0.45f * (x - lp1);
                    const float hp = x - lp1;
                    const float dec = type == 3 ? 75.f : type == 4 ? 9.f : 2.6f;
                    s = hp * std::exp (-t * dec) * (type == 7 ? 0.8f : 1.f);
                    break;
                }
                case 5: // tom
                    phase += (80.f + 70.f * std::exp (-t * 20.f)) * dt;
                    s = std::sin (tp * phase) * std::exp (-t * 8.f);
                    break;
                case 6: // rim
                    phase += 1700.f * dt;
                    s = std::sin (tp * phase) * std::exp (-t * 110.f) + 0.4f * n * std::exp (-t * 220.f);
                    break;
            }
            s = std::tanh (s * 1.3f) * level * 0.85f;
            for (int ch = 0; ch < out.getNumChannels(); ++ch) out.addSample (ch, start + i, s);
            t += dt;
        }
    }

private:
    juce::Random rnd;
    int type = -1;
    float level = 1.f, t = 0.f, phase = 0.f, lp1 = 0.f, lp2 = 0.f, mp[6] {};
};

class StepSequencerProcessor : public juce::AudioProcessor
{
public:
    StepSequencerProcessor();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Step Sequencer"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<int> currentStep { -1 };
    void triggerPad (int row) { auditionMask.fetch_or (1u << row); }
    std::atomic<unsigned> auditionMask { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    int stepIndexFor (long long k, int length, int dir) const;
    void generate (int numSamples, juce::MidiBuffer& midi);

    juce::Synthesiser synth, drumSynth;
    void flushNotes (juce::MidiBuffer&);
    std::atomic<float>* pMode;
    std::atomic<float>* pDrum[kDrumRows][kMaxSteps];
    std::atomic<float> *pDLev[kDrumRows], *pDMute[kDrumRows];
    double drumOffPpq[kDrumRows] {};
    bool drumOn[kDrumRows] {};
    int lastMode = 0;

    std::atomic<float> *pRate, *pDir, *pLength, *pSwing, *pRoot, *pCutoff, *pVol, *pFree, *pSynth;
    std::atomic<float> *pOn[kMaxSteps], *pPitch[kMaxSteps], *pVel[kMaxSteps], *pGate[kMaxSteps];

    double internalPpq = 0.0, prevEndPpq = -1.0, offPpq = 0.0;
    long long lastK = -1;
    int activeNote = -1;
};
