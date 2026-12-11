#include "audio_engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <type_traits>

#include <portaudio.h>

#define DR_WAV_IMPLEMENTATION
#include <dr_wav.h>

#if defined(__has_include)
#  if __has_include("daw_plugin_api.h")
#    include "daw_plugin_api.h"
#  elif __has_include("../include/daw_plugin_api.h")
#    include "../include/daw_plugin_api.h"
#  endif
#endif

#ifdef _WIN32
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#endif

// 0 = поканальная обработка (in-place)
//     processAudio(inst, &left, &right, frames);
// 1 = интерливед-буфер (in -> out)
//     processAudio(inst, inBuf, outBuf, frames);
// Если ваш плагин не даёт звука с одной из настроек — переключите её и
// пересоберите. Сигнатура (void*, float*, float*, int) с вашей стороны
// идентична в обоих случаях; разница только в семантике буферов.
#if !defined(DAW_PLUGIN_PROCESS_INTERLEAVED)
#  define DAW_PLUGIN_PROCESS_INTERLEAVED 0
#endif

// ============================================================================
//  ВНУТРЕННИЕ ХЕЛПЕРЫ
// ============================================================================
namespace
{
    inline double ClampD(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }

    const uint32_t kTrackColors[] =
    {
        0xFF26A69Au, 0xFF42A5F5u, 0xFFAB47BCu,
        0xFFFF7043u, 0xFF66BB6Au, 0xFFFFCA28u
    };
    const int kTrackColorCount = (int)(sizeof(kTrackColors) / sizeof(kTrackColors[0]));

    inline uint32_t MixHash(uint32_t x) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }

    inline float NoiseFrom(uint32_t& state)
    {
        state = MixHash(state);
        return (float)((int)(state >> 8) - 8388608) / 8388608.0f;
    }

    // ------------------------------------------------------------------
    //  WAV -> interleaved stereo float с ресемплингом
    // ------------------------------------------------------------------
    bool ReadWavStereo(const std::string& path, std::vector<float>& outData, int targetRate)
    {
        drwav wav;
        if (!drwav_init_file(&wav, path.c_str(), nullptr))
            return false;

        const drwav_uint64 srcFrames = wav.totalPCMFrameCount;
        const drwav_uint32 srcChannels = wav.channels;
        const double srcRate = (double)wav.sampleRate;

        if (srcFrames == 0 || srcChannels == 0)
        {
            drwav_uninit(&wav);
            return false;
        }

        std::vector<float> raw((size_t)srcFrames * srcChannels, 0.0f);
        const drwav_uint64 read = drwav_read_pcm_frames_f32(&wav, srcFrames, raw.data());
        drwav_uninit(&wav);
        if (read == 0)
            return false;

        std::vector<float> stereo((size_t)read * 2, 0.0f);
        for (size_t i = 0; i < (size_t)read; ++i)
        {
            const float l = raw[i * srcChannels];
            const float r = (srcChannels >= 2) ? raw[i * srcChannels + 1] : l;
            stereo[i * 2 + 0] = l;
            stereo[i * 2 + 1] = r;
        }

        if (targetRate <= 0 || (int)srcRate == targetRate)
        {
            outData.swap(stereo);
            return true;
        }

        const double ratio = srcRate / (double)targetRate;
        const size_t srcCount = (size_t)read;
        const size_t dstCount = (size_t)((double)srcCount / ratio);
        if (dstCount == 0)
            return false;

        std::vector<float> resampled(dstCount * 2, 0.0f);
        for (size_t i = 0; i < dstCount; ++i)
        {
            const double pos = (double)i * ratio;
            const size_t i0 = (size_t)pos;
            const size_t i1 = (i0 + 1 < srcCount) ? (i0 + 1) : (srcCount - 1);
            const float t = (float)(pos - (double)i0);
            resampled[i * 2 + 0] = stereo[i0 * 2 + 0] + (stereo[i1 * 2 + 0] - stereo[i0 * 2 + 0]) * t;
            resampled[i * 2 + 1] = stereo[i0 * 2 + 1] + (stereo[i1 * 2 + 1] - stereo[i0 * 2 + 1]) * t;
        }
        outData.swap(resampled);
        return true;
    }

    // ------------------------------------------------------------------
    //  Демо-стемы
    // ------------------------------------------------------------------
    void MakeDemoStem(int which, int sampleRate, double lengthSec, std::vector<float>& outData)
    {
        const int64_t frames = (int64_t)(lengthSec * (double)sampleRate);
        outData.assign((size_t)frames * 2, 0.0f);

        const double bpm = 128.0;
        const double beatSec = 60.0 / bpm;
        static const int kBassNotes[8] = { 0, 0, 3, 5, 7, 5, 3, 0 };
        static const int kLeadNotes[8] = { 12, 15, 19, 24, 19, 15, 12, 19 };

        uint32_t rng = 0x1234567u + (uint32_t)which * 7919u;

        for (int64_t n = 0; n < frames; ++n)
        {
            const double t = (double)n / (double)sampleRate;
            const double beat = t / beatSec;
            float l = 0.0f, r = 0.0f;

            if (which == 0)
            {
                const float noise = NoiseFrom(rng);
                const double b8 = beat * 2.0;
                const double ph8 = (b8 - std::floor(b8)) * beatSec * 0.5;
                const float hat = noise * (float)std::exp(-ph8 * 55.0) * 0.15f;

                const double ph1 = (beat - std::floor(beat)) * beatSec;
                const float kick = (float)(std::sin(6.28318530718 * (52.0 - 26.0 * ph1) * ph1)
                    * std::exp(-ph1 * 9.0)) * 0.85f;

                float snare = 0.0f;
                const double b2 = std::fmod(beat, 2.0);
                if (b2 >= 1.0)
                {
                    const double ph = (b2 - 1.0) * beatSec;
                    snare = noise * (float)std::exp(-ph * 26.0) * 0.34f;
                }

                l = kick + hat + snare * 0.9f;
                r = kick + hat * 0.8f + snare;
            }
            else if (which == 1)
            {
                const double stepSec = beatSec * 0.5;
                const int idx = (int)std::floor(t / stepSec) % 8;
                const double ph = std::fmod(t, stepSec) / stepSec;
                const double freq = 55.0 * std::pow(2.0, kBassNotes[idx] / 12.0);
                const double phase = std::fmod(t * freq, 1.0);
                const float saw = (float)(2.0 * phase - 1.0);
                const float env = (float)std::exp(-ph * 2.2);
                l = r = saw * env * 0.26f;
            }
            else
            {
                const int idx = (int)std::floor(t / beatSec) % 8;
                const double ph = std::fmod(t, beatSec) / beatSec;
                const double freq = 220.0 * std::pow(2.0, kLeadNotes[idx] / 12.0);
                const double phase = std::fmod(t * freq, 1.0);
                const float tri = (float)(1.0 - 4.0 * std::fabs(phase - 0.5));
                const float env = (float)std::exp(-ph * 2.0);
                const float v = tri * env * 0.22f;
                l = v;
                r = v * 0.85f;
            }

            outData[(size_t)n * 2 + 0] = l;
            outData[(size_t)n * 2 + 1] = r;
        }
    }

    // ------------------------------------------------------------------
    //  Обёртки плагинного C-ABI (адаптивные к сигнатурам)
    // ------------------------------------------------------------------
#ifdef DAW_PLUGIN_API_VERSION
    template <typename Fn>
    void* InvokeCreate(Fn fn, int sampleRate)
    {
        if constexpr (std::is_invocable_r_v<void*, Fn, int>)
            return fn(sampleRate);
        else if constexpr (std::is_invocable_r_v<void*, Fn, double>)
            return fn((double)sampleRate);
        else if constexpr (std::is_invocable_r_v<void*, Fn, float>)
            return fn((float)sampleRate);
        else if constexpr (std::is_invocable_r_v<void*, Fn>)
            return fn();
        else
            return nullptr;
    }

    template <typename Fn>
    void InvokeProcess(Fn fn, void* inst, float& L, float& R)
    {
        if constexpr (std::is_invocable_v<Fn, void*, float*, float*, float*, float*, int>)
        {
            float inL = L, inR = R;
            float outL = 0.0f, outR = 0.0f;
            fn(inst, &inL, &inR, &outL, &outR, 1);
            L = outL;
            R = outR;
        }
        else if constexpr (std::is_invocable_v<Fn, void*, float*, float*, int>)
        {
#if DAW_PLUGIN_PROCESS_INTERLEAVED
            float inBuf[2] = { L, R };
            float outBuf[2] = { 0.0f, 0.0f };
            fn(inst, inBuf, outBuf, 1);
            L = outBuf[0];
            R = outBuf[1];
#else
            fn(inst, &L, &R, 1);
#endif
        }
        else if constexpr (std::is_invocable_v<Fn, void*, float*, int>)
        {
            // interleaved in-place: buffer[0]=L, buffer[1]=R
            float buf[2] = { L, R };
            fn(inst, buf, 1);
            L = buf[0];
            R = buf[1];
        }
    }
#endif

    void ReleasePluginSlot(PluginSlot& slot)
    {
#ifdef DAW_PLUGIN_API_VERSION
        if (slot.pluginInterface)
        {
            DawPluginInterface* iface = (DawPluginInterface*)slot.pluginInterface;
            if (slot.pluginInstance && iface->destroyInstance)
                iface->destroyInstance(slot.pluginInstance);
        }
#endif
#ifdef _WIN32
        if (slot.dllHandle)
            FreeLibrary((HMODULE)slot.dllHandle);
#endif
        slot.isLoaded = false;
        slot.dllHandle = nullptr;
        slot.pluginInstance = nullptr;
        slot.pluginInterface = nullptr;
        slot.pluginPath.clear();
        slot.pluginName = "Empty Slot";
        slot.vendor.clear();
    }

    int PaAudioCallbackRouter(const void* inputBuffer, void* outputBuffer,
        unsigned long frameCount,
        const PaStreamCallbackTimeInfo* timeInfo,
        PaStreamCallbackFlags statusFlags,
        void* userData)
    {
        AudioEngine* engine = (AudioEngine*)userData;
        if (!engine)
            return paContinue;
        return engine->AudioCallback(inputBuffer, outputBuffer, frameCount,
            (const void*)timeInfo, (unsigned long)statusFlags);
    }
}

// ============================================================================
//  StemTrack
// ============================================================================
void StemTrack::AssignFrom(const StemTrack& o)
{
    name = o.name;
    filePath = o.filePath;
    type = o.type;
    color = o.color;

    audioData = o.audioData;
    channels = o.channels;
    sampleRate = o.sampleRate;
    clipStartSample = o.clipStartSample;
    clipLengthSamples = o.clipLengthSamples;
    clipSourceOffsetSample = o.clipSourceOffsetSample;

    volume = o.volume;
    pan = o.pan;
    isMuted = o.isMuted;
    isSoloed = o.isSoloed;
    peakL.store(o.peakL.load());
    peakR.store(o.peakR.load());

    eq = o.eq;
    overdriveDrive = o.overdriveDrive;
    echoMix = o.echoMix;
    echoFeedback = o.echoFeedback;
    echoTimeSec = o.echoTimeSec;
    echoPingPong = o.echoPingPong;
    stereoWidth = o.stereoWidth;
    reverbMix = o.reverbMix;
    reverb = o.reverb;

    echoBufferL = o.echoBufferL;
    echoBufferR = o.echoBufferR;
    echoWriteIndex = o.echoWriteIndex;

    for (int i = 0; i < MAX_FX_SLOTS; ++i)
        fxSlots[i] = o.fxSlots[i];
}

// ============================================================================
//  Жизненный цикл
// ============================================================================
AudioEngine::AudioEngine()
{
    m_masterVolume.store(0.85f);
    m_masterPeakL.store(0.0f);
    m_masterPeakR.store(0.0f);
    m_bpm.store(128.0);
    m_currentSampleIndex.store(0);
    m_isPlaying.store(false);
    m_isLooping.store(true);
    m_panicRequest.store(false);
    m_loopStartSample.store(0);
    m_loopEndSample.store((int64_t)m_sampleRate * 16);

    m_noteSnapshotCount = 0;
    m_snapshotLengthBeats = 16.0;
    m_activePatternIndex.store(0);

    m_polySynth.sampleRate = m_sampleRate;

    MidiPattern demo;
    demo.name = "Pattern 1";
    demo.lengthBeats = 16.0;
    demo.AddNote(60, 0.0, 1.0, 0.90f);
    demo.AddNote(63, 1.0, 1.0, 0.85f);
    demo.AddNote(67, 2.0, 1.5, 0.95f);
    demo.AddNote(70, 4.0, 1.0, 0.80f);
    demo.AddNote(67, 6.0, 2.0, 0.88f);
    m_patterns.push_back(demo);
}

AudioEngine::~AudioEngine()
{
    Shutdown();
}

bool AudioEngine::Initialize()
{
    if (m_paInitialized)
        return true;

    if (Pa_Initialize() != paNoError)
        return false;

    PaStreamParameters outParams;
    outParams.device = Pa_GetDefaultOutputDevice();
    if (outParams.device == paNoDevice)
    {
        Pa_Terminate();
        return false;
    }
    outParams.channelCount = 2;
    outParams.sampleFormat = paFloat32;
    outParams.suggestedLatency = Pa_GetDeviceInfo(outParams.device)->defaultLowOutputLatency;
    outParams.hostApiSpecificStreamInfo = nullptr;

    PaStream* stream = nullptr;
    PaError err = Pa_OpenStream(&stream, nullptr, &outParams,
        m_sampleRate, m_bufferFrames, paClipOff,
        &PaAudioCallbackRouter, this);
    if (err != paNoError)
    {
        Pa_Terminate();
        return false;
    }

    if (Pa_StartStream(stream) != paNoError)
    {
        Pa_CloseStream(stream);
        Pa_Terminate();
        return false;
    }

    m_paStream = stream;
    m_paInitialized = true;
    return true;
}

void AudioEngine::Shutdown()
{
    m_isPlaying.store(false);

    if (m_paStream)
    {
        PaStream* stream = (PaStream*)m_paStream;
        Pa_StopStream(stream);
        Pa_CloseStream(stream);
        m_paStream = nullptr;
    }
    if (m_paInitialized)
    {
        Pa_Terminate();
        m_paInitialized = false;
    }

    m_polySynth.AllNotesOff();
    m_activeAuditions.clear();
    m_pendingAuditions.clear();
    m_pendingDrumHits.clear();
}

// ============================================================================
//  Транспорт
// ============================================================================
void AudioEngine::Play()
{
    if (!m_isPlaying.load())
    {
        m_panicRequest.store(true);
        m_isPlaying.store(true);
    }
}

void AudioEngine::Pause()
{
    m_isPlaying.store(false);
    m_panicRequest.store(true);
}

void AudioEngine::Stop()
{
    m_isPlaying.store(false);
    m_currentSampleIndex.store(m_loopStartSample.load());
    m_panicRequest.store(true);
}

void AudioEngine::TogglePlayPause()
{
    if (m_isPlaying.load()) Pause();
    else                    Play();
}

void AudioEngine::SetPlaybackPosition(double seconds)
{
    if (seconds < 0.0) seconds = 0.0;
    m_currentSampleIndex.store((int64_t)llround(seconds * (double)m_sampleRate));
}

double AudioEngine::GetPlaybackPosition() const
{
    return (double)m_currentSampleIndex.load() / (double)m_sampleRate;
}

double AudioEngine::GetTotalDuration()
{
    std::lock_guard<std::recursive_mutex> lock(m_audioMutex);

    int64_t maxEnd = 0;
    for (const auto& tr : m_tracks)
        maxEnd = (std::max)(maxEnd, tr.clipStartSample + tr.clipLengthSamples);
    if (maxEnd <= 0)
        maxEnd = m_loopEndSample.load();
    return (double)maxEnd / (double)m_sampleRate;
}

void AudioEngine::SetBpm(double bpm)
{
    m_bpm.store(ClampD(bpm, 40.0, 300.0));
}

void AudioEngine::SetLoopRange(double startSeconds, double endSeconds)
{
    if (endSeconds < startSeconds)
        std::swap(startSeconds, endSeconds);

    int64_t a = (int64_t)llround((std::max)(0.0, startSeconds) * (double)m_sampleRate);
    int64_t b = (int64_t)llround((std::max)(0.05, endSeconds) * (double)m_sampleRate);
    if (b <= a + 64)
        b = a + 64;

    m_loopStartSample.store(a);
    m_loopEndSample.store(b);
}

// ============================================================================
//  Треки
// ============================================================================
void AudioEngine::LoadWavToNewTrack(const std::string& filePath)
{
    std::vector<float> data;
    if (!ReadWavStereo(filePath, data, m_sampleRate) || data.empty())
        return;

    std::lock_guard<std::recursive_mutex> lock(m_audioMutex);

    StemTrack tr;
    tr.type = TRACK_TYPE_AUDIO;
    tr.name = std::filesystem::path(filePath).stem().string();
    tr.filePath = filePath;
    tr.audioData = std::move(data);
    tr.channels = 2;
    tr.sampleRate = m_sampleRate;
    tr.color = kTrackColors[m_tracks.size() % kTrackColorCount];
    tr.eq.SetSampleRate(m_sampleRate);
    tr.clipLengthSamples = (int64_t)(tr.audioData.size() / 2);

    int64_t endSample = 0;
    for (const auto& t : m_tracks)
        endSample = (std::max)(endSample, t.clipStartSample + t.clipLengthSamples);

    const double barSec = (60.0 / m_bpm.load()) * 4.0;
    const int64_t barSamples = (int64_t)(std::max)(1.0, (double)llround(barSec * m_sampleRate));
    endSample = ((endSample + barSamples - 1) / barSamples) * barSamples;

    tr.clipStartSample = endSample;
    m_tracks.push_back(std::move(tr));
}

void AudioEngine::AddEmptySynthTrack()
{
    std::lock_guard<std::recursive_mutex> lock(m_audioMutex);

    StemTrack tr;
    tr.type = TRACK_TYPE_SYNTH;
    tr.name = "Analog Synth " + std::to_string(m_tracks.size() + 1);
    tr.color = 0xFF43C966u;
    tr.eq.SetSampleRate(m_sampleRate);

    const double barSec = (60.0 / m_bpm.load()) * 4.0;
    tr.clipStartSample = 0;
    tr.clipLengthSamples = (int64_t)llround(barSec * 8.0 * m_sampleRate);
    m_tracks.push_back(std::move(tr));
}

void AudioEngine::AddDrumSequencerTrack()
{
    std::lock_guard<std::recursive_mutex> lock(m_audioMutex);

    StemTrack tr;
    tr.type = TRACK_TYPE_DRUM_SEQUENCER;
    tr.name = "Drum Rack " + std::to_string(m_tracks.size() + 1);
    tr.color = 0xFFE08226u;
    tr.eq.SetSampleRate(m_sampleRate);

    const double barSec = (60.0 / m_bpm.load()) * 4.0;
    tr.clipStartSample = 0;
    tr.clipLengthSamples = (int64_t)llround(barSec * 8.0 * m_sampleRate);
    m_tracks.push_back(std::move(tr));
}

void AudioEngine::DeleteTrack(int index)
{
    std::lock_guard<std::recursive_mutex> lock(m_audioMutex);
    if (index < 0 || index >= (int)m_tracks.size())
        return;

    for (int s = 0; s < MAX_FX_SLOTS; ++s)
        ReleasePluginSlot(m_tracks[(size_t)index].fxSlots[s]);

    m_tracks.erase(m_tracks.begin() + index);
}

void AudioEngine::DuplicateTrack(int index)
{
    std::lock_guard<std::recursive_mutex> lock(m_audioMutex);
    if (index < 0 || index >= (int)m_tracks.size())
        return;

    StemTrack copy = m_tracks[(size_t)index];
    copy.name += " Copy";
    for (int s = 0; s < MAX_FX_SLOTS; ++s)
    {
        copy.fxSlots[s].isLoaded = false;
        copy.fxSlots[s].dllHandle = nullptr;
        copy.fxSlots[s].pluginInstance = nullptr;
        copy.fxSlots[s].pluginInterface = nullptr;
        copy.fxSlots[s].pluginName = "Empty Slot";
    }
    m_tracks.insert(m_tracks.begin() + index + 1, std::move(copy));
}

void AudioEngine::MoveTrackUp(int index)
{
    std::lock_guard<std::recursive_mutex> lock(m_audioMutex);
    if (index <= 0 || index >= (int)m_tracks.size())
        return;
    std::swap(m_tracks[(size_t)index], m_tracks[(size_t)index - 1]);
}

void AudioEngine::MoveTrackDown(int index)
{
    std::lock_guard<std::recursive_mutex> lock(m_audioMutex);
    if (index < 0 || index + 1 >= (int)m_tracks.size())
        return;
    std::swap(m_tracks[(size_t)index], m_tracks[(size_t)index + 1]);
}

void AudioEngine::SetClipStartSeconds(int index, double seconds)
{
    std::lock_guard<std::recursive_mutex> lock(m_audioMutex);
    if (index < 0 || index >= (int)m_tracks.size())
        return;
    m_tracks[(size_t)index].clipStartSample =
        (int64_t)llround((std::max)(0.0, seconds) * (double)m_sampleRate);
}

void AudioEngine::SetClipLengthSeconds(int index, double seconds)
{
    std::lock_guard<std::recursive_mutex> lock(m_audioMutex);
    if (index < 0 || index >= (int)m_tracks.size())
        return;
    m_tracks[(size_t)index].clipLengthSamples =
        (int64_t)llround((std::max)(0.02, seconds) * (double)m_sampleRate);
}

void AudioEngine::GenerateDemoBandStems()
{
    std::lock_guard<std::recursive_mutex> lock(m_audioMutex);

    m_tracks.clear();

    const char* names[3] = { "01_Punchy_Drums", "02_Analog_Bassline", "03_Poly_Melody" };
    const uint32_t colors[3] = { 0xFFE08226u, 0xFF43C966u, 0xFFC061CBu };
    const double lengthSec = 24.0;

    for (int i = 0; i < 3; ++i)
    {
        StemTrack tr;
        tr.type = TRACK_TYPE_AUDIO;
        tr.name = names[i];
        tr.filePath = "demo:" + std::to_string(i);
        tr.color = colors[i];
        tr.eq.SetSampleRate(m_sampleRate);
        MakeDemoStem(i, m_sampleRate, lengthSec, tr.audioData);
        tr.clipStartSample = 0;
        tr.clipLengthSamples = (int64_t)(tr.audioData.size() / 2);
        m_tracks.push_back(std::move(tr));
    }

    const double barSec = (60.0 / m_bpm.load()) * 4.0;
    m_loopStartSample.store(0);
    m_loopEndSample.store((int64_t)llround(barSec * 8.0 * m_sampleRate));
    m_currentSampleIndex.store(0);
}

// ============================================================================
//  Паттерны
// ============================================================================
int AudioEngine::AddPattern(const std::string& name)
{
    std::lock_guard<std::mutex> lock(m_patternMutex);

    MidiPattern p;
    p.name = name.empty() ? ("Pattern " + std::to_string(m_patterns.size() + 1)) : name;
    p.lengthBeats = 16.0;
    m_patterns.push_back(p);
    return (int)m_patterns.size() - 1;
}

void AudioEngine::DuplicateActivePattern()
{
    std::lock_guard<std::mutex> lock(m_patternMutex);
    if (m_patterns.empty())
        return;

    int idx = m_activePatternIndex.load();
    if (idx < 0 || idx >= (int)m_patterns.size())
        idx = 0;

    MidiPattern copy = m_patterns[(size_t)idx];
    copy.name += " Copy";
    m_patterns.push_back(copy);
    m_activePatternIndex.store((int)m_patterns.size() - 1);
}

void AudioEngine::DeletePattern(int index)
{
    std::lock_guard<std::mutex> lock(m_patternMutex);
    if (m_patterns.size() <= 1)
        return;
    if (index < 0 || index >= (int)m_patterns.size())
        return;

    m_patterns.erase(m_patterns.begin() + index);

    int idx = m_activePatternIndex.load();
    if (idx >= (int)m_patterns.size())
        idx = (int)m_patterns.size() - 1;
    if (idx < 0)
        idx = 0;
    m_activePatternIndex.store(idx);
}

void AudioEngine::SetActivePatternIndex(int index)
{
    std::lock_guard<std::mutex> lock(m_patternMutex);
    if (m_patterns.empty())
        return;
    if (index < 0) index = 0;
    if (index >= (int)m_patterns.size()) index = (int)m_patterns.size() - 1;
    m_activePatternIndex.store(index);
}

MidiPattern& AudioEngine::GetActivePattern()
{
    std::lock_guard<std::mutex> lock(m_patternMutex);

    // Защита от пустого банка паттернов
    if (m_patterns.empty())
    {
        MidiPattern p;
        p.name = "Pattern 1";
        p.lengthBeats = 16.0;
        m_patterns.push_back(p);
        m_activePatternIndex.store(0);
    }

    int idx = m_activePatternIndex.load();
    if (idx < 0 || idx >= (int)m_patterns.size())
    {
        idx = 0;
        m_activePatternIndex.store(idx);
    }
    return m_patterns[(size_t)idx];
}

// ============================================================================
//  Проект
// ============================================================================
bool AudioEngine::SaveProjectFile(const std::string& filePath)
{
    std::lock_guard<std::recursive_mutex> lock(m_audioMutex);

    std::ofstream out(filePath);
    if (!out.is_open())
        return false;

    out << "DAW_PROJECT_V2\n";
    out << "BPM " << m_bpm.load() << "\n";
    out << "MASTER " << m_masterVolume.load() << "\n";
    out << "LOOP " << (m_isLooping.load() ? 1 : 0) << " "
        << GetLoopStartSeconds() << " " << GetLoopEndSeconds() << "\n";
    out << "TRACKS " << m_tracks.size() << "\n";

    for (const auto& tr : m_tracks)
    {
        out << "TRACK\n";
        out << "NAME " << tr.name << "\n";
        out << "FILE " << tr.filePath << "\n";
        out << "TYPE " << (int)tr.type << "\n";
        out << "COLOR " << (unsigned)tr.color << "\n";
        out << "CLIP " << tr.clipStartSample << " " << tr.clipLengthSamples
            << " " << tr.clipSourceOffsetSample << "\n";
        out << "MIX " << tr.volume << " " << tr.pan << " "
            << (tr.isMuted ? 1 : 0) << " " << (tr.isSoloed ? 1 : 0) << "\n";
        out << "EQ " << tr.eq.lowGain << " " << tr.eq.midGain << " " << tr.eq.highGain << "\n";
        out << "DRIVE " << tr.overdriveDrive << "\n";
        out << "ECHO " << tr.echoMix << " " << tr.echoFeedback << " " << tr.echoTimeSec
            << " " << (tr.echoPingPong ? 1 : 0) << "\n";
        out << "SPACE " << tr.stereoWidth << " " << tr.reverbMix << "\n";
        out << "ENDTRACK\n";
    }

    out << "PATTERNS " << m_patterns.size() << " " << m_activePatternIndex.load() << "\n";
    for (const auto& pat : m_patterns)
    {
        out << "PATTERN\n";
        out << "PNAME " << pat.name << "\n";
        out << "LENGTH " << pat.lengthBeats << "\n";
        out << "NOTES " << pat.notes.size() << "\n";
        for (const auto& n : pat.notes)
            out << "NOTE " << n.pitch << " " << n.startBeat << " "
            << n.lengthBeats << " " << n.velocity << "\n";
        out << "ENDPATTERN\n";
    }

    return true;
}

bool AudioEngine::LoadProjectFile(const std::string& filePath)
{
    std::ifstream in(filePath);
    if (!in.is_open())
        return false;

    std::string line;
    if (!std::getline(in, line) || line.rfind("DAW_PROJECT_V2", 0) != 0)
        return false;

    std::lock_guard<std::recursive_mutex> lock(m_audioMutex);

    std::vector<StemTrack> newTracks;
    std::vector<MidiPattern> newPatterns;
    int activePattern = 0;
    double bpm = 128.0, master = 0.85, loopA = 0.0, loopB = 15.0;
    bool looping = true;

    StemTrack cur;
    MidiPattern curPat;

    while (std::getline(in, line))
    {
        if (line.empty())
            continue;

        std::istringstream ss(line);
        std::string key;
        ss >> key;

        if (key == "BPM") { ss >> bpm; }
        else if (key == "MASTER") { ss >> master; }
        else if (key == "LOOP") { int f = 1; ss >> f >> loopA >> loopB; looping = (f != 0); }
        else if (key == "TRACK") { cur = StemTrack(); cur.eq.SetSampleRate(m_sampleRate); }
        else if (key == "ENDTRACK") { newTracks.push_back(std::move(cur)); }
        else if (key == "NAME") { std::string rest; std::getline(ss, rest); if (!rest.empty() && rest[0] == ' ') rest.erase(0, 1); cur.name = rest; }
        else if (key == "FILE") { std::string rest; std::getline(ss, rest); if (!rest.empty() && rest[0] == ' ') rest.erase(0, 1); cur.filePath = rest; }
        else if (key == "TYPE") { int v = 0; ss >> v; cur.type = (TrackType)v; }
        else if (key == "COLOR") { unsigned v = 0; ss >> v; cur.color = (uint32_t)v; }
        else if (key == "CLIP") { ss >> cur.clipStartSample >> cur.clipLengthSamples >> cur.clipSourceOffsetSample; }
        else if (key == "MIX") { int m = 0, s = 0; ss >> cur.volume >> cur.pan >> m >> s; cur.isMuted = (m != 0); cur.isSoloed = (s != 0); }
        else if (key == "EQ") { ss >> cur.eq.lowGain >> cur.eq.midGain >> cur.eq.highGain; }
        else if (key == "DRIVE") { ss >> cur.overdriveDrive; }
        else if (key == "ECHO") { int pp = 0; ss >> cur.echoMix >> cur.echoFeedback >> cur.echoTimeSec >> pp; cur.echoPingPong = (pp != 0); }
        else if (key == "SPACE") { ss >> cur.stereoWidth >> cur.reverbMix; }
        else if (key == "PATTERN") { curPat = MidiPattern(); }
        else if (key == "PNAME") { std::string rest; std::getline(ss, rest); if (!rest.empty() && rest[0] == ' ') rest.erase(0, 1); curPat.name = rest; }
        else if (key == "LENGTH") { ss >> curPat.lengthBeats; }
        else if (key == "NOTE")
        {
            MidiNote n;
            ss >> n.pitch >> n.startBeat >> n.lengthBeats >> n.velocity;
            curPat.notes.push_back(n);
        }
        else if (key == "ENDPATTERN") { newPatterns.push_back(curPat); }
        else if (key == "PATTERNS") { int count = 0; ss >> count >> activePattern; }
    }

    for (auto& tr : newTracks)
    {
        if (tr.type != TRACK_TYPE_AUDIO || tr.filePath.empty())
            continue;

        if (tr.filePath.rfind("demo:", 0) == 0)
        {
            const int which = std::atoi(tr.filePath.c_str() + 5);
            MakeDemoStem(which, m_sampleRate, 24.0, tr.audioData);
        }
        else
        {
            ReadWavStereo(tr.filePath, tr.audioData, m_sampleRate);
        }
        if (tr.clipLengthSamples <= 0)
            tr.clipLengthSamples = (int64_t)(tr.audioData.size() / 2);
    }

    m_tracks.swap(newTracks);
    {
        std::lock_guard<std::mutex> plock(m_patternMutex);
        m_patterns.swap(newPatterns);
        if (m_patterns.empty())
        {
            MidiPattern p;
            p.name = "Pattern 1";
            p.lengthBeats = 16.0;
            m_patterns.push_back(p);
        }
        if (activePattern < 0 || activePattern >= (int)m_patterns.size())
            activePattern = 0;
        m_activePatternIndex.store(activePattern);
    }

    m_bpm.store(ClampD(bpm, 40.0, 300.0));
    m_masterVolume.store((float)ClampD(master, 0.0, 1.5));
    m_isLooping.store(looping);
    SetLoopRange(loopA, loopB);
    m_currentSampleIndex.store((int64_t)llround(loopA * m_sampleRate));

    ResetDspStates();
    return true;
}

// ============================================================================
//  Экспорт
// ============================================================================
bool AudioEngine::ExportMasterMixToWav(const std::string& filePath)
{
    std::lock_guard<std::recursive_mutex> lock(m_audioMutex);

    int64_t maxEnd = 0;
    for (const auto& tr : m_tracks)
        maxEnd = (std::max)(maxEnd, tr.clipStartSample + tr.clipLengthSamples);
    if (maxEnd <= 0)
        maxEnd = (m_loopEndSample.load() > 0) ? m_loopEndSample.load() : (int64_t)m_sampleRate * 4;

    drwav_data_format format;
    format.container = drwav_container_riff;
    format.format = DR_WAVE_FORMAT_IEEE_FLOAT;
    format.channels = 2;
    format.sampleRate = (drwav_uint32)m_sampleRate;
    format.bitsPerSample = 32;

    drwav wav;
    if (!drwav_init_file_write(&wav, filePath.c_str(), &format, nullptr))
        return false;

    const bool oldPlaying = m_isPlaying.load();
    const bool oldLooping = m_isLooping.load();
    const int64_t oldPos = m_currentSampleIndex.load();
    const int64_t oldLoopStart = m_loopStartSample.load();
    const int64_t oldLoopEnd = m_loopEndSample.load();

    ResetDspStates();
    m_loopStartSample.store(0);
    m_loopEndSample.store(maxEnd);
    m_isLooping.store(false);
    m_currentSampleIndex.store(0);
    m_isPlaying.store(true);

    const int chunk = 1024;
    std::vector<float> buffer((size_t)chunk * 2, 0.0f);

    int64_t done = 0;
    while (done < maxEnd)
    {
        const int frames = (int)(std::min)((int64_t)chunk, maxEnd - done);
        std::fill(buffer.begin(), buffer.end(), 0.0f);
        RenderInterleaved(buffer.data(), frames);
        drwav_write_pcm_frames(&wav, (drwav_uint64)frames, buffer.data());
        done += frames;
    }

    drwav_uninit(&wav);

    m_isPlaying.store(oldPlaying);
    m_isLooping.store(oldLooping);
    m_currentSampleIndex.store(oldPos);
    m_loopStartSample.store(oldLoopStart);
    m_loopEndSample.store(oldLoopEnd);
    ResetDspStates();
    return true;
}

// ============================================================================
//  Плагины
// ============================================================================
void AudioEngine::ScanAvailablePlugins()
{
    namespace fs = std::filesystem;

    std::lock_guard<std::recursive_mutex> lock(m_audioMutex);
    m_discoveredPlugins.clear();

    std::error_code ec;
    const fs::path base = fs::current_path(ec);

    std::vector<fs::path> roots;
    roots.push_back(base);
    roots.push_back(base / "plugins");
    roots.push_back(base / "Plugins");
    roots.push_back(base / ".." / "plugins");
    roots.push_back(base / ".." / ".." / "plugins");

    for (const auto& root : roots)
    {
        std::error_code lec;
        if (!fs::exists(root, lec) || !fs::is_directory(root, lec))
            continue;

        for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, lec);
            it != fs::recursive_directory_iterator(); it.increment(lec))
        {
            if (lec) { lec.clear(); continue; }
            if (!it->is_regular_file(lec)) continue;
            if (it->path().extension() != ".dll") continue;

            const std::string p = it->path().string();
            if (std::find(m_discoveredPlugins.begin(), m_discoveredPlugins.end(), p) == m_discoveredPlugins.end())
                m_discoveredPlugins.push_back(p);
        }
    }
}

bool AudioEngine::LoadPluginToSlot(int trackIndex, int slotIndex, const std::string& dllPath)
{
    std::lock_guard<std::recursive_mutex> lock(m_audioMutex);

    if (trackIndex < 0 || trackIndex >= (int)m_tracks.size())
        return false;
    if (slotIndex < 0 || slotIndex >= MAX_FX_SLOTS)
        return false;

    PluginSlot& slot = m_tracks[(size_t)trackIndex].fxSlots[slotIndex];
    ReleasePluginSlot(slot);

#ifdef DAW_PLUGIN_API_VERSION
#  ifdef _WIN32
    HMODULE handle = LoadLibraryA(dllPath.c_str());
    if (!handle)
        return false;

    typedef DawPluginInterface* (*GetInterfaceFn)();
    GetInterfaceFn getIface = (GetInterfaceFn)(void*)GetProcAddress(handle, "DawGetPluginInterface");
    if (!getIface)
    {
        FreeLibrary(handle);
        return false;
    }

    DawPluginInterface* iface = getIface();
    if (!iface || !iface->createInstance)
    {
        FreeLibrary(handle);
        return false;
    }

    void* instance = InvokeCreate(iface->createInstance, m_sampleRate);
    if (!instance)
    {
        FreeLibrary(handle);
        return false;
    }

    slot.isLoaded = true;
    slot.pluginPath = dllPath;
    slot.pluginName = (iface->pluginName && iface->pluginName[0]) ? iface->pluginName : "Plugin";
    slot.vendor = (iface->vendorName && iface->vendorName[0]) ? iface->vendorName : "Unknown";
    slot.dllHandle = (void*)handle;
    slot.pluginInstance = instance;
    slot.pluginInterface = (void*)iface;
    return true;
#  else
    (void)dllPath;
    return false;
#  endif
#else
    (void)dllPath;
    return false;
#endif
}

void AudioEngine::UnloadPluginFromSlot(int trackIndex, int slotIndex)
{
    std::lock_guard<std::recursive_mutex> lock(m_audioMutex);

    if (trackIndex < 0 || trackIndex >= (int)m_tracks.size())
        return;
    if (slotIndex < 0 || slotIndex >= MAX_FX_SLOTS)
        return;

    ReleasePluginSlot(m_tracks[(size_t)trackIndex].fxSlots[slotIndex]);
}

// ============================================================================
//  Аудишн
// ============================================================================
void AudioEngine::AuditionNote(int pitch, float velocity)
{
    std::unique_lock<std::recursive_mutex> lock(m_audioMutex, std::try_to_lock);
    if (!lock.owns_lock())
        return;

    AuditionEvent ev;
    ev.pitch = pitch;
    ev.velocity = (velocity > 0.0f) ? velocity : 0.8f;
    if (m_pendingAuditions.size() > 32)
        m_pendingAuditions.erase(m_pendingAuditions.begin());
    m_pendingAuditions.push_back(ev);
}

void AudioEngine::AuditionDrum(int row, float velocity)
{
    (void)velocity;
    std::unique_lock<std::recursive_mutex> lock(m_audioMutex, std::try_to_lock);
    if (!lock.owns_lock())
        return;

    if (m_pendingDrumHits.size() > 16)
        m_pendingDrumHits.erase(m_pendingDrumHits.begin());
    m_pendingDrumHits.push_back(row);
}

// ============================================================================
//  DSP
// ============================================================================
void AudioEngine::ApplyPluginChain(StemTrack& track, float& left, float& right)
{
#ifdef DAW_PLUGIN_API_VERSION
    for (int s = 0; s < MAX_FX_SLOTS; ++s)
    {
        PluginSlot& slot = track.fxSlots[s];
        if (!slot.isLoaded || !slot.pluginInterface || !slot.pluginInstance)
            continue;

        DawPluginInterface* iface = (DawPluginInterface*)slot.pluginInterface;
        if (!iface->processAudio)
            continue;

        InvokeProcess(iface->processAudio, slot.pluginInstance, left, right);
    }
#else
    (void)track; (void)left; (void)right;
#endif
}

void AudioEngine::ProcessTrackDsp(StemTrack& track, float& left, float& right)
{
    track.eq.ProcessSample(left, right);

    if (track.overdriveDrive > 1.001f)
    {
        const float d = track.overdriveDrive;
        const float norm = std::tanh(d);
        if (norm > 0.0001f)
        {
            left = std::tanh(left * d) / norm;
            right = std::tanh(right * d) / norm;
        }
    }

    if (track.stereoWidth < 0.999f || track.stereoWidth > 1.001f)
    {
        const float mid = (left + right) * 0.5f;
        const float side = (left - right) * 0.5f * track.stereoWidth;
        left = mid + side;
        right = mid - side;
    }

    if (track.echoMix > 0.001f && track.echoBufferL.size() > 2)
    {
        const size_t bufferSize = track.echoBufferL.size();
        const int bufferSizeInt = (int)bufferSize;

        int delaySamples = (int)(track.echoTimeSec * (double)m_sampleRate);
        if (delaySamples < 1) delaySamples = 1;
        if (delaySamples > bufferSizeInt - 1) delaySamples = bufferSizeInt - 1;

        int writeIdxInt = track.echoWriteIndex;
        if (writeIdxInt < 0 || writeIdxInt >= bufferSizeInt)
            writeIdxInt = 0;

        int readIdxInt = writeIdxInt - delaySamples;
        if (readIdxInt < 0)
            readIdxInt += bufferSizeInt;

        const float echoL = track.echoBufferL[(size_t)readIdxInt];
        const float echoR = track.echoBufferR[(size_t)readIdxInt];
        const float fb = track.echoFeedback;

        if (track.echoPingPong)
        {
            track.echoBufferL[(size_t)writeIdxInt] = left + echoR * fb;
            track.echoBufferR[(size_t)writeIdxInt] = right + echoL * fb;
        }
        else
        {
            track.echoBufferL[(size_t)writeIdxInt] = left + echoL * fb;
            track.echoBufferR[(size_t)writeIdxInt] = right + echoR * fb;
        }

        left += echoL * track.echoMix;
        right += echoR * track.echoMix;

        track.echoWriteIndex = (writeIdxInt + 1) % bufferSizeInt;
    }

    if (track.reverbMix > 0.001f)
        track.reverb.ProcessSample(left, right, track.reverbMix);

    ApplyPluginChain(track, left, right);
}

void AudioEngine::ResetDspStates()
{
    for (auto& tr : m_tracks)
    {
        tr.eq.Reset();
        tr.reverb.Reset();
        std::fill(tr.echoBufferL.begin(), tr.echoBufferL.end(), 0.0f);
        std::fill(tr.echoBufferR.begin(), tr.echoBufferR.end(), 0.0f);
        tr.echoWriteIndex = 0;
        tr.peakL.store(0.0f);
        tr.peakR.store(0.0f);
    }
    m_masterLimiter.Reset();
    m_masterPeakL.store(0.0f);
    m_masterPeakR.store(0.0f);
    m_polySynth.AllNotesOff();
    m_drumSequencer.StopAll();
}

// ============================================================================
//  Снапшот нот
// ============================================================================
void AudioEngine::RefreshSnapshotLocked(double samplesPerBeat)
{
    if (m_patterns.empty())
    {
        m_noteSnapshotCount = 0;
        m_snapshotLengthBeats = 16.0;
        return;
    }

    int idx = m_activePatternIndex.load();
    if (idx < 0 || idx >= (int)m_patterns.size())
        idx = 0;

    const MidiPattern& pat = m_patterns[(size_t)idx];
    m_snapshotLengthBeats = (pat.lengthBeats > 1.0) ? pat.lengthBeats : 16.0;

    const int64_t patternSamples =
        (int64_t)(std::max)((double)1.0, (double)llround(m_snapshotLengthBeats * samplesPerBeat));

    int count = (int)pat.notes.size();
    if (count > MAX_SNAP_NOTES)
        count = MAX_SNAP_NOTES;

    for (int i = 0; i < count; ++i)
    {
        const MidiNote& note = pat.notes[(size_t)i];
        NoteSnapshotEntry& e = m_noteSnapshot[i];
        e.pitch = note.pitch;
        e.velocity = note.velocity;

        int64_t on = (int64_t)llround(note.startBeat * samplesPerBeat) % patternSamples;
        if (on < 0) on += patternSamples;

        int64_t off = (int64_t)llround((note.startBeat + note.lengthBeats) * samplesPerBeat) % patternSamples;
        if (off < 0) off += patternSamples;

        e.onSample = on;
        e.offSample = off;
    }
    m_noteSnapshotCount = count;
}

// ============================================================================
//  РЕНДЕР (realtime и offline)
// ============================================================================
void AudioEngine::RenderInterleaved(float* out, int frames)
{
    if (!out || frames <= 0)
        return;

    const int rate = m_sampleRate;
    const double bpm = m_bpm.load();
    const double samplesPerBeat = (60.0 / bpm) * (double)rate;
    const bool playing = m_isPlaying.load();

    int64_t loopStart = m_loopStartSample.load();
    int64_t loopEnd = m_loopEndSample.load();
    if (loopEnd <= loopStart + 64)
    {
        loopStart = 0;
        loopEnd = (int64_t)rate * 16;
    }

    int64_t playPos = m_currentSampleIndex.load();
    if (playPos < loopStart || playPos >= loopEnd)
        playPos = loopStart;

    bool anySolo = false;
    for (const auto& tr : m_tracks)
    {
        if (tr.isSoloed) { anySolo = true; break; }
    }

    {
        std::unique_lock<std::mutex> plock(m_patternMutex, std::try_to_lock);
        if (plock.owns_lock())
            RefreshSnapshotLocked(samplesPerBeat);
    }

    const int snapCount = (m_noteSnapshotCount < 0) ? 0
        : (m_noteSnapshotCount > MAX_SNAP_NOTES ? MAX_SNAP_NOTES : m_noteSnapshotCount);
    const int64_t patternSamples =
        (int64_t)(std::max)((double)1.0, (double)llround(m_snapshotLengthBeats * samplesPerBeat));

    int synthIdx = -1;
    int drumIdx = -1;
    for (int i = 0; i < (int)m_tracks.size(); ++i)
    {
        const StemTrack& tr = m_tracks[(size_t)i];
        const bool audible = anySolo ? tr.isSoloed : !tr.isMuted;
        if (!audible)
            continue;
        if (tr.type == TRACK_TYPE_SYNTH && synthIdx < 0)
            synthIdx = i;
        if (tr.type == TRACK_TYPE_DRUM_SEQUENCER && drumIdx < 0)
            drumIdx = i;
    }

    float peakL = 0.0f;
    float peakR = 0.0f;

    for (int i = 0; i < frames; ++i)
    {
        float mixL = 0.0f;
        float mixR = 0.0f;

        for (size_t a = 0; a < m_activeAuditions.size(); )
        {
            if (m_activeAuditions[a].samplesLeft <= 0)
            {
                m_polySynth.NoteOff(m_activeAuditions[a].pitch);
                m_activeAuditions.erase(m_activeAuditions.begin() + (std::ptrdiff_t)a);
            }
            else
            {
                --m_activeAuditions[a].samplesLeft;
                ++a;
            }
        }

        if (playing)
        {
            if (synthIdx >= 0 && snapCount > 0)
            {
                int64_t posInPattern = playPos % patternSamples;
                if (posInPattern < 0)
                    posInPattern += patternSamples;

                for (int n = 0; n < snapCount; ++n)
                {
                    const NoteSnapshotEntry& e = m_noteSnapshot[n];
                    if (e.onSample == posInPattern)
                        m_polySynth.NoteOn(e.pitch, e.velocity);
                    if (e.offSample == posInPattern && e.offSample != e.onSample)
                        m_polySynth.NoteOff(e.pitch);
                }
            }

            for (int t = 0; t < (int)m_tracks.size(); ++t)
            {
                StemTrack& tr = m_tracks[(size_t)t];
                if (tr.type != TRACK_TYPE_AUDIO || tr.audioData.empty())
                    continue;

                const bool audible = anySolo ? tr.isSoloed : !tr.isMuted;
                if (!audible)
                    continue;

                const int64_t clipPos = playPos - tr.clipStartSample;
                if (clipPos < 0)
                    continue;
                if (tr.clipLengthSamples > 0 && clipPos >= tr.clipLengthSamples)
                    continue;

                const int64_t srcFrame = clipPos + tr.clipSourceOffsetSample;
                const int64_t srcFrames = (int64_t)(tr.audioData.size() / 2);
                if (srcFrame < 0 || srcFrame >= srcFrames)
                    continue;

                float l = tr.audioData[(size_t)srcFrame * 2 + 0];
                float r = tr.audioData[(size_t)srcFrame * 2 + 1];
                ProcessTrackDsp(tr, l, r);

                const float panL = (tr.pan > 0.0f) ? (1.0f - tr.pan) : 1.0f;
                const float panR = (tr.pan < 0.0f) ? (1.0f + tr.pan) : 1.0f;
                const float outL = l * tr.volume * panL;
                const float outR = r * tr.volume * panR;

                mixL += outL;
                mixR += outR;

                if (std::fabs(outL) > tr.peakL.load()) tr.peakL.store(std::fabs(outL));
                if (std::fabs(outR) > tr.peakR.load()) tr.peakR.store(std::fabs(outR));
            }

            if (drumIdx >= 0)
            {
                StemTrack& dr = m_tracks[(size_t)drumIdx];
                float dl = 0.0f, drr = 0.0f;
                m_drumSequencer.ProcessAudio(playPos, rate, bpm, dl, drr);
                ProcessTrackDsp(dr, dl, drr);

                const float outL = dl * dr.volume;
                const float outR = drr * dr.volume;
                mixL += outL;
                mixR += outR;

                if (std::fabs(outL) > dr.peakL.load()) dr.peakL.store(std::fabs(outL));
                if (std::fabs(outR) > dr.peakR.load()) dr.peakR.store(std::fabs(outR));
            }

            ++playPos;
            if (playPos >= loopEnd)
            {
                if (m_isLooping.load())
                {
                    playPos = loopStart;
                    m_polySynth.AllNotesOff();
                    m_drumSequencer.StopAll();
                }
                else
                {
                    playPos = loopEnd;
                    m_isPlaying.store(false);
                    m_polySynth.AllNotesOff();
                }
            }
        }

        float sl = 0.0f, sr = 0.0f;
        m_polySynth.ProcessAudio(sl, sr);
        if (synthIdx >= 0 && !m_tracks.empty())
        {
            StemTrack& st = m_tracks[(size_t)synthIdx];
            ProcessTrackDsp(st, sl, sr);
            sl *= st.volume;
            sr *= st.volume;

            if (std::fabs(sl) > st.peakL.load()) st.peakL.store(std::fabs(sl));
            if (std::fabs(sr) > st.peakR.load()) st.peakR.store(std::fabs(sr));
        }
        else
        {
            sl *= 0.9f;
            sr *= 0.9f;
        }
        mixL += sl;
        mixR += sr;

        const float masterGain = m_masterVolume.load();
        mixL *= masterGain;
        mixR *= masterGain;
        m_masterLimiter.ProcessStereo(mixL, mixR);

        out[i * 2 + 0] = mixL;
        out[i * 2 + 1] = mixR;

        if (std::fabs(mixL) > peakL) peakL = std::fabs(mixL);
        if (std::fabs(mixR) > peakR) peakR = std::fabs(mixR);
    }

    m_currentSampleIndex.store(playPos);

    const float decayL = m_masterPeakL.load() * 0.82f;
    const float decayR = m_masterPeakR.load() * 0.82f;
    m_masterPeakL.store((peakL > decayL) ? peakL : decayL);
    m_masterPeakR.store((peakR > decayR) ? peakR : decayR);
}

// ============================================================================
//  AUDIO CALLBACK
// ============================================================================
int AudioEngine::AudioCallback(const void* inputBuffer, void* outputBuffer,
    unsigned long frameCount,
    const void* timeInfo, unsigned long statusFlags)
{
    (void)inputBuffer;
    (void)timeInfo;
    (void)statusFlags;

    float* out = (float*)outputBuffer;
    if (!out || frameCount == 0)
        return paContinue;

    std::unique_lock<std::recursive_mutex> lock(m_audioMutex, std::try_to_lock);
    if (!lock.owns_lock())
    {
        std::memset(out, 0, sizeof(float) * (size_t)frameCount * 2);
        return paContinue;
    }

    if (m_panicRequest.exchange(false))
    {
        m_polySynth.AllNotesOff();
        m_drumSequencer.StopAll();
        m_activeAuditions.clear();
        m_pendingAuditions.clear();
        m_pendingDrumHits.clear();
    }

    for (size_t i = 0; i < m_pendingAuditions.size(); ++i)
    {
        const AuditionEvent& ev = m_pendingAuditions[i];
        m_polySynth.NoteOn(ev.pitch, ev.velocity);
        ActiveAudition aa;
        aa.pitch = ev.pitch;
        aa.samplesLeft = m_sampleRate / 3;
        m_activeAuditions.push_back(aa);
    }
    m_pendingAuditions.clear();

    for (size_t i = 0; i < m_pendingDrumHits.size(); ++i)
        m_drumSequencer.TriggerRow(m_pendingDrumHits[i]);
    m_pendingDrumHits.clear();

    RenderInterleaved(out, (int)frameCount);
    return paContinue;
}