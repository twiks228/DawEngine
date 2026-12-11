#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "imgui.h"
#include "imgui_internal.h"

#include "audio_engine.hpp"
#include "ui_widgets.hpp"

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
#  include <commdlg.h>
#  pragma comment(lib, "comdlg32.lib")
#endif

// ============================================================================
//  СОСТОЯНИЕ РАБОЧЕЙ ОБЛАСТИ
// ============================================================================
struct StudioWorkspaceState
{
    int   currentTheme = 0;
    int   activeBottomTab = 0;
    int   selectedTrackIndex = 0;
    int   selectedSlotIndex = 0;

    int   snapGridMode = 0;        // 0 = Bar, 1 = Beat, 2 = 1/16, 3 = Off
    float timelineZoom = 60.0f;    // пикселей на секунду
    double timelineScrollSec = 0.0;
    float trackHeight = 74.0f;

    int    clipDragMode = -1;      // -1 нет, 0 move, 1 left edge, 2 right edge
    double dragStartClipSec = 0.0;
    double dragStartClipLen = 0.0;
    float  dragStartMouseX = 0.0f;

    bool   scrubbing = false;
    bool   loopSelecting = false;
    double loopStartSec = -1.0;
    double loopEndSec = -1.0;
};

// ============================================================================
//  ХЕЛПЕРЫ
// ============================================================================
inline double SnapSeconds(double seconds, double bpm, int mode)
{
    if (bpm < 1.0)
        bpm = 120.0;

    const double beat = 60.0 / bpm;
    double grid = 0.0;

    switch (mode)
    {
    case 0: grid = beat * 4.0; break;   // Bar
    case 1: grid = beat;       break;   // Beat
    case 2: grid = beat * 0.25; break;  // 1/16
    default: return seconds;            // Off
    }

    if (grid < 0.0001)
        return seconds;

    return std::round(seconds / grid) * grid;
}

inline const char* TrackTypeName(TrackType type)
{
    switch (type)
    {
    case TRACK_TYPE_SYNTH:          return "SYNTH";
    case TRACK_TYPE_DRUM_SEQUENCER: return "DRUM RACK";
    default:                        return "AUDIO";
    }
}

inline int TrackSampleRate(const StemTrack& tr)
{
    return (tr.sampleRate > 0) ? tr.sampleRate : 44100;
}

// ============================================================================
//  ДИАЛОГИ ФАЙЛОВ
// ============================================================================
namespace StudioUI
{
    inline bool FileDialog(bool save, const char* filter, const char* defExt,
        const char* defName, std::string& outPath)
    {
#ifdef _WIN32
        char buffer[MAX_PATH] = {};
        if (defName && defName[0])
        {
            strncpy_s(buffer, sizeof(buffer), defName, _TRUNCATE);
        }

        OPENFILENAMEA ofn = {};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = GetActiveWindow();
        ofn.lpstrFilter = filter;
        ofn.lpstrFile = buffer;
        ofn.nMaxFile = MAX_PATH;
        ofn.lpstrDefExt = defExt;
        ofn.Flags = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR |
            (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);

        const BOOL ok = save ? GetSaveFileNameA(&ofn) : GetOpenFileNameA(&ofn);
        if (!ok)
            return false;

        outPath = buffer;
        return true;
#else
        (void)save; (void)filter; (void)defExt; (void)defName; (void)outPath;
        return false;
#endif
    }

    inline bool OpenWavDialog(std::string& outPath)
    {
        return FileDialog(false, "WAV Audio (*.wav)\0*.wav\0All Files (*.*)\0*.*\0", "wav", nullptr, outPath);
    }

    inline bool OpenDllDialog(std::string& outPath)
    {
        return FileDialog(false, "VST/DAW Plugin (*.dll)\0*.dll\0All Files (*.*)\0*.*\0", "dll", nullptr, outPath);
    }

    inline bool OpenProjectDialog(std::string& outPath)
    {
        return FileDialog(false, "DAW Project (*.dawproj)\0*.dawproj\0All Files (*.*)\0*.*\0", "dawproj", nullptr, outPath);
    }

    inline bool SaveWavDialog(std::string& outPath)
    {
        return FileDialog(true, "WAV Audio (*.wav)\0*.wav\0", "wav", "Master_Mixdown.wav", outPath);
    }

    inline bool SaveProjectDialog(std::string& outPath)
    {
        return FileDialog(true, "DAW Project (*.dawproj)\0*.dawproj\0", "dawproj", "Project.dawproj", outPath);
    }
}

// ============================================================================
//  ВЕРХНИЙ ТУЛБАР
// ============================================================================
inline void DrawTopToolbar(AudioEngine& engine, StudioWorkspaceState& st)
{
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(7, 5));

    if (ImGui::Button("|<"))
        engine.Stop();

    ImGui::SameLine();
    if (ImGui::Button(engine.IsPlaying() ? "PAUSE" : "PLAY", ImVec2(72, 0)))
        engine.TogglePlayPause();

    ImGui::SameLine();
    const bool loopOn = engine.IsLooping();
    if (loopOn)
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.60f, 0.33f, 1.0f));
    if (ImGui::Button("LOOP"))
        engine.SetLooping(!loopOn);
    if (loopOn)
        ImGui::PopStyleColor();

    ImGui::SameLine();
    float bpm = (float)engine.GetBpm();
    ImGui::SetNextItemWidth(84);
    if (ImGui::DragFloat("##bpm", &bpm, 0.25f, 40.0f, 300.0f, "%.2f BPM"))
        engine.SetBpm((double)bpm);

    // ---- позиция в барах / битах / 16-х ----
    const double posSec = engine.GetPlaybackPosition();
    const double beatsPerSec = engine.GetBpm() / 60.0;
    const double beats = (posSec > 0.0) ? posSec * beatsPerSec : 0.0;

    const int bar = (int)std::floor(beats / 4.0);
    const int beat = ((int)std::floor(beats)) % 4;
    const int sixteenth = (int)std::floor((beats - std::floor(beats)) * 4.0);
    const int minutes = (int)(posSec / 60.0);
    const double seconds = posSec - (double)minutes * 60.0;

    ImGui::SameLine();
    ImGui::TextColored(ImVec4(1.0f, 0.72f, 0.25f, 1.0f),
        "BAR %03d : %d . %d   %02d:%06.3f",
        bar + 1, beat + 1, sixteenth + 1, minutes, seconds);

    // ---- снап ----
    static const char* kSnapItems[] = { "Snap: Bar", "Snap: Beat", "Snap: 1/16", "Snap: Off" };
    ImGui::SameLine();
    ImGui::SetNextItemWidth(120);
    ImGui::Combo("##snap", &st.snapGridMode, kSnapItems, IM_ARRAYSIZE(kSnapItems));

    // ---- зум ----
    ImGui::SameLine();
    if (ImGui::Button("-##zoom"))
        st.timelineZoom = (std::max)(8.0f, st.timelineZoom * 0.85f);
    ImGui::SameLine();
    if (ImGui::Button("+##zoom"))
        st.timelineZoom = (std::min)(480.0f, st.timelineZoom / 0.85f);

    // ---- треки ----
    ImGui::SameLine();
    if (ImGui::Button("+WAV"))
    {
        std::string path;
        if (StudioUI::OpenWavDialog(path))
            engine.LoadWavToNewTrack(path);
    }
    ImGui::SameLine();
    if (ImGui::Button("+SYNTH"))
        engine.AddEmptySynthTrack();
    ImGui::SameLine();
    if (ImGui::Button("+DRUM"))
        engine.AddDrumSequencerTrack();
    ImGui::SameLine();
    if (ImGui::Button("DEMO"))
        engine.GenerateDemoBandStems();

    // ---- проект ----
    ImGui::SameLine();
    if (ImGui::Button("SAVE"))
    {
        std::string path;
        if (StudioUI::SaveProjectDialog(path))
            engine.SaveProjectFile(path);
    }
    ImGui::SameLine();
    if (ImGui::Button("OPEN"))
    {
        std::string path;
        if (StudioUI::OpenProjectDialog(path))
            engine.LoadProjectFile(path);
    }
    ImGui::SameLine();
    if (ImGui::Button("EXPORT"))
    {
        std::string path;
        if (StudioUI::SaveWavDialog(path))
            engine.ExportMasterMixToWav(path);
    }

    // ---- тема ----
    static const char* kThemes[] =
    {
        "FL Studio 21 Dark Orange",
        "Ableton Live 12 Slate",
        "Reaper 7 Classic Pro"
    };
    ImGui::SameLine();
    ImGui::SetNextItemWidth(200);
    if (ImGui::Combo("##theme", &st.currentTheme, kThemes, IM_ARRAYSIZE(kThemes)))
        StudioUI::ApplyStudioTheme(st.currentTheme);

    ImGui::PopStyleVar();
}

// ============================================================================
//  ЛЕВЫЙ БРАУЗЕР
// ============================================================================
inline void DrawLeftBrowserPanel(AudioEngine& engine, StudioWorkspaceState& st)
{
    ImGui::TextColored(ImVec4(1.0f, 0.72f, 0.25f, 1.0f), "PROJECT PATTERNS");
    ImGui::Separator();

    if (ImGui::Button("+ Pattern"))
    {
        const int idx = engine.AddPattern(std::string());
        engine.SetActivePatternIndex(idx);
    }
    ImGui::SameLine();
    if (ImGui::Button("Dup"))
        engine.DuplicateActivePattern();
    ImGui::SameLine();
    if (ImGui::Button("Del"))
        engine.DeletePattern(engine.GetActivePatternIndex());

    const int active = engine.GetActivePatternIndex();
    for (int i = 0; i < (int)engine.m_patterns.size(); ++i)
    {
        char label[160];
        snprintf(label, sizeof(label), "%02d  %s", i + 1, engine.m_patterns[(size_t)i].name.c_str());
        if (ImGui::Selectable(label, active == i))
            engine.SetActivePatternIndex(i);
    }

    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.45f, 0.85f, 1.0f, 1.0f), "SAMPLES / STEMS");
    ImGui::Separator();

    for (int i = 0; i < (int)engine.m_tracks.size(); ++i)
    {
        const StemTrack& tr = engine.m_tracks[(size_t)i];
        char label[200];
        snprintf(label, sizeof(label), "[%s] %s", TrackTypeName(tr.type), tr.name.c_str());
        if (ImGui::Selectable(label, st.selectedTrackIndex == i))
            st.selectedTrackIndex = i;
    }

    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.65f, 1.0f, 0.55f, 1.0f), "PLUGINS (.DLL SDK)");
    ImGui::Separator();

    if (ImGui::Button("Rescan Plugins"))
        engine.ScanAvailablePlugins();
    if (ImGui::Button("Browse Custom .DLL..."))
    {
        std::string path;
        if (StudioUI::OpenDllDialog(path))
            engine.LoadPluginToSlot(st.selectedTrackIndex, st.selectedSlotIndex, path);
    }

    ImGui::BeginChild("##PluginList", ImVec2(0, 110), true);
    for (const auto& pluginPath : engine.m_discoveredPlugins)
    {
        const std::string fileName = std::filesystem::path(pluginPath).filename().string();
        if (ImGui::Selectable(fileName.c_str()))
            engine.LoadPluginToSlot(st.selectedTrackIndex, st.selectedSlotIndex, pluginPath);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", pluginPath.c_str());
    }
    if (engine.m_discoveredPlugins.empty())
        ImGui::TextDisabled("No plugins found");
    ImGui::EndChild();

    ImGui::Spacing();
    ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.55f, 1.0f), "PROJECT FILE");
    ImGui::Separator();

    if (ImGui::Button("Save Project"))
    {
        std::string path;
        if (StudioUI::SaveProjectDialog(path))
            engine.SaveProjectFile(path);
    }
    if (ImGui::Button("Open Project"))
    {
        std::string path;
        if (StudioUI::OpenProjectDialog(path))
            engine.LoadProjectFile(path);
    }
    if (ImGui::Button("Export Master WAV"))
    {
        std::string path;
        if (StudioUI::SaveWavDialog(path))
            engine.ExportMasterMixToWav(path);
    }
}

// ============================================================================
//  WAVEFORM ВНУТРИ КЛИПА
// ============================================================================
inline void DrawClipWaveform(const StemTrack& tr, ImVec2 p0, ImVec2 p1, ImU32 color)
{
    if (tr.audioData.size() < 2)
        return;

    const float width = p1.x - p0.x;
    if (width < 2.0f)
        return;

    const int64_t totalFrames = (int64_t)(tr.audioData.size() / 2);
    if (totalFrames <= 0)
        return;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float midY = (p0.y + p1.y) * 0.5f;
    const float halfH = (p1.y - p0.y) * 0.44f;

    dl->PushClipRect(p0, p1, true);
    for (float x = p0.x; x < p1.x; x += 2.0f)
    {
        const double u = (double)(x - p0.x) / (double)width;
        int64_t frame = tr.clipSourceOffsetSample + (int64_t)(u * (double)tr.clipLengthSamples);
        if (frame < 0 || frame >= totalFrames)
            continue;

        const float l = tr.audioData[(size_t)frame * 2 + 0];
        const float r = tr.audioData[(size_t)frame * 2 + 1];
        const float amp = (std::max)(std::fabs(l), std::fabs(r));
        const float h = amp * halfH;

        dl->AddLine(ImVec2(x, midY - h), ImVec2(x, midY + h), color, 1.0f);
    }
    dl->PopClipRect();
}

// ============================================================================
//  PLAYLIST TIMELINE
// ============================================================================
inline void DrawPlaylistTimeline(AudioEngine& engine, StudioWorkspaceState& st)
{
    const float headerW = 195.0f;
    const float rulerH = 26.0f;
    const double bpm = engine.GetBpm();

    if (st.selectedTrackIndex >= (int)engine.m_tracks.size())
        st.selectedTrackIndex = (int)engine.m_tracks.size() - 1;
    if (st.selectedTrackIndex < 0)
        st.selectedTrackIndex = 0;

    ImGui::BeginChild("##ArrangementRoot", ImVec2(0, 0), false,
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    const ImVec2 canvasPos = ImGui::GetCursorScreenPos();
    ImVec2 canvasSize = ImGui::GetContentRegionAvail();
    if (canvasSize.x < 120.0f) canvasSize.x = 120.0f;
    if (canvasSize.y < 120.0f) canvasSize.y = 120.0f;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 canvasEnd(canvasPos.x + canvasSize.x, canvasPos.y + canvasSize.y);
    dl->AddRectFilled(canvasPos, canvasEnd, IM_COL32(22, 24, 28, 255));

    const float clipAreaX = canvasPos.x + headerW;
    const float clipAreaY = canvasPos.y + rulerH;
    const float clipAreaW = canvasSize.x - headerW;
    const float clipAreaH = canvasSize.y - rulerH;

    if (clipAreaW < 20.0f || clipAreaH < 20.0f)
    {
        ImGui::EndChild();
        return;
    }

    const double pxPerSec = (double)st.timelineZoom;
    const double secStart = st.timelineScrollSec;
    const double visibleSec = (double)clipAreaW / pxPerSec;
    const double secEnd = secStart + visibleSec;

    const double barSec = (60.0 / bpm) * 4.0;
    const double beatSec = 60.0 / bpm;

    // ---------- сетка ----------
    dl->PushClipRect(ImVec2(clipAreaX, canvasPos.y), canvasEnd, true);

    const int firstBar = (int)std::floor(secStart / barSec);
    for (int b = firstBar; ; ++b)
    {
        const double barTime = (double)b * barSec;
        const float x = clipAreaX + (float)((barTime - secStart) * pxPerSec);
        if (x > canvasEnd.x)
            break;
        if (x < clipAreaX - 2.0f)
            continue;

        dl->AddLine(ImVec2(x, canvasPos.y), ImVec2(x, canvasEnd.y), IM_COL32(70, 76, 86, 255), 1.0f);

        char label[16];
        snprintf(label, sizeof(label), "%d", b + 1);
        dl->AddText(ImVec2(x + 4.0f, canvasPos.y + 5.0f), IM_COL32(190, 196, 205, 255), label);

        for (int k = 1; k < 4; ++k)
        {
            const float bx = clipAreaX + (float)((barTime + (double)k * beatSec - secStart) * pxPerSec);
            if (bx < clipAreaX || bx > canvasEnd.x)
                continue;
            dl->AddLine(ImVec2(bx, clipAreaY), ImVec2(bx, canvasEnd.y), IM_COL32(46, 50, 58, 255), 1.0f);
        }
    }

    // ---------- loop-регион ----------
    const double loopA = engine.GetLoopStartSeconds();
    const double loopB = engine.GetLoopEndSeconds();
    if (loopB > loopA)
    {
        const float x0 = clipAreaX + (float)((loopA - secStart) * pxPerSec);
        const float x1 = clipAreaX + (float)((loopB - secStart) * pxPerSec);
        if (x1 > clipAreaX && x0 < canvasEnd.x)
        {
            const ImU32 col = engine.IsLooping() ? IM_COL32(60, 150, 90, 90) : IM_COL32(90, 90, 96, 60);
            dl->AddRectFilled(ImVec2((std::max)(x0, clipAreaX), canvasPos.y),
                ImVec2((std::min)(x1, canvasEnd.x), canvasPos.y + rulerH), col);
        }
    }

    // ---------- клипы ----------
    const float trackH = st.trackHeight;
    for (int i = 0; i < (int)engine.m_tracks.size(); ++i)
    {
        const StemTrack& tr = engine.m_tracks[(size_t)i];
        const float rowY = clipAreaY + (float)i * trackH;
        if (rowY > canvasEnd.y)
            break;

        const float rowBottom = (std::min)(rowY + trackH - 2.0f, canvasEnd.y);
        dl->AddLine(ImVec2(canvasPos.x, rowBottom), ImVec2(canvasEnd.x, rowBottom),
            IM_COL32(38, 41, 47, 255), 1.0f);

        const double clipStartSec = (double)tr.clipStartSample / (double)engine.GetSampleRate();
        const double clipLenSec = (double)tr.clipLengthSamples / (double)engine.GetSampleRate();
        if (clipLenSec <= 0.0)
            continue;

        const float x0 = clipAreaX + (float)((clipStartSec - secStart) * pxPerSec);
        const float x1 = clipAreaX + (float)((clipStartSec + clipLenSec - secStart) * pxPerSec);
        if (x1 < clipAreaX || x0 > canvasEnd.x)
            continue;

        const ImVec2 p0((std::max)(x0, clipAreaX), rowY + 5.0f);
        const ImVec2 p1((std::min)(x1, canvasEnd.x), rowY + trackH - 9.0f);

        const ImU32 base = tr.color;
        dl->AddRectFilled(p0, p1, base, 4.0f);
        dl->AddRect(p0, p1, IM_COL32(255, 255, 255, 60), 4.0f);

        // waveform
        DrawClipWaveform(tr, p0, p1, IM_COL32(15, 17, 20, 170));

        // имя клипа
        dl->PushClipRect(p0, p1, true);
        dl->AddText(ImVec2(p0.x + 6.0f, p0.y + 3.0f), IM_COL32(255, 255, 255, 220), tr.name.c_str());
        dl->PopClipRect();

        // маркеры краёв для resize
        dl->AddRectFilled(ImVec2(p0.x, p0.y), ImVec2(p0.x + 3.0f, p1.y), IM_COL32(255, 255, 255, 90));
        dl->AddRectFilled(ImVec2(p1.x - 3.0f, p0.y), ImVec2(p1.x, p1.y), IM_COL32(255, 255, 255, 90));
    }

    // ---------- плейхед ----------
    const double playheadSec = engine.GetPlaybackPosition();
    const float phX = clipAreaX + (float)((playheadSec - secStart) * pxPerSec);
    if (phX >= clipAreaX && phX <= canvasEnd.x)
    {
        dl->AddLine(ImVec2(phX, canvasPos.y), ImVec2(phX, canvasEnd.y), IM_COL32(255, 140, 40, 255), 1.5f);
        dl->AddTriangleFilled(ImVec2(phX - 6.0f, canvasPos.y),
            ImVec2(phX + 6.0f, canvasPos.y),
            ImVec2(phX, canvasPos.y + 10.0f),
            IM_COL32(255, 140, 40, 255));
    }
    dl->PopClipRect();

    // ---------- ввод: линейка ----------
    const ImVec2 mouse = ImGui::GetIO().MousePos;

    ImGui::SetCursorScreenPos(ImVec2(clipAreaX, canvasPos.y));
    ImGui::InvisibleButton("##RulerInput", ImVec2(clipAreaW, rulerH),
        ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);

    if (ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left))
    {
        const double t = secStart + (double)(mouse.x - clipAreaX) / pxPerSec;
        engine.SetPlaybackPosition((std::max)(0.0, t));
    }

    if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
    {
        st.loopSelecting = true;
        st.loopStartSec = secStart + (double)(mouse.x - clipAreaX) / pxPerSec;
        st.loopEndSec = st.loopStartSec;
    }
    if (st.loopSelecting && ImGui::IsMouseDown(ImGuiMouseButton_Right))
    {
        st.loopEndSec = secStart + (double)(mouse.x - clipAreaX) / pxPerSec;
    }
    if (st.loopSelecting && ImGui::IsMouseReleased(ImGuiMouseButton_Right))
    {
        st.loopSelecting = false;
        if (st.loopStartSec >= 0.0 && st.loopEndSec > st.loopStartSec + 0.02)
            engine.SetLoopRange(st.loopStartSec, st.loopEndSec);
    }

    // ---------- ввод: клипы ----------
    ImGui::SetCursorScreenPos(ImVec2(clipAreaX, clipAreaY));
    ImGui::InvisibleButton("##ClipArea", ImVec2(clipAreaW, clipAreaH),
        ImGuiButtonFlags_MouseButtonLeft);

    const bool clipHovered = ImGui::IsItemHovered();

    int hoveredTrack = -1;
    if (clipHovered)
    {
        const int idx = (int)((mouse.y - clipAreaY) / trackH);
        if (idx >= 0 && idx < (int)engine.m_tracks.size())
            hoveredTrack = idx;
    }

    if (ImGui::IsItemClicked(ImGuiMouseButton_Left) && hoveredTrack >= 0)
    {
        const StemTrack& tr = engine.m_tracks[(size_t)hoveredTrack];
        st.selectedTrackIndex = hoveredTrack;

        const double mouseSec = secStart + (double)(mouse.x - clipAreaX) / pxPerSec;
        const double clipStartSec = (double)tr.clipStartSample / (double)engine.GetSampleRate();
        const double clipLenSec = (double)tr.clipLengthSamples / (double)engine.GetSampleRate();
        const double edgeSec = 6.0 / pxPerSec;

        if (mouseSec >= clipStartSec - edgeSec && mouseSec <= clipStartSec + edgeSec)
            st.clipDragMode = 1;
        else if (mouseSec >= clipStartSec + clipLenSec - edgeSec &&
            mouseSec <= clipStartSec + clipLenSec + edgeSec)
            st.clipDragMode = 2;
        else if (mouseSec >= clipStartSec && mouseSec <= clipStartSec + clipLenSec)
            st.clipDragMode = 0;
        else
            st.clipDragMode = -1;

        st.dragStartClipSec = clipStartSec;
        st.dragStartClipLen = clipLenSec;
        st.dragStartMouseX = mouse.x;
    }

    if (st.clipDragMode >= 0 &&
        ImGui::IsMouseDown(ImGuiMouseButton_Left) &&
        st.selectedTrackIndex >= 0 &&
        st.selectedTrackIndex < (int)engine.m_tracks.size())
    {
        const double deltaSec = (double)(mouse.x - st.dragStartMouseX) / pxPerSec;

        if (st.clipDragMode == 0)
        {
            double newStart = SnapSeconds(st.dragStartClipSec + deltaSec, bpm, st.snapGridMode);
            if (newStart < 0.0) newStart = 0.0;
            engine.SetClipStartSeconds(st.selectedTrackIndex, newStart);
        }
        else if (st.clipDragMode == 1)
        {
            const double oldEnd = st.dragStartClipSec + st.dragStartClipLen;
            double newStart = SnapSeconds(st.dragStartClipSec + deltaSec, bpm, st.snapGridMode);
            if (newStart < 0.0) newStart = 0.0;
            if (newStart > oldEnd - 0.05) newStart = oldEnd - 0.05;
            engine.SetClipStartSeconds(st.selectedTrackIndex, newStart);
            engine.SetClipLengthSeconds(st.selectedTrackIndex, oldEnd - newStart);
        }
        else
        {
            double newLen = SnapSeconds(st.dragStartClipLen + deltaSec, bpm, st.snapGridMode);
            if (newLen < 0.05) newLen = 0.05;
            engine.SetClipLengthSeconds(st.selectedTrackIndex, newLen);
        }
    }

    if (ImGui::IsMouseReleased(ImGuiMouseButton_Left))
        st.clipDragMode = -1;

    // ---------- заголовки треков (кнопки) ----------
    for (int i = 0; i < (int)engine.m_tracks.size(); ++i)
    {
        const float rowY = clipAreaY + (float)i * trackH;
        if (rowY > canvasEnd.y)
            break;

        StemTrack& tr = engine.m_tracks[(size_t)i];
        const bool selected = (st.selectedTrackIndex == i);

        dl->AddRectFilled(ImVec2(canvasPos.x, rowY), ImVec2(canvasPos.x + headerW, rowY + trackH - 2.0f),
            selected ? IM_COL32(50, 58, 72, 255) : IM_COL32(32, 35, 41, 255));
        dl->AddRectFilled(ImVec2(canvasPos.x, rowY), ImVec2(canvasPos.x + 4.0f, rowY + trackH - 2.0f), tr.color);

        ImGui::PushID(i);

        ImGui::SetCursorScreenPos(ImVec2(canvasPos.x + 10.0f, rowY + 5.0f));
        ImGui::TextColored(ImVec4(0.92f, 0.94f, 0.98f, 1.0f), "%.18s", tr.name.c_str());

        ImGui::SetCursorScreenPos(ImVec2(canvasPos.x + 10.0f, rowY + 26.0f));
        if (tr.isMuted)
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.30f, 0.25f, 1.0f));
        if (ImGui::Button("M", ImVec2(24, 20)))
            tr.isMuted = !tr.isMuted;
        if (tr.isMuted)
            ImGui::PopStyleColor();

        ImGui::SameLine();
        if (tr.isSoloed)
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.65f, 0.95f, 1.0f));
        if (ImGui::Button("S", ImVec2(24, 20)))
            tr.isSoloed = !tr.isSoloed;
        if (tr.isSoloed)
            ImGui::PopStyleColor();

        ImGui::SameLine();
        float vol = tr.volume;
        ImGui::SetNextItemWidth(70.0f);
        if (ImGui::SliderFloat("##vol", &vol, 0.0f, 1.5f, "%.2f"))
            tr.volume = vol;

        // ---- структурные операции: сразу выходим из цикла ----
        bool structuralChange = false;

        ImGui::SetCursorScreenPos(ImVec2(canvasPos.x + 10.0f, rowY + 50.0f));
        if (ImGui::Button("UP", ImVec2(28, 18)))
        {
            engine.MoveTrackUp(i);
            structuralChange = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("DN", ImVec2(28, 18)))
        {
            engine.MoveTrackDown(i);
            structuralChange = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("DUP", ImVec2(34, 18)))
        {
            engine.DuplicateTrack(i);
            structuralChange = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("X", ImVec2(22, 18)))
        {
            engine.DeleteTrack(i);
            structuralChange = true;
        }

        ImGui::PopID();

        if (structuralChange)
        {
            // tr больше не валиден - любые обращения к нему запрещены.
            if (st.selectedTrackIndex >= (int)engine.m_tracks.size())
                st.selectedTrackIndex = (int)engine.m_tracks.size() - 1;
            if (st.selectedTrackIndex < 0)
                st.selectedTrackIndex = 0;
            break;
        }
    }

    // ---------- зум / скролл колесом ----------
    if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows))
    {
        const ImGuiIO& io = ImGui::GetIO();
        if (io.MouseWheel != 0.0f)
        {
            if (io.KeyCtrl)
            {
                st.timelineZoom = (std::max)(8.0f, (std::min)(480.0f,
                    st.timelineZoom * (io.MouseWheel > 0.0f ? 1.12f : 0.89f)));
            }
            else if (io.KeyShift)
            {
                st.timelineScrollSec -= (double)io.MouseWheel * 0.25;
                if (st.timelineScrollSec < 0.0)
                    st.timelineScrollSec = 0.0;
            }
        }
    }

    ImGui::EndChild();
}

// ============================================================================
//  НИЖНЯЯ ЗОНА: MIXER / PIANO ROLL / STEP RACK
// ============================================================================
inline void DrawBottomDockedTabs(AudioEngine& engine, StudioWorkspaceState& st)
{
    if (!ImGui::BeginTabBar("##BottomDockedTabs", ImGuiTabBarFlags_FittingPolicyScroll))
        return;

    // ---------------------------------------------------------------- MIXER
    if (ImGui::BeginTabItem("MIXER CONSOLE"))
    {
        st.activeBottomTab = 0;

        ImGui::BeginChild("##MixerScroll", ImVec2(0, -1), false, ImGuiWindowFlags_HorizontalScrollbar);

        for (int i = 0; i < (int)engine.m_tracks.size(); ++i)
        {
            StemTrack& tr = engine.m_tracks[(size_t)i];
            ImGui::PushID(1000 + i);

            ImGui::BeginGroup();
            ImGui::TextColored(ImVec4(0.90f, 0.93f, 0.98f, 1.0f), "%.12s", tr.name.c_str());
            ImGui::TextDisabled("%s", TrackTypeName(tr.type));

            if (ImGui::Button(tr.isMuted ? "M ON" : "M OFF", ImVec2(62, 18)))
                tr.isMuted = !tr.isMuted;
            if (ImGui::Button(tr.isSoloed ? "S ON" : "S OFF", ImVec2(62, 18)))
                tr.isSoloed = !tr.isSoloed;

            StudioUI::MixerFader("##Fader", &tr.volume, ImVec2(24, 96));
            ImGui::SameLine(0.0f, 4.0f);
            StudioUI::StereoPeakMeter(tr.peakL.load(), tr.peakR.load(), ImVec2(14, 96));

            ImGui::SetNextItemWidth(62);
            ImGui::SliderFloat("##Pan", &tr.pan, -1.0f, 1.0f, "%.2f");

            ImGui::EndGroup();
            ImGui::PopID();

            if (i + 1 < (int)engine.m_tracks.size())
                ImGui::SameLine();
        }

        // ---- мастер ----
        ImGui::SameLine();
        ImGui::BeginGroup();
        ImGui::TextColored(ImVec4(1.0f, 0.72f, 0.25f, 1.0f), "MASTER");

        bool limiterOn = engine.m_masterLimiter.enabled;
        if (ImGui::Checkbox("Limiter", &limiterOn))
            engine.m_masterLimiter.enabled = limiterOn;

        float masterGain = engine.m_masterVolume.load();
        StudioUI::MixerFader("##MasterFader", &masterGain, ImVec2(24, 96));
        engine.m_masterVolume.store(masterGain);

        ImGui::SameLine(0.0f, 4.0f);
        StudioUI::StereoPeakMeter(engine.m_masterPeakL.load(), engine.m_masterPeakR.load(), ImVec2(14, 96));

        ImGui::TextDisabled("GR %.1f dB", (double)engine.m_masterLimiter.GetGainReduction());
        ImGui::EndGroup();

        ImGui::EndChild();
        ImGui::EndTabItem();
    }

    // ----------------------------------------------------------- PIANO ROLL
    if (ImGui::BeginTabItem("PIANO ROLL"))
    {
        st.activeBottomTab = 1;

        MidiPattern& pattern = engine.GetActivePattern();
        const double playheadBeat = engine.GetPlaybackPosition() * (engine.GetBpm() / 60.0);

        ImGui::TextColored(ImVec4(1.0f, 0.72f, 0.25f, 1.0f), "%s", pattern.name.c_str());
        ImGui::SameLine();
        ImGui::TextDisabled("| Notes: %d | Length: %.1f beats",
            (int)pattern.notes.size(), pattern.lengthBeats);

        ImVec2 canvas = ImGui::GetContentRegionAvail();
        if (canvas.y < 120.0f)
            canvas.y = 120.0f;

        StudioUI::DrawPianoRollGrid(
            pattern,
            engine.m_pianoRollState,
            canvas,
            playheadBeat,
            [&engine](int pitch, float velocity) { engine.AuditionNote(pitch, velocity); },
            &engine.m_patternMutex);

        ImGui::EndTabItem();
    }

    // ------------------------------------------------------------- STEP RACK
    if (ImGui::BeginTabItem("STEP RACK"))
    {
        st.activeBottomTab = 2;

        StepSequencer& seq = engine.m_drumSequencer;

        static const char* kPresets[] = { "House Beat", "Trap 808", "Breakbeat", "Techno", "Hip-Hop" };
        ImGui::SetNextItemWidth(170);
        int preset = seq.currentPreset;
        if (ImGui::Combo("##Preset", &preset, kPresets, IM_ARRAYSIZE(kPresets)))
            seq.SetPreset(preset);

        ImGui::SameLine();
        if (ImGui::Button("Clear Steps"))
        {
            for (int r = 0; r < StepSequencer::ROWS; ++r)
                for (int s = 0; s < StepSequencer::STEPS; ++s)
                    seq.steps[r][s] = false;
        }

        ImGui::SameLine();
        ImGui::SetNextItemWidth(150);
        ImGui::SliderFloat("Swing", &seq.swing, 0.0f, 0.60f, "%.2f");

        static const char* kRowNames[StepSequencer::ROWS] =
        {
            "KICK DRUM", "SNARE PRO", "CLOSED HAT", "OPEN HI-HAT", "CLAP"
        };

        for (int r = 0; r < StepSequencer::ROWS; ++r)
        {
            ImGui::PushID(2000 + r);

            ImGui::TextColored(ImVec4(0.85f, 0.88f, 0.94f, 1.0f), "%s", kRowNames[r]);
            ImGui::SameLine(130.0f);

            for (int s = 0; s < StepSequencer::STEPS; ++s)
            {
                ImGui::PushID(s);

                const bool on = seq.steps[r][s];
                if (on)
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.95f, 0.55f, 0.15f, 1.0f));

                if (ImGui::Button("##Step", ImVec2(22, 22)))
                {
                    seq.steps[r][s] = !on;
                    if (!on)
                        engine.AuditionDrum(r, seq.velocities[r][s]);
                }

                if (on)
                    ImGui::PopStyleColor();

                ImGui::PopID();

                if (s + 1 < StepSequencer::STEPS)
                    ImGui::SameLine(0.0f, ((s % 4) == 3) ? 9.0f : 3.0f);
            }

            ImGui::SameLine();
            ImGui::SetNextItemWidth(110);
            ImGui::SliderFloat("##RowVol", &seq.rowVolume[r], 0.0f, 1.5f, "Vol %.2f");

            ImGui::PopID();
        }

        ImGui::EndTabItem();
    }

    ImGui::EndTabBar();
}

// ============================================================================
//  ПРАВЫЙ ИНСПЕКТОР: DSP + INSERT FX
// ============================================================================
inline void DrawRightInspectorRack(AudioEngine& engine, StudioWorkspaceState& st)
{
    if (engine.m_tracks.empty())
    {
        ImGui::TextDisabled("No tracks yet");
        return;
    }

    if (st.selectedTrackIndex < 0 || st.selectedTrackIndex >= (int)engine.m_tracks.size())
        st.selectedTrackIndex = 0;

    StemTrack& tr = engine.m_tracks[(size_t)st.selectedTrackIndex];

    ImGui::TextColored(ImVec4(1.0f, 0.72f, 0.25f, 1.0f), "%s", tr.name.c_str());
    ImGui::TextDisabled("%s | %d Hz", TrackTypeName(tr.type), TrackSampleRate(tr));
    ImGui::Separator();

    // ------------------------------------------------------------- EQ
    if (ImGui::CollapsingHeader("3-BAND PARAMETRIC EQ", ImGuiTreeNodeFlags_DefaultOpen))
    {
        StudioUI::DrawEqCurveGraph(tr.eq.lowGain, tr.eq.midGain, tr.eq.highGain,
            ImVec2(ImGui::GetContentRegionAvail().x, 84.0f));

        ImGui::SliderFloat("Low", &tr.eq.lowGain, -18.0f, 18.0f, "%.1f dB");
        ImGui::SliderFloat("Mid", &tr.eq.midGain, -18.0f, 18.0f, "%.1f dB");
        ImGui::SliderFloat("High", &tr.eq.highGain, -18.0f, 18.0f, "%.1f dB");
    }

    // ------------------------------------------------------- SATURATOR
    if (ImGui::CollapsingHeader("SATURATOR / OVERDRIVE", ImGuiTreeNodeFlags_DefaultOpen))
    {
        StudioUI::RotaryKnob("Drive", &tr.overdriveDrive, 1.0f, 8.0f, 17.0f);
    }

    // ------------------------------------------------------------ ECHO
    if (ImGui::CollapsingHeader("STEREO ECHO / PING-PONG", ImGuiTreeNodeFlags_DefaultOpen))
    {
        StudioUI::RotaryKnob("Mix", &tr.echoMix, 0.0f, 1.0f, 17.0f);
        ImGui::SameLine();
        StudioUI::RotaryKnob("Fbk", &tr.echoFeedback, 0.0f, 0.92f, 17.0f);
        ImGui::SameLine();
        StudioUI::RotaryKnob("Time", &tr.echoTimeSec, 0.02f, 1.2f, 17.0f);
        ImGui::Checkbox("Ping-Pong", &tr.echoPingPong);
    }

    // ------------------------------------------------- STEREO / REVERB
    if (ImGui::CollapsingHeader("STEREO WIDTH / REVERB", ImGuiTreeNodeFlags_DefaultOpen))
    {
        StudioUI::RotaryKnob("Width", &tr.stereoWidth, 0.0f, 2.0f, 17.0f);
        ImGui::SameLine();
        StudioUI::RotaryKnob("Rev Mix", &tr.reverbMix, 0.0f, 1.0f, 17.0f);
        ImGui::SameLine();
        StudioUI::RotaryKnob("Room", &tr.reverb.roomSize, 0.0f, 0.98f, 17.0f);
        StudioUI::RotaryKnob("Damp", &tr.reverb.damping, 0.0f, 0.98f, 17.0f);
    }

    // ------------------------------------------------------ MASTER LIMITER
    if (ImGui::CollapsingHeader("MASTER LIMITER"))
    {
        bool enabled = engine.m_masterLimiter.enabled;
        if (ImGui::Checkbox("Enabled", &enabled))
            engine.m_masterLimiter.enabled = enabled;

        ImGui::SliderFloat("Ceiling", &engine.m_masterLimiter.ceiling, 0.50f, 1.0f, "%.3f");
        ImGui::Text("Gain Reduction: %.2f dB", (double)engine.m_masterLimiter.GetGainReduction());
    }

    // -------------------------------------------------------- INSERT FX
    if (ImGui::CollapsingHeader("INSERT FX SLOTS", ImGuiTreeNodeFlags_DefaultOpen))
    {
        for (int s = 0; s < MAX_FX_SLOTS; ++s)
        {
            PluginSlot& slot = tr.fxSlots[s];
            ImGui::PushID(3000 + s);

            ImGui::TextDisabled("SLOT %d", s + 1);
            ImGui::SameLine();

            if (!slot.isLoaded)
            {
                if (ImGui::Button("+ Load Plugin (.DLL)", ImVec2(-1.0f, 22.0f)))
                {
                    st.selectedSlotIndex = s;
                    ImGui::OpenPopup("##PluginLoader");
                }

                if (ImGui::BeginPopup("##PluginLoader"))
                {
                    ImGui::TextDisabled("Detected plugins");
                    ImGui::Separator();

                    if (engine.m_discoveredPlugins.empty())
                        ImGui::TextDisabled("Nothing found - run Rescan");

                    for (const auto& pluginPath : engine.m_discoveredPlugins)
                    {
                        const std::string fileName = std::filesystem::path(pluginPath).filename().string();
                        if (ImGui::Selectable(fileName.c_str()))
                        {
                            engine.LoadPluginToSlot(st.selectedTrackIndex, s, pluginPath);
                            ImGui::CloseCurrentPopup();
                        }
                    }

                    ImGui::Separator();
                    if (ImGui::Selectable("Browse Custom .DLL..."))
                    {
                        std::string customPath;
                        if (StudioUI::OpenDllDialog(customPath))
                            engine.LoadPluginToSlot(st.selectedTrackIndex, s, customPath);
                        ImGui::CloseCurrentPopup();
                    }

                    ImGui::EndPopup();
                }
            }
            else
            {
                ImGui::TextColored(ImVec4(0.55f, 0.95f, 0.65f, 1.0f), "%s", slot.pluginName.c_str());
                ImGui::SameLine();
                if (ImGui::Button("Unload"))
                    engine.UnloadPluginFromSlot(st.selectedTrackIndex, s);

#ifdef DAW_PLUGIN_API_VERSION
                DawPluginInterface* iface = (DawPluginInterface*)slot.pluginInterface;
                void* instance = slot.pluginInstance;
                if (iface && instance && iface->getParamCount)
                {
                    const int paramCount = iface->getParamCount(instance);
                    for (int p = 0; p < paramCount && p < 8; ++p)
                    {
                        DawPluginParamInfo info;
                        memset(&info, 0, sizeof(info));
                        if (!iface->getParamInfo)
                            break;
                        iface->getParamInfo(instance, p, &info);

                        float value = iface->getParamValue ? iface->getParamValue(instance, p) : 0.0f;

                        ImGui::PushID(4000 + p);
                        if (ImGui::SliderFloat(info.name ? info.name : "Param", &value,
                            info.minValue, info.maxValue))
                        {
                            if (iface->setParamValue)
                                iface->setParamValue(instance, p, value);
                        }
                        ImGui::PopID();
                    }
                }
#else
                ImGui::TextDisabled("daw_plugin_api.h not found");
#endif
            }

            ImGui::Separator();
            ImGui::PopID();
        }
    }
}

// ============================================================================
//  АЛИАСЫ (main.cpp вызывает StudioUI::...)
// ============================================================================
namespace StudioUI
{
    using ::DrawTopToolbar;
    using ::DrawLeftBrowserPanel;
    using ::DrawPlaylistTimeline;
    using ::DrawBottomDockedTabs;
    using ::DrawRightInspectorRack;
}