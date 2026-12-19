#include "PluginProcessor.h"
#include "PluginEditor.h"

static const juce::StringArray kRates { "1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T" };
static const double kRateBeats[] = { 1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0 };
static const int kDefaultPitch[kMaxSteps] = { 0, 0, 12, 0, 7, 0, 5, 3, 0, 0, 12, 0, 10, 0, 7, 5 };

juce::AudioProcessorValueTreeState::ParameterLayout StepSequencerProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "rate", 1 }, "Rate", kRates, 2));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "dir", 1 }, "Direction",
                                                   StringArray { "Forward", "Reverse", "Ping-Pong", "Random" }, 0));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "length", 1 }, "Length", 1, kMaxSteps, kMaxSteps));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "swing", 1 }, "Swing", 0.f, 1.f, 0.f));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "root", 1 }, "Root Note", 12, 96, 48));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "cutoff", 1 }, "Cutoff",
                                                  NormalisableRange<float> (80.f, 16000.f, 0.f, 0.3f), 3500.f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "vol", 1 }, "Volume", 0.f, 1.f, 0.6f));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "free", 1 }, "Free Run", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "synth", 1 }, "Built-in Synth", true));

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode", StringArray { "Melodic", "Drums" }, 1));
    for (int r = 0; r < kDrumRows; ++r)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "dlev" + String (r), 1 }, String (kDrumNames[r]) + " Level", 0.f, 1.f, 0.8f));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "dmute" + String (r), 1 }, String (kDrumNames[r]) + " Mute", false));
        for (int s = 0; s < kMaxSteps; ++s)
            l.add (std::make_unique<AudioParameterInt> (ParameterID { "d" + String (r) + "_" + String (s), 1 },
                   String (kDrumNames[r]) + " Step " + String (s + 1), 0, 3, charToLevel (kDrumPatterns[0].rows[r][s])));
    }

    for (int i = 0; i < kMaxSteps; ++i)
    {
        const String n = String (i + 1), s = String (i);
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "on" + s, 1 }, "Step " + n + " On", (i % 4) != 3));
        l.add (std::make_unique<AudioParameterInt> (ParameterID { "pitch" + s, 1 }, "Step " + n + " Pitch", -24, 24, kDefaultPitch[i]));
        l.add (std::make_unique<AudioParameterInt> (ParameterID { "vel" + s, 1 }, "Step " + n + " Velocity", 1, 127, 100));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "gate" + s, 1 }, "Step " + n + " Gate", 0.05f, 1.f, 0.5f));
    }
    return l;
}

StepSequencerProcessor::StepSequencerProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto g = [this] (const juce::String& id) { return apvts.getRawParameterValue (id); };
    pRate = g ("rate"); pDir = g ("dir"); pLength = g ("length"); pSwing = g ("swing"); pRoot = g ("root");
    pCutoff = g ("cutoff"); pVol = g ("vol"); pFree = g ("free"); pSynth = g ("synth");
    for (int i = 0; i < kMaxSteps; ++i)
    {
        auto s = juce::String (i);
        pOn[i] = g ("on" + s); pPitch[i] = g ("pitch" + s); pVel[i] = g ("vel" + s); pGate[i] = g ("gate" + s);
    }
    pMode = g ("mode");
    for (int r = 0; r < kDrumRows; ++r)
    {
        pDLev[r] = g ("dlev" + juce::String (r)); pDMute[r] = g ("dmute" + juce::String (r));
        for (int s = 0; s < kMaxSteps; ++s) pDrum[r][s] = g ("d" + juce::String (r) + "_" + juce::String (s));
    }
    for (int i = 0; i < 8; ++i) synth.addVoice (new SeqVoice (pCutoff));
    synth.addSound (new SeqSound());
    for (int i = 0; i < 16; ++i) drumSynth.addVoice (new DrumVoice());
    drumSynth.addSound (new SeqSound());
}

bool StepSequencerProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void StepSequencerProcessor::prepareToPlay (double sr, int)
{
    synth.setCurrentPlaybackSampleRate (sr);
    drumSynth.setCurrentPlaybackSampleRate (sr);
    internalPpq = 0.0; prevEndPpq = -1.0; lastK = -1; activeNote = -1;
    for (int r = 0; r < kDrumRows; ++r) drumOn[r] = false;
}

int StepSequencerProcessor::stepIndexFor (long long k, int L, int dir) const
{
    if (L <= 1) return 0;
    switch (dir)
    {
        case 1: return L - 1 - (int) (k % L);
        case 2: { const int period = 2 * L - 2; const int p = (int) (k % period); return p < L ? p : period - p; }
        case 3: { auto h = (uint64_t) k * 0x9E3779B97F4A7C15ull; h ^= h >> 29; return (int) ((h >> 11) % (uint64_t) L); }
        default: return (int) (k % L);
    }
}

void StepSequencerProcessor::generate (int n, juce::MidiBuffer& midi)
{
    const double sr = getSampleRate();
    double bpm = 120.0, startPpq = 0.0;
    bool run = false;

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (pos->getIsPlaying())
                if (auto p = pos->getPpqPosition()) { startPpq = *p; run = true; }
        }

    if (! run && pFree->load() > 0.5f)
    {
        startPpq = internalPpq;
        internalPpq += n * bpm / 60.0 / sr;
        run = true;
    }

    if (! run)
    {
        flushNotes (midi);
        lastK = -1; prevEndPpq = -1.0; currentStep = -1;
        return;
    }

    const double stepLen = kRateBeats[juce::jlimit (0, 5, (int) pRate->load())];
    const double bps = bpm / 60.0 / sr;
    const double endPpq = startPpq + n * bps;
    const int length = juce::jlimit (1, kMaxSteps, (int) pLength->load());
    const int dir = (int) pDir->load();
    const double swing = pSwing->load();
    const int root = (int) pRoot->load();
    auto toSample = [&] (double ppq) { return juce::jlimit (0, n - 1, (int) std::lround ((ppq - startPpq) / bps)); };

    // transport jump (loop / relocate)
    if (prevEndPpq >= 0.0 && std::abs (startPpq - prevEndPpq) > 0.05) lastK = -1;
    prevEndPpq = endPpq;
    const bool drums = pMode->load() > 0.5f;
    if (activeNote >= 0 && (offPpq < startPpq - 1e-6 || offPpq > startPpq + 2.0 * stepLen + 1e-6))
    { midi.addEvent (juce::MidiMessage::noteOff (1, activeNote), 0); activeNote = -1; }
    for (int r = 0; r < kDrumRows; ++r)
        if (drumOn[r] && (drumOffPpq[r] < startPpq - 1e-6 || drumOffPpq[r] > startPpq + 2.0 * stepLen + 1e-6))
        { midi.addEvent (juce::MidiMessage::noteOff (10, kDrumNotes[r]), 0); drumOn[r] = false; }

    const long long k0 = juce::jmax (0LL, (long long) std::floor (startPpq / stepLen) - 1);
    const long long k1 = (long long) std::floor (endPpq / stepLen) + 1;
    for (long long k = k0; k <= k1; ++k)
    {
        const double onset = (double) k * stepLen + ((k & 1) ? swing * stepLen * 0.5 : 0.0);
        if (onset < startPpq - 1e-9 || onset >= endPpq || k == lastK) continue;
        lastK = k;

        if (activeNote >= 0 && offPpq <= onset)
        { midi.addEvent (juce::MidiMessage::noteOff (1, activeNote), toSample (offPpq)); activeNote = -1; }

        const int idx = stepIndexFor (k, length, dir);
        currentStep = idx;

        if (drums)
        {
            for (int r = 0; r < kDrumRows; ++r)
            {
                if (drumOn[r] && drumOffPpq[r] <= onset)
                { midi.addEvent (juce::MidiMessage::noteOff (10, kDrumNotes[r]), toSample (drumOffPpq[r])); drumOn[r] = false; }
                const int lv = (int) pDrum[r][idx]->load();
                if (lv <= 0 || pDMute[r]->load() > 0.5f) continue;
                if (drumOn[r]) midi.addEvent (juce::MidiMessage::noteOff (10, kDrumNotes[r]), toSample (onset));
                const int vel = juce::jlimit (1, 127, (int) (levelToVelocity (lv) * (0.25f + 0.75f * pDLev[r]->load())));
                midi.addEvent (juce::MidiMessage::noteOn (10, kDrumNotes[r], (juce::uint8) vel), toSample (onset));
                drumOn[r] = true; drumOffPpq[r] = onset + 0.5 * stepLen;
            }
            continue;
        }

        if (pOn[idx]->load() > 0.5f)
        {
            if (activeNote >= 0) { midi.addEvent (juce::MidiMessage::noteOff (1, activeNote), toSample (onset)); activeNote = -1; }
            activeNote = juce::jlimit (0, 127, root + (int) pPitch[idx]->load());
            midi.addEvent (juce::MidiMessage::noteOn (1, activeNote, (juce::uint8) pVel[idx]->load()), toSample (onset));
            offPpq = onset + pGate[idx]->load() * stepLen;
        }
    }

    if (activeNote >= 0 && offPpq < endPpq)
    { midi.addEvent (juce::MidiMessage::noteOff (1, activeNote), toSample (offPpq)); activeNote = -1; }
    for (int r = 0; r < kDrumRows; ++r)
        if (drumOn[r] && drumOffPpq[r] < endPpq)
        { midi.addEvent (juce::MidiMessage::noteOff (10, kDrumNotes[r]), toSample (drumOffPpq[r])); drumOn[r] = false; }
}

void StepSequencerProcessor::flushNotes (juce::MidiBuffer& midi)
{
    if (activeNote >= 0) { midi.addEvent (juce::MidiMessage::noteOff (1, activeNote), 0); activeNote = -1; }
    for (int r = 0; r < kDrumRows; ++r)
        if (drumOn[r]) { midi.addEvent (juce::MidiMessage::noteOff (10, kDrumNotes[r]), 0); drumOn[r] = false; }
}

void StepSequencerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();

    const int mode = pMode->load() > 0.5f ? 1 : 0;
    if (mode == 0) midi.clear(); // melodic: incoming MIDI ignored. Drums: incoming notes play the kit.

    if (mode != lastMode)
    {
        lastMode = mode;
        juce::MidiBuffer tmp; flushNotes (tmp);
        midi.addEvents (tmp, 0, n, 0);
        synth.allNotesOff (0, false); drumSynth.allNotesOff (0, false);
    }

    generate (n, midi);

    // pad audition clicks from the UI
    if (const unsigned mask = auditionMask.exchange (0))
        for (int r = 0; r < kDrumRows; ++r)
            if (mask & (1u << r))
            {
                midi.addEvent (juce::MidiMessage::noteOn (10, kDrumNotes[r], (juce::uint8) 110), 0);
                midi.addEvent (juce::MidiMessage::noteOff (10, kDrumNotes[r]), n - 1);
            }

    if (pSynth->load() > 0.5f)
    {
        (mode == 1 ? drumSynth : synth).renderNextBlock (buffer, midi, 0, n);
        buffer.applyGain (pVol->load());
    }
    else
    {
        synth.allNotesOff (0, false); drumSynth.allNotesOff (0, false);
    }
}

void StepSequencerProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void StepSequencerProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* StepSequencerProcessor::createEditor() { return new StepSequencerEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StepSequencerProcessor(); }
