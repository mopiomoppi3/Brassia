#pragma once

#include <JuceHeader.h>
#include <array>
#include <map>

//==============================================================================
/**
    Physical-modelling brass section engine (no samples).

    Four monophonic "players":
        Player 0 : Trumpet 1
        Player 1 : Trumpet 2
        Player 2 : Trombone 1
        Player 3 : Trombone 2

    Held notes are sorted by pitch and distributed over the players
    (highest notes -> trumpets, lowest notes -> trombones). With fewer
    than four notes the players double at the unison so a single note
    still sounds like a section:

        1 note  : all four players double it (range-adjusted per player)
        2 notes : trumpets double the high note, trombones the low note
        3 notes : Tp1 / Tp2 / Tb1, with Tb2 doubling the lowest note
        4+ notes: one note per player, top four notes are used

    Each voice is a lip-reed style nonlinear excitation (a pressure-driven
    sawtooth-like lip oscillation pushed through a pressure-dependent
    low-pass, which is what makes stronger blowing naturally brighter)
    coupled to a bore/bell resonance model (fixed peaking resonators for
    the bell formant of each instrument) plus band-passed breath noise.
*/
class BrassEngine
{
public:
    struct Parameters
    {
        float breath     = 0.7f;   // base blowing pressure 0..1
        float brassiness = 0.6f;   // how much pressure opens the brightness
        float tightness  = 0.8f;   // 1 = perfectly together, 0 = loose
        float noise      = 0.3f;   // breath noise amount 0..1
        float vibAmount  = 0.25f;  // vibrato depth 0..1
        float vibRate    = 5.5f;   // vibrato rate in Hz
        float master     = 0.8f;   // master gain 0..1.2
        bool  stab       = false;  // articulation: false = Sustain, true = Stab
    };

    BrassEngine();

    void prepare (double sampleRate, int maxBlockSize);
    void setParameters (const Parameters& newParams);
    void setPitchBendSemitones (float semitones);
    void setModWheel (float value01);

    void noteOn  (int midiNote, float velocity01);
    void noteOff (int midiNote);
    void allNotesOff();

    void render (juce::AudioBuffer<float>& buffer, int numSamples);

private:
    //==========================================================================
    struct Biquad
    {
        void setPeaking (double sampleRate, double freqHz, double q, double gainDb);
        void reset() { z1 = 0.0; z2 = 0.0; }
        double process (double x)
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;
    };

    struct InstrumentTraits
    {
        const char* name;
        int    rangeLow;       // lowest sensible sounding MIDI note
        int    rangeHigh;      // highest sensible sounding MIDI note
        double bellFreqHz;     // bell formant centre
        double bellQ;
        double bellGainDb;
        float  gain;
        float  brightness;     // relative filter openness
    };

    static const std::array<InstrumentTraits, 4>& traitsTable();
    static int clampToRange (int midiNote, const InstrumentTraits& traits);

    //==========================================================================
    struct Player
    {
        void prepare (double sampleRate, int playerIndex);
        void startNote (int midiNote, float velocity01, int delaySamples,
                        float detuneCents, const BrassEngine::Parameters& params);
        void glideTo (int midiNote, float velocity01);
        void startRelease (bool fast);
        void forceStop();
        float renderSample (const BrassEngine::Parameters& params,
                            float pitchBendRatio, float modWheel01,
                            juce::Random& random);

        int   index = 0;
        bool  active = false;
        bool  releasing = false;
        int   currentNote = -1;

        double sampleRate = 44100.0;
        double phase = 0.0;              // lip oscillation phase 0..1
        double vibPhase = 0.0;
        double currentFreq = 440.0;
        double targetFreq = 440.0;
        float  detuneRatio = 1.0f;
        float  velocityPressure = 0.8f;

        // Envelope state
        float  envLevel = 0.0f;
        int    samplesSinceStart = 0;
        int    releaseSamplesTotal = 1;
        int    releaseSamplesDone = 0;
        float  releaseStartLevel = 0.0f;
        int    startDelaySamples = 0;

        // Filters / noise state
        double lpState = 0.0;            // pressure-dependent bore low-pass
        Biquad bellFilter;               // bell formant resonator
        double noiseLp = 0.0;            // breath-noise band-pass states
        double noiseHp = 0.0;
        float  smoothedPressure = 0.0f;
    };

    void recomputeAssignments();

    double sampleRate = 44100.0;
    Parameters params;
    float pitchBendRatio = 1.0f;
    float modWheel01 = 0.0f;

    std::array<Player, 4> players;
    std::map<int, float> heldNotes;      // midi note -> velocity (0..1)
    juce::Random random;

    BrassEngine (const BrassEngine&) = delete;
    BrassEngine& operator= (const BrassEngine&) = delete;
};
