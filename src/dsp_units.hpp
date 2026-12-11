#pragma once
#include <cmath>
#include <algorithm>
#include <vector>
#include <cstdint>

constexpr double DAW_PI = 3.14159265358979323846;

// ------------------------------------------------------------------
// 3-BAND EQUALIZER
// ------------------------------------------------------------------
class ThreeBandEQ {
public:
    float lowGain = 1.0f;
    float midGain = 1.0f;
    float highGain = 1.0f;

    ThreeBandEQ() { SetSampleRate(44100.0); }

    void SetSampleRate(double sampleRate) {
        m_sampleRate = std::max(8000.0, sampleRate);
        mLowCoeff = 1.0f - std::exp(-2.0f * float(DAW_PI) * 220.0f / float(m_sampleRate));
        mHighCoeff = 1.0f - std::exp(-2.0f * float(DAW_PI) * 3000.0f / float(m_sampleRate));
        mLowCoeff = std::clamp(mLowCoeff, 0.0001f, 0.9f);
        mHighCoeff = std::clamp(mHighCoeff, 0.0001f, 0.9f);
    }

    void Reset() {
        mLowL = mHighL = mLowR = mHighR = 0.0f;
    }

    void ProcessSample(float& left, float& right) {
        left = ProcessOne(left, mLowL, mHighL);
        right = ProcessOne(right, mLowR, mHighR);
    }

private:
    float ProcessOne(float x, float& lowState, float& highState) const {
        lowState += mLowCoeff * (x - lowState);
        highState += mHighCoeff * (x - highState);
        const float low = lowState;
        const float mid = highState - lowState;
        const float high = x - highState;
        return low * lowGain + mid * midGain + high * highGain;
    }

    double m_sampleRate = 44100.0;
    float mLowCoeff = 0.03f;
    float mHighCoeff = 0.35f;
    float mLowL = 0.0f, mHighL = 0.0f;
    float mLowR = 0.0f, mHighR = 0.0f;
};

// ------------------------------------------------------------------
// MASTER LIMITER / SOFT CLIPPER
// ------------------------------------------------------------------
class MasterLimiter {
public:
    bool enabled = true;
    float ceiling = 0.98f;

    void Reset() { m_gainReduction = 0.0f; }

    void ProcessStereo(float& left, float& right) {
        if (!enabled) return;

        const float peak = std::max(std::abs(left), std::abs(right));
        float gain = 1.0f;

        if (peak > ceiling && peak > 0.00001f) {
            gain = ceiling / peak;
            const float gr = 1.0f - gain;
            if (gr > m_gainReduction) m_gainReduction = gr;
        }
        else {
            m_gainReduction *= 0.9995f;
        }

        left = std::clamp(left * gain, -1.0f, 1.0f);
        right = std::clamp(right * gain, -1.0f, 1.0f);
    }

    float GetGainReduction() const { return m_gainReduction; }

private:
    float m_gainReduction = 0.0f;
};

// ------------------------------------------------------------------
// SIMPLE STEREO REVERB (Schroeder)
// ------------------------------------------------------------------
class SimpleReverb {
public:
    float roomSize = 0.72f;
    float damping = 0.35f;

    SimpleReverb() { Init(); }

    void Reset() {
        for (int i = 0; i < 4; ++i) {
            m_combL[i].Clear();
            m_combR[i].Clear();
        }
        for (int i = 0; i < 2; ++i) {
            m_apL[i].Clear();
            m_apR[i].Clear();
        }
    }

    void ProcessSample(float& left, float& right, float wet) {
        if (wet <= 0.0001f) return;

        const float input = (left + right) * 0.015f;
        const float feedback = std::clamp(0.70f + roomSize * 0.28f, 0.0f, 0.98f);
        const float damp = std::clamp(damping, 0.0f, 1.0f);

        float outL = 0.0f;
        float outR = 0.0f;

        for (int i = 0; i < 4; ++i) {
            outL += m_combL[i].Process(input, feedback, damp);
            outR += m_combR[i].Process(input, feedback, damp);
        }
        for (int i = 0; i < 2; ++i) {
            outL = m_apL[i].Process(outL);
            outR = m_apR[i].Process(outR);
        }

        left = left * (1.0f - wet) + outL * wet;
        right = right * (1.0f - wet) + outR * wet;
    }

private:
    struct Comb {
        std::vector<float> buffer;
        int index = 0;
        float store = 0.0f;

        void Init(int size) {
            buffer.assign((size_t)std::max(1, size), 0.0f);
            index = 0;
            store = 0.0f;
        }

        void Clear() {
            std::fill(buffer.begin(), buffer.end(), 0.0f);
            index = 0;
            store = 0.0f;
        }

        float Process(float in, float feedback, float damp) {
            if (buffer.empty()) return 0.0f;
            const float out = buffer[(size_t)index];
            store = out * (1.0f - damp * 0.4f) + store * (damp * 0.4f);
            buffer[(size_t)index] = in + store * feedback;
            index = (index + 1) % (int)buffer.size();
            return out;
        }
    };

    struct Allpass {
        std::vector<float> buffer;
        int index = 0;

        void Init(int size) {
            buffer.assign((size_t)std::max(1, size), 0.0f);
            index = 0;
        }

        void Clear() {
            std::fill(buffer.begin(), buffer.end(), 0.0f);
            index = 0;
        }

        float Process(float in) {
            if (buffer.empty()) return in;
            const float stored = buffer[(size_t)index];
            const float out = -in + stored;
            buffer[(size_t)index] = in + stored * 0.5f;
            index = (index + 1) % (int)buffer.size();
            return out;
        }
    };

    void Init() {
        static const int combTuning[4] = { 1116, 1188, 1277, 1356 };
        static const int allpassTuning[2] = { 556, 441 };

        for (int i = 0; i < 4; ++i) {
            m_combL[i].Init(combTuning[i]);
            m_combR[i].Init(combTuning[i] + 23);
        }
        for (int i = 0; i < 2; ++i) {
            m_apL[i].Init(allpassTuning[i]);
            m_apR[i].Init(allpassTuning[i] + 23);
        }
    }

    Comb m_combL[4], m_combR[4];
    Allpass m_apL[2], m_apR[2];
};

// ------------------------------------------------------------------
// DRUM STEP SEQUENCER + SYNTH
// ------------------------------------------------------------------
class StepSequencer {
public:
    static constexpr int ROWS = 5;
    static constexpr int STEPS = 16;

    bool steps[ROWS][STEPS] = {};
    float velocities[ROWS][STEPS] = {};
    float rowVolume[ROWS] = { 1.0f, 0.85f, 0.65f, 0.55f, 0.80f };
    float swing = 0.0f;
    int currentPreset = 0;

    StepSequencer() { SetPreset(0); }

    void SetPreset(int preset) {
        int p = preset;
        if (p < 0) p = 0;
        if (p > 4) p = 4;
        currentPreset = p;

        for (int r = 0; r < ROWS; ++r) {
            for (int s = 0; s < STEPS; ++s) {
                steps[r][s] = false;
                velocities[r][s] = 0.80f;
            }
        }

        auto on = [&](int r, int s, float v = 0.90f) {
            if (r >= 0 && r < ROWS && s >= 0 && s < STEPS) {
                steps[r][s] = true;
                velocities[r][s] = v;
            }
            };

        if (p == 0) { // House
            for (int s : { 0, 4, 8, 12 }) on(0, s, 1.0f);
            on(1, 4, 1.0f); on(1, 12, 1.0f);
            for (int s : { 2, 6, 10, 14 }) on(2, s, 0.75f);
            on(3, 6, 0.8f); on(3, 14, 0.8f);
            on(4, 4, 0.9f); on(4, 12, 0.9f);
        }
        else if (p == 1) { // Trap 808
            for (int s : { 0, 7, 10 }) on(0, s, 1.0f);
            on(1, 4, 1.0f); on(1, 12, 1.0f);
            for (int s = 0; s < 16; ++s) on(2, s, (s % 4 == 0) ? 1.0f : 0.55f);
            on(3, 14, 0.8f);
            on(4, 12, 0.9f);
        }
        else if (p == 2) { // Breakbeat
            for (int s : { 0, 6, 10 }) on(0, s, 1.0f);
            on(1, 4, 1.0f); on(1, 12, 1.0f);
            for (int s : { 0, 2, 4, 6, 8, 10, 12, 14 }) on(2, s, 0.7f);
            on(3, 7, 0.8f); on(3, 15, 0.8f);
            on(4, 4, 0.9f); on(4, 12, 0.9f);
        }
        else if (p == 3) { // Techno
            for (int s : { 0, 4, 8, 12 }) on(0, s, 1.0f);
            for (int s : { 2, 6, 10, 14 }) on(2, s, 0.7f);
            on(3, 6, 0.8f); on(3, 14, 0.8f);
            on(4, 4, 0.9f); on(4, 12, 0.9f);
        }
        else { // Hip-Hop
            for (int s : { 0, 3, 10 }) on(0, s, 1.0f);
            on(1, 4, 1.0f); on(1, 12, 1.0f);
            for (int s : { 2, 6, 10, 14, 15 }) on(2, s, 0.7f);
            on(3, 11, 0.8f);
            on(4, 12, 0.9f);
        }
    }

    void TriggerRow(int row) {
        if (row >= 0 && row < ROWS) m_pending[row] = true;
    }

    void StopAll() {
        for (int r = 0; r < ROWS; ++r) {
            m_voices[r].active = false;
            m_pending[r] = false;
        }
    }

    void ProcessAudio(int64_t sampleTime, int sampleRate, double bpm,
        float& left, float& right) {
        if (sampleRate <= 0 || bpm <= 0.0) return;

        const double safeBpm = std::max(20.0, bpm);
        const int64_t stepSamples = std::max<int64_t>(1, (int64_t)((double)sampleRate * 60.0 / safeBpm / 4.0));
        const int64_t patternSamples = stepSamples * STEPS;
        int64_t pos = sampleTime % patternSamples;
        if (pos < 0) pos += patternSamples;

        const double swingSamples = (double)swing * 0.5 * (double)stepSamples;

        for (int s = 0; s < STEPS; ++s) {
            int64_t trigger = (int64_t)((double)s * (double)stepSamples + ((s & 1) ? swingSamples : 0.0));
            if (trigger >= patternSamples) trigger %= patternSamples;

            if (pos == trigger) {
                for (int r = 0; r < ROWS; ++r) {
                    if (steps[r][s]) TriggerInternal(r, velocities[r][s]);
                }
            }
        }

        for (int r = 0; r < ROWS; ++r) {
            if (m_pending[r]) {
                TriggerInternal(r, 1.0f);
                m_pending[r] = false;
            }
        }

        const double dt = 1.0 / (double)sampleRate;

        for (int r = 0; r < ROWS; ++r) {
            Voice& v = m_voices[r];
            if (!v.active) continue;

            const double time = v.t;
            const int type = v.type;
            float s = 0.0f;

            if (type == 0) { // Kick
                const double freq = 45.0 + 120.0 * std::exp(-time * 26.0);
                v.phase += freq * dt;
                const float env = (float)std::exp(-time * 6.0);
                s = (float)std::sin(2.0 * DAW_PI * v.phase) * env;
                if (time < 0.012)
                    s += Noise() * 0.35f * (float)std::exp(-time * 180.0);
                if (time > 0.70) v.active = false;
            }
            else if (type == 1) { // Snare
                v.phase += 185.0 * dt;
                const float tone = (float)std::sin(2.0 * DAW_PI * v.phase) * (float)std::exp(-time * 15.0);
                const float noise = Noise() * (float)std::exp(-time * 22.0);
                s = tone * 0.55f + noise * 0.85f;
                if (time > 0.45) v.active = false;
            }
            else if (type == 2 || type == 3) { // Hats
                const float env = (float)std::exp(-time * (type == 2 ? 70.0 : 13.0));
                float metallic = 0.0f;
                for (int k = 0; k < 6; ++k) {
                    metallic += (float)std::sin(2.0 * DAW_PI * time * (280.0 + k * 97.0));
                }
                s = (metallic * 0.035f + Noise() * 0.30f) * env;
                if (time > (type == 2 ? 0.16 : 0.65)) v.active = false;
            }
            else { // Clap
                float env = 0.0f;
                if (time < 0.035) {
                    env = (std::fmod((float)time * 120.0f, 1.0f) < 0.55f) ? 1.0f : 0.15f;
                }
                else {
                    env = (float)std::exp(-(time - 0.035) * 18.0);
                }
                s = Noise() * env * 0.9f;
                if (time > 0.50) v.active = false;
            }

            v.t += dt;
            const float out = s * v.vel * rowVolume[type] * 0.5f;
            left += out;
            right += out;
        }
    }

private:
    struct Voice {
        bool active = false;
        int type = 0;
        double t = 0.0;
        double phase = 0.0;
        float vel = 1.0f;
    };

    Voice m_voices[ROWS];
    bool m_pending[ROWS] = {};
    uint32_t m_rng = 0x12345678u;

    float Noise() {
        m_rng = m_rng * 1664525u + 1013904223u;
        return (float)((int32_t)(m_rng >> 8)) / 8388608.0f - 1.0f;
    }

    void TriggerInternal(int row, float velocity) {
        Voice& v = m_voices[row];
        v.active = true;
        v.type = row;
        v.t = 0.0;
        v.phase = 0.0;
        v.vel = std::clamp(velocity, 0.05f, 1.0f);
    }
};

// ------------------------------------------------------------------
// 8-VOICE POLYPHONIC SYNTH
// ------------------------------------------------------------------
class PolySynth {
public:
    int waveform = 0; // 0 Saw, 1 Square, 2 Triangle, 3 Sine
    float attack = 0.005f;
    float decay = 0.18f;
    float sustain = 0.65f;
    float release = 0.25f;
    float cutoff = 1.0f;
    float resonance = 0.15f;
    float synthGain = 0.20f;
    float sampleRate = 44100.0f;

    void NoteOn(int note, float velocity = 1.0f) {
        if (note < 0 || note > 127) return;

        int index = -1;
        for (int i = 0; i < VOICES; ++i) {
            if (m_voices[i].active && m_voices[i].note == note) {
                index = i;
                break;
            }
        }
        if (index < 0) {
            for (int i = 0; i < VOICES; ++i) {
                if (!m_voices[i].active) {
                    index = i;
                    break;
                }
            }
        }
        if (index < 0) {
            index = m_nextVoice;
            m_nextVoice = (m_nextVoice + 1) % VOICES;
        }

        Voice& v = m_voices[index];
        v.active = true;
        v.held = true;
        v.note = note;
        v.velocity = std::clamp(velocity, 0.05f, 1.0f);
        v.freq = 440.0 * std::pow(2.0, (note - 69) / 12.0);
        v.phase1 = 0.0;
        v.phase2 = 0.0;
        v.env = 0.0f;
        v.stage = 0;
        v.stageTime = 0.0;
        v.relDelta = 0.0f;
        v.filtLow = 0.0f;
        v.filtBand = 0.0f;
        v.pan = (index % 2 == 0) ? -0.24f : 0.24f;
    }

    void NoteOff(int note) {
        for (int i = 0; i < VOICES; ++i) {
            Voice& v = m_voices[i];
            if (v.active && v.held && v.note == note) {
                v.held = false;
                v.stage = 3;
                v.relDelta = v.env / std::max(1.0f, release * sampleRate);
            }
        }
    }

    void AllNotesOff() {
        for (int i = 0; i < VOICES; ++i) {
            m_voices[i].active = false;
            m_voices[i].held = false;
        }
    }

    void ProcessAudio(float& left, float& right) {
        if (sampleRate <= 0.0f) return;

        const float dt = 1.0f / sampleRate;
        const float safeCutoff = std::clamp(cutoff, 0.0f, 1.0f);
        float fc = 200.0f * std::pow(80.0f, safeCutoff);
        fc = std::min(fc, sampleRate * 0.45f);
        float filterG = 2.0f * std::sin(float(DAW_PI) * fc / sampleRate);
        filterG = std::min(filterG, 0.75f);
        const float filterQ = 1.9f - 1.6f * std::clamp(resonance, 0.0f, 1.0f);

        for (int i = 0; i < VOICES; ++i) {
            Voice& v = m_voices[i];
            if (!v.active) continue;

            if (v.stage == 0) {
                v.env += dt / std::max(0.001f, attack);
                if (v.env >= 1.0f) {
                    v.env = 1.0f;
                    v.stage = 1;
                    v.stageTime = 0.0;
                }
            }
            else if (v.stage == 1) {
                v.stageTime += dt;
                const float k = (float)(v.stageTime / std::max(0.001f, decay));
                v.env = 1.0f - (1.0f - sustain) * std::min(1.0f, k);
                if (k >= 1.0f) v.stage = 2;
            }
            else if (v.stage == 2) {
                v.env = sustain;
            }
            else if (v.stage == 3) {
                v.env -= v.relDelta;
                if (v.env <= 0.0005f) {
                    v.active = false;
                    continue;
                }
            }

            const double f1 = v.freq * 1.004;
            const double f2 = v.freq * 0.996;

            v.phase1 += f1 / sampleRate;
            if (v.phase1 >= 1.0) v.phase1 -= 1.0;
            v.phase2 += f2 / sampleRate;
            if (v.phase2 >= 1.0) v.phase2 -= 1.0;

            const float s1 = Oscillator(v.phase1, f1 / sampleRate);
            const float s2 = Oscillator(v.phase2, f2 / sampleRate);
            float s = (s1 + s2) * 0.5f;

            const float high = s - v.filtLow - filterQ * v.filtBand;
            v.filtBand += filterG * high;
            v.filtLow += filterG * v.filtBand;
            s = v.filtLow;

            s *= v.env * v.velocity * synthGain;

            left += s * (0.5f - v.pan);
            right += s * (0.5f + v.pan);
        }
    }

private:
    static constexpr int VOICES = 8;

    struct Voice {
        bool active = false;
        bool held = false;
        int note = -1;
        float velocity = 1.0f;
        double freq = 440.0;
        double phase1 = 0.0;
        double phase2 = 0.0;
        float env = 0.0f;
        int stage = 0;
        double stageTime = 0.0;
        float relDelta = 0.0f;
        float filtLow = 0.0f;
        float filtBand = 0.0f;
        float pan = 0.0f;
    };

    Voice m_voices[VOICES];
    int m_nextVoice = 0;

    static double PolyBlep(double t, double dt) {
        if (dt <= 0.0) return 0.0;
        if (t < dt) {
            const double x = t / dt;
            return x + x - x * x - 1.0;
        }
        if (t > 1.0 - dt) {
            const double x = (t - 1.0) / dt;
            return x * x + x + x + 1.0;
        }
        return 0.0;
    }

    float Oscillator(double phase, double dt) const {
        switch (waveform) {
        case 0: { // Saw
            float s = (float)(2.0 * phase - 1.0);
            s -= (float)PolyBlep(phase, dt);
            return s;
        }
        case 1: { // Square
            float s = (phase < 0.5) ? 1.0f : -1.0f;
            s += (float)PolyBlep(phase, dt);
            double half = phase + 0.5;
            if (half >= 1.0) half -= 1.0;
            s -= (float)PolyBlep(half, dt);
            return s;
        }
        case 2: // Triangle
            return 1.0f - 4.0f * (float)std::fabs(phase - 0.5);
        default: // Sine
            return (float)std::sin(2.0 * DAW_PI * phase);
        }
    }
};