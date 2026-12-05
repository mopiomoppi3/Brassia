#include "BrassEngine.h"

#include <algorithm>
#include <cmath>

//==============================================================================
namespace
{
    double midiToFreq (int midiNote)
    {
        return 440.0 * std::pow (2.0, (static_cast<double> (midiNote) - 69.0) / 12.0);
    }

    float clamp01 (float v) { return juce::jlimit (0.0f, 1.0f, v); }
}

//==============================================================================
const std::array<BrassEngine::InstrumentTraits, 4>& BrassEngine::traitsTable()
{
    static const std::array<InstrumentTraits, 4> table = {{
        // name          low  high  bellHz  bellQ  bellDb  gain  brightness
        { "Trumpet 1",    58,   98,  1180.0,  0.9,    5.0,  0.85f, 1.00f },
        { "Trumpet 2",    58,   98,  1150.0,  0.9,    5.0,  0.85f, 0.97f },
        { "Trombone 1",   40,   77,   650.0,  0.9,    5.0,  0.95f, 0.78f },
        { "Trombone 2",   36,   72,   600.0,  0.9,    5.0,  0.95f, 0.72f },
    }};
    return table;
}

int BrassEngine::clampToRange (int midiNote, const InstrumentTraits& traits)
{
    int note = midiNote;
    while (note < traits.rangeLow)  note += 12;
    while (note > traits.rangeHigh) note -= 12;
    return note;
}

//==============================================================================
void BrassEngine::Biquad::setPeaking (double sr, double freqHz, double q, double gainDb)
{
    const double a  = std::pow (10.0, gainDb / 40.0);
    const double w  = juce::MathConstants<double>::twoPi * freqHz / sr;
    const double al = std::sin (w) / (2.0 * q);
    const double cs = std::cos (w);

    const double b0n = 1.0 + al * a;
    const double b1n = -2.0 * cs;
    const double b2n = 1.0 - al * a;
    const double a0n = 1.0 + al / a;
    const double a1n = -2.0 * cs;
    const double a2n = 1.0 - al / a;

    b0 = b0n / a0n;
    b1 = b1n / a0n;
    b2 = b2n / a0n;
    a1 = a1n / a0n;
    a2 = a2n / a0n;
    reset();
}

//==============================================================================
void BrassEngine::Player::prepare (double sr, int playerIndex)
{
    sampleRate = sr;
    index = playerIndex;
    forceStop();
}

void BrassEngine::Player::forceStop()
{
    active = false;
    releasing = false;
    currentNote = -1;
    envLevel = 0.0f;
    lpState = 0.0;
    noiseLp = 0.0;
    noiseHp = 0.0;
    bellFilter.reset();
}

void BrassEngine::Player::startNote (int midiNote, float velocity01, int delaySamples,
                                     float detuneCents, const Parameters&)
{
    const auto& traits = traitsTable()[(size_t) index];

    currentNote = midiNote;
    velocityPressure = clamp01 (velocity01);
    detuneRatio = static_cast<float> (std::pow (2.0, detuneCents / 1200.0));
    targetFreq = midiToFreq (midiNote) * detuneRatio;
    currentFreq = targetFreq;
    phase = 0.0;
    vibPhase = 0.0;
    envLevel = 0.0f;
    samplesSinceStart = 0;
    startDelaySamples = juce::jmax (0, delaySamples);
    smoothedPressure = 0.0f;
    releasing = false;
    active = true;

    lpState = 0.0;
    noiseLp = 0.0;
    noiseHp = 0.0;
    bellFilter.setPeaking (sampleRate, traits.bellFreqHz, traits.bellQ, traits.bellGainDb);
}

void BrassEngine::Player::glideTo (int midiNote, float velocity01)
{
    currentNote = midiNote;
    velocityPressure = clamp01 (velocity01);
    targetFreq = midiToFreq (midiNote) * detuneRatio;
    releasing = false;
}

void BrassEngine::Player::startRelease (bool fast)
{
    if (! active || releasing)
        return;

    releasing = true;
    releaseStartLevel = envLevel;
    releaseSamplesDone = 0;
    releaseSamplesTotal = juce::jmax (1, static_cast<int> (sampleRate * (fast ? 0.045 : 0.13)));
}

float BrassEngine::Player::renderSample (const Parameters& params,
                                         float pitchBendRatio,
                                         float modWheel01,
                                         juce::Random& rng)
{
    if (! active)
        return 0.0f;

    if (startDelaySamples > 0)
    {
        --startDelaySamples;
        return 0.0f;
    }

    const auto& traits = traitsTable()[(size_t) index];
    ++samplesSinceStart;
    const double timeSec = static_cast<double> (samplesSinceStart) / sampleRate;

    // ---- Blowing pressure: base breath + note velocity + mod wheel --------
    const float targetPressure = clamp01 (0.10f + 0.45f * params.breath
                                                + 0.45f * velocityPressure
                                                + 0.30f * modWheel01);
    smoothedPressure += 0.004f * (targetPressure - smoothedPressure);
    const float pressure = smoothedPressure;

    // ---- Pitch: legato glide, pitch bend, delayed-onset vibrato ----------
    currentFreq += (targetFreq - currentFreq) * 0.002;

    double vibOnset = 0.0;
    if (timeSec > 0.15)
        vibOnset = juce::jmin (1.0, (timeSec - 0.15) / 0.30);
    vibPhase += static_cast<double> (params.vibRate) / sampleRate;
    if (vibPhase >= 1.0) vibPhase -= 1.0;
    const double vibRatio = std::pow (2.0, std::sin (vibPhase * juce::MathConstants<double>::twoPi)
                                                 * 0.30 * static_cast<double> (params.vibAmount)
                                                 * vibOnset / 12.0);

    const double freq = currentFreq * static_cast<double> (pitchBendRatio) * vibRatio;

    // ---- Envelope ----------------------------------------------------------
    const int attackSamples = juce::jmax (1, static_cast<int> (sampleRate * 0.014));
    if (releasing)
    {
        ++releaseSamplesDone;
        const float p = juce::jlimit (0.0f, 1.0f,
                                      static_cast<float> (releaseSamplesDone)
                                          / static_cast<float> (releaseSamplesTotal));
        envLevel = releaseStartLevel * (1.0f - p) * (1.0f - p);
        if (releaseSamplesDone >= releaseSamplesTotal)
        {
            active = false;
            envLevel = 0.0f;
            return 0.0f;
        }
    }
    else if (samplesSinceStart < attackSamples)
    {
        envLevel = static_cast<float> (samplesSinceStart) / static_cast<float> (attackSamples);
    }
    else if (params.stab)
    {
        // Stab: the note decays away on its own even while held.
        const double decayTime = (timeSec - 0.014) ;
        envLevel = static_cast<float> (std::exp (-decayTime / 0.085));
        if (envLevel < 0.003f)
        {
            active = false;
            envLevel = 0.0f;
            return 0.0f;
        }
    }
    else
    {
        const float sustain = 0.72f + 0.28f * pressure;
        envLevel += (sustain - envLevel) * 0.001f;
    }

    // ---- Lip-reed style excitation ----------------------------------------
    phase += freq / sampleRate;
    if (phase >= 1.0) phase -= 1.0;

    const double saw = 2.0 * phase - 1.0;
    const double lip = std::sin (phase * juce::MathConstants<double>::twoPi);
    double exciter = 0.65 * saw + 0.35 * lip;

    // Nonlinear lip closure: harder blowing drives the waveform harder,
    // which adds upper harmonics (brassiness) without any layer switching.
    const double drive = 1.0 + 2.5 * static_cast<double> (pressure * params.brassiness);
    exciter = std::tanh (drive * exciter) / std::tanh (drive);

    // ---- Bore model: pressure-dependent low-pass + bell resonance --------
    const double openFactor = (0.25 + 0.75 * static_cast<double> (pressure))
                            * (0.40 + 0.60 * static_cast<double> (params.brassiness))
                            * static_cast<double> (traits.brightness);
    double cutoff = freq * (2.0 + 22.0 * openFactor) * (0.35 + 0.65 * static_cast<double> (envLevel));
    cutoff = juce::jlimit (250.0, 14000.0, cutoff);
    const double coeff = 1.0 - std::exp (-juce::MathConstants<double>::twoPi * cutoff / sampleRate);
    lpState += coeff * (exciter - lpState);

    const double bore = bellFilter.process (lpState);

    // ---- Breath noise (band-passed, stronger at the attack) ---------------
    const double white = static_cast<double> (rng.nextFloat()) * 2.0 - 1.0;
    noiseLp += 0.18 * (white - noiseLp);
    noiseHp += 0.012 * (noiseLp - noiseHp);
    const double breathNoise = (noiseLp - noiseHp) * 3.0;
    const float attackBoost = (samplesSinceStart < attackSamples * 3) ? 1.6f : 0.55f;
    const double noiseOut = breathNoise * static_cast<double> (params.noise * pressure * attackBoost);

    const float amp = (0.30f + 0.70f * pressure) * traits.gain;
    return static_cast<float> ((bore * 0.9 + noiseOut * 0.22) * static_cast<double> (envLevel * amp));
}

//==============================================================================
BrassEngine::BrassEngine()
{
    random.setSeedRandomly();
}

void BrassEngine::prepare (double sr, int)
{
    sampleRate = sr;
    for (int i = 0; i < static_cast<int> (players.size()); ++i)
        players[(size_t) i].prepare (sr, i);
    heldNotes.clear();
}

void BrassEngine::setParameters (const Parameters& newParams)
{
    params = newParams;
}

void BrassEngine::setPitchBendSemitones (float semitones)
{
    pitchBendRatio = static_cast<float> (std::pow (2.0, semitones / 12.0f));
}

void BrassEngine::setModWheel (float value01)
{
    modWheel01 = clamp01 (value01);
}

void BrassEngine::noteOn (int midiNote, float velocity01)
{
    if (midiNote < 0 || midiNote > 127)
        return;
    heldNotes[midiNote] = clamp01 (velocity01);
    recomputeAssignments();
}

void BrassEngine::noteOff (int midiNote)
{
    heldNotes.erase (midiNote);
    if (heldNotes.empty())
    {
        for (auto& player : players)
            player.startRelease (params.stab);
    }
    else
    {
        recomputeAssignments();
    }
}

void BrassEngine::allNotesOff()
{
    heldNotes.clear();
    for (auto& player : players)
        player.startRelease (true);
}

void BrassEngine::recomputeAssignments()
{
    // Sort held notes, highest first.
    std::vector<int> notes;
    notes.reserve (heldNotes.size());
    for (const auto& pair : heldNotes)
        notes.push_back (pair.first);
    std::sort (notes.begin(), notes.end(), std::greater<int>());

    std::array<int, 4> targets = { -1, -1, -1, -1 };
    const int n = static_cast<int> (notes.size());

    if (n == 1)
    {
        targets = { notes[0], notes[0], notes[0], notes[0] };
    }
    else if (n == 2)
    {
        targets = { notes[0], notes[0], notes[1], notes[1] };
    }
    else if (n == 3)
    {
        targets = { notes[0], notes[1], notes[2], notes[2] };
    }
    else if (n >= 4)
    {
        targets = { notes[0], notes[1], notes[2], notes[3] };
    }

    const float looseness = 1.0f - clamp01 (params.tightness);

    for (int i = 0; i < 4; ++i)
    {
        auto& player = players[(size_t) i];
        const auto& traits = traitsTable()[(size_t) i];

        if (targets[(size_t) i] < 0)
        {
            player.startRelease (params.stab);
            continue;
        }

        const int assigned = clampToRange (targets[(size_t) i], traits);
        const float vel = heldNotes[targets[(size_t) i]];

        if (! player.active || player.releasing)
        {
            const int delay = static_cast<int> (sampleRate * looseness
                                                * (0.004 * static_cast<double> (i)
                                                   + 0.008 * static_cast<double> (random.nextFloat())));
            const float detuneCents = (random.nextFloat() * 2.0f - 1.0f) * looseness * 12.0f;
            player.startNote (assigned, vel, delay, detuneCents, params);
        }
        else if (player.currentNote != assigned)
        {
            player.glideTo (assigned, vel);
        }
    }
}

void BrassEngine::render (juce::AudioBuffer<float>& buffer, int numSamples)
{
    const int numChannels = buffer.getNumChannels();
    if (numChannels == 0)
        return;

    for (int i = 0; i < numSamples; ++i)
    {
        float sum = 0.0f;
        for (auto& player : players)
            sum += player.renderSample (params, pitchBendRatio, modWheel01, random);

        // Section headroom + gentle saturation glue.
        const float out = std::tanh (1.15f * sum * 0.42f * params.master) / 1.15f;

        for (int ch = 0; ch < numChannels; ++ch)
            buffer.setSample (ch, i, out);
    }
}
