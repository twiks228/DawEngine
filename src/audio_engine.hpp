#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include "dsp_units.hpp"
#include "midi_engine.hpp"

enum TrackType
{
    TRACK_TYPE_AUDIO = 0,
    TRACK_TYPE_SYNTH = 1,
    TRACK_TYPE_DRUM_SEQUENCER = 2
};

static constexpr int MAX_FX_SLOTS = 4;

struct PluginSlot
{
    bool isLoaded = false;
    std::string pluginPath;
    std::string pluginName = "Empty Slot";
    std::string vendor;
    void* dllHandle = nullptr;
    void* pluginInstance = nullptr;
    void* pluginInterface = nullptr;
};

struct StemTrack
{
    StemTrack()
    {
        echoBufferL.assign(96000, 0.0f);
        echoBufferR.assign(96000, 0.0f);
    }

    // std::atomic внутри => нужны ручные копирование/перемещение,
    // иначе std::vector<StemTrack> не компилируется.
    StemTrack(const StemTrack& other) { AssignFrom(other); }
    StemTrack(StemTrack&& other) noexcept { AssignFrom(other); }
    StemTrack& operator=(const StemTrack& other) { if (this != &other) AssignFrom(other); return *this; }
    StemTrack& operator=(StemTrack&& other) noexcept { if (this != &other) AssignFrom(other); return *this; }

    void AssignFrom(const StemTrack& other);

    std::string name = "New Track";
    std::string filePath;
    TrackType type = TRACK_TYPE_AUDIO;
    uint32_t color = 0xFF808080u;

    std::vector<float> audioData;          // interleaved stereo
    int channels = 2;
    int sampleRate = 44100;
    int64_t clipStartSample = 0;
    int64_t clipLengthSamples = 0;
    int64_t clipSourceOffsetSample = 0;

    float volume = 1.0f;
    float pan = 0.0f;
    bool isMuted = false;
    bool isSoloed = false;
    std::atomic<float> peakL{ 0.0f };
    std::atomic<float> peakR{ 0.0f };

    ThreeBandEQ eq;
    float overdriveDrive = 1.0f;
    float echoMix = 0.0f;
    float echoFeedback = 0.35f;
    float echoTimeSec = 0.32f;
    bool  echoPingPong = false;
    float stereoWidth = 1.0f;
    float reverbMix = 0.0f;
    SimpleReverb reverb;

    std::vector<float> echoBufferL;
    std::vector<float> echoBufferR;
    int echoWriteIndex = 0;

    PluginSlot fxSlots[MAX_FX_SLOTS];
};

class AudioEngine
{
public:
    AudioEngine();
    ~AudioEngine();

    bool Initialize();
    void Shutdown();

    void Play();
    void Pause();
    void Stop();
    void TogglePlayPause();
    bool IsPlaying() const { return m_isPlaying.load(); }

    void SetPlaybackPosition(double seconds);
    double GetPlaybackPosition() const;
    double GetTotalDuration();

    void SetBpm(double bpm);
    double GetBpm() const { return m_bpm.load(); }
    void SetLooping(bool looping) { m_isLooping.store(looping); }
    bool IsLooping() const { return m_isLooping.load(); }
    void SetLoopRange(double startSeconds, double endSeconds);
    double GetLoopStartSeconds() const { return (double)m_loopStartSample.load() / (double)m_sampleRate; }
    double GetLoopEndSeconds() const { return (double)m_loopEndSample.load() / (double)m_sampleRate; }

    int GetSampleRate() const { return m_sampleRate; }

    void LoadWavToNewTrack(const std::string& filePath);
    void AddEmptySynthTrack();
    void AddDrumSequencerTrack();
    void GenerateDemoBandStems();

    void DeleteTrack(int index);
    void DuplicateTrack(int index);
    void MoveTrackUp(int index);
    void MoveTrackDown(int index);
    void SetClipStartSeconds(int index, double seconds);
    void SetClipLengthSeconds(int index, double seconds);

    bool SaveProjectFile(const std::string& filePath);
    bool LoadProjectFile(const std::string& filePath);
    bool ExportMasterMixToWav(const std::string& filePath);

    void ScanAvailablePlugins();
    bool LoadPluginToSlot(int trackIndex, int slotIndex, const std::string& dllPath);
    void UnloadPluginFromSlot(int trackIndex, int slotIndex);

    void AuditionNote(int pitch, float velocity);
    void AuditionDrum(int row, float velocity);

    int AddPattern(const std::string& name);
    void DuplicateActivePattern();
    void DeletePattern(int index);
    void SetActivePatternIndex(int index);
    int GetActivePatternIndex() const { return m_activePatternIndex.load(); }
    MidiPattern& GetActivePattern();

    void ResetDspStates();

    int AudioCallback(const void* inputBuffer, void* outputBuffer,
        unsigned long frameCount,
        const void* timeInfo, unsigned long statusFlags);

    // -------- данные, к которым обращается UI --------
    std::recursive_mutex m_audioMutex;
    std::mutex           m_patternMutex;
    std::vector<StemTrack>  m_tracks;
    std::vector<std::string> m_discoveredPlugins;
    std::vector<MidiPattern> m_patterns;
    std::atomic<int>   m_activePatternIndex{ 0 };
    std::atomic<float> m_masterVolume{ 0.85f };
    std::atomic<float> m_masterPeakL{ 0.0f };
    std::atomic<float> m_masterPeakR{ 0.0f };
    MasterLimiter m_masterLimiter;
    StepSequencer m_drumSequencer;
    PolySynth     m_polySynth;
    PianoRollState m_pianoRollState;

private:
    struct NoteSnapshotEntry
    {
        int pitch = 60;
        float velocity = 0.8f;
        int64_t onSample = -1;
        int64_t offSample = -1;
    };
    struct AuditionEvent { int pitch = 60; float velocity = 0.8f; };
    struct ActiveAudition { int pitch = 60; int samplesLeft = 0; };

    void ProcessTrackDsp(StemTrack& track, float& left, float& right);
    void ApplyPluginChain(StemTrack& track, float& left, float& right);
    void RenderInterleaved(float* out, int frames);
    void RefreshSnapshotLocked(double samplesPerBeat);

    void* m_paStream = nullptr;
    bool  m_paInitialized = false;
    int   m_sampleRate = 44100;
    int   m_bufferFrames = 256;

    std::atomic<bool>    m_isPlaying{ false };
    std::atomic<int64_t> m_currentSampleIndex{ 0 };
    std::atomic<double>  m_bpm{ 128.0 };
    std::atomic<bool>    m_isLooping{ true };
    std::atomic<int64_t> m_loopStartSample{ 0 };
    std::atomic<int64_t> m_loopEndSample{ 44100 * 16 };
    std::atomic<bool>    m_panicRequest{ false };

    static constexpr int MAX_SNAP_NOTES = 512;
    NoteSnapshotEntry m_noteSnapshot[MAX_SNAP_NOTES];
    int    m_noteSnapshotCount = 0;
    double m_snapshotLengthBeats = 16.0;

    std::vector<AuditionEvent>  m_pendingAuditions;
    std::vector<ActiveAudition> m_activeAuditions;
    std::vector<int>            m_pendingDrumHits;
};