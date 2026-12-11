#pragma once

#include <imgui.h>
#include <imgui_internal.h>
#include <cmath>
#include <string>
#include <algorithm>
#include <functional>
#include <mutex>

#include "midi_engine.hpp"

namespace StudioUI {

    inline void ApplyStudioTheme(int themeIndex) {
        ImGuiStyle& style = ImGui::GetStyle();
        style.WindowRounding = 4.0f;
        style.FrameRounding = 3.0f;
        style.PopupRounding = 4.0f;
        style.ScrollbarRounding = 4.0f;
        style.GrabRounding = 3.0f;
        style.TabRounding = 4.0f;
        style.FrameBorderSize = 1.0f;
        style.ItemSpacing = ImVec2(6, 5);

        ImVec4* colors = style.Colors;

        if (themeIndex == 0) {
            // FL Studio 21 style
            colors[ImGuiCol_WindowBg] = ImVec4(0.12f, 0.13f, 0.15f, 1.00f);
            colors[ImGuiCol_ChildBg] = ImVec4(0.11f, 0.12f, 0.14f, 1.00f);
            colors[ImGuiCol_Header] = ImVec4(0.22f, 0.24f, 0.28f, 1.00f);
            colors[ImGuiCol_HeaderHovered] = ImVec4(0.95f, 0.50f, 0.10f, 0.80f);
            colors[ImGuiCol_HeaderActive] = ImVec4(0.95f, 0.50f, 0.10f, 1.00f);
            colors[ImGuiCol_Button] = ImVec4(0.20f, 0.22f, 0.26f, 1.00f);
            colors[ImGuiCol_ButtonHovered] = ImVec4(0.95f, 0.50f, 0.10f, 1.00f);
            colors[ImGuiCol_ButtonActive] = ImVec4(0.80f, 0.40f, 0.05f, 1.00f);
            colors[ImGuiCol_FrameBg] = ImVec4(0.16f, 0.18f, 0.20f, 1.00f);
            colors[ImGuiCol_SliderGrab] = ImVec4(0.95f, 0.50f, 0.10f, 1.00f);
            colors[ImGuiCol_SliderGrabActive] = ImVec4(1.00f, 0.65f, 0.20f, 1.00f);
            colors[ImGuiCol_Tab] = ImVec4(0.15f, 0.17f, 0.20f, 1.00f);
            colors[ImGuiCol_TabHovered] = ImVec4(0.95f, 0.50f, 0.10f, 0.80f);
            colors[ImGuiCol_TabSelected] = ImVec4(0.26f, 0.29f, 0.34f, 1.00f);
        }
        else if (themeIndex == 1) {
            // Ableton Live 12 style
            colors[ImGuiCol_WindowBg] = ImVec4(0.18f, 0.18f, 0.18f, 1.00f);
            colors[ImGuiCol_ChildBg] = ImVec4(0.16f, 0.16f, 0.16f, 1.00f);
            colors[ImGuiCol_Header] = ImVec4(0.28f, 0.28f, 0.28f, 1.00f);
            colors[ImGuiCol_HeaderHovered] = ImVec4(0.98f, 0.85f, 0.35f, 0.80f);
            colors[ImGuiCol_HeaderActive] = ImVec4(0.98f, 0.85f, 0.35f, 1.00f);
            colors[ImGuiCol_Button] = ImVec4(0.24f, 0.24f, 0.24f, 1.00f);
            colors[ImGuiCol_ButtonHovered] = ImVec4(0.98f, 0.85f, 0.35f, 1.00f);
            colors[ImGuiCol_ButtonActive] = ImVec4(0.85f, 0.72f, 0.25f, 1.00f);
            colors[ImGuiCol_FrameBg] = ImVec4(0.14f, 0.14f, 0.14f, 1.00f);
            colors[ImGuiCol_SliderGrab] = ImVec4(0.98f, 0.85f, 0.35f, 1.00f);
            colors[ImGuiCol_SliderGrabActive] = ImVec4(1.00f, 0.90f, 0.45f, 1.00f);
            colors[ImGuiCol_Tab] = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
            colors[ImGuiCol_TabHovered] = ImVec4(0.98f, 0.85f, 0.35f, 0.80f);
            colors[ImGuiCol_TabSelected] = ImVec4(0.30f, 0.30f, 0.30f, 1.00f);
        }
        else {
            // Reaper-style blue
            colors[ImGuiCol_WindowBg] = ImVec4(0.14f, 0.14f, 0.15f, 1.00f);
            colors[ImGuiCol_ChildBg] = ImVec4(0.12f, 0.12f, 0.13f, 1.00f);
            colors[ImGuiCol_Header] = ImVec4(0.20f, 0.22f, 0.25f, 1.00f);
            colors[ImGuiCol_HeaderHovered] = ImVec4(0.20f, 0.60f, 0.90f, 0.80f);
            colors[ImGuiCol_HeaderActive] = ImVec4(0.20f, 0.60f, 0.90f, 1.00f);
            colors[ImGuiCol_Button] = ImVec4(0.18f, 0.20f, 0.22f, 1.00f);
            colors[ImGuiCol_ButtonHovered] = ImVec4(0.20f, 0.60f, 0.90f, 1.00f);
            colors[ImGuiCol_ButtonActive] = ImVec4(0.15f, 0.45f, 0.75f, 1.00f);
            colors[ImGuiCol_FrameBg] = ImVec4(0.10f, 0.11f, 0.12f, 1.00f);
            colors[ImGuiCol_SliderGrab] = ImVec4(0.20f, 0.60f, 0.90f, 1.00f);
            colors[ImGuiCol_SliderGrabActive] = ImVec4(0.35f, 0.75f, 1.00f, 1.00f);
            colors[ImGuiCol_Tab] = ImVec4(0.16f, 0.18f, 0.20f, 1.00f);
            colors[ImGuiCol_TabHovered] = ImVec4(0.20f, 0.60f, 0.90f, 0.80f);
            colors[ImGuiCol_TabSelected] = ImVec4(0.24f, 0.27f, 0.30f, 1.00f);
        }
    }

    inline bool MixerFader(const char* label, float* pGain,
        ImVec2 size = ImVec2(24, 110)) {
        ImGuiWindow* window = ImGui::GetCurrentWindow();
        if (window->SkipItems) return false;

        ImGuiContext& g = *GImGui;
        const ImGuiID id = window->GetID(label);

        ImVec2 pos = window->DC.CursorPos;
        const ImRect bb(pos, ImVec2(pos.x + size.x, pos.y + size.y));
        ImGui::ItemSize(bb);
        if (!ImGui::ItemAdd(bb, id)) return false;

        bool hovered, held;
        ImGui::ButtonBehavior(bb, id, &hovered, &held);

        bool valueChanged = false;
        if (held) {
            const float dragDelta = -g.IO.MouseDelta.y / size.y * 1.5f;
            *pGain = std::clamp(*pGain + dragDelta, 0.0f, 1.5f);
            valueChanged = true;
        }

        ImDrawList* drawList = window->DrawList;

        const float grooveX = pos.x + size.x * 0.5f;
        drawList->AddRectFilled(ImVec2(grooveX - 2.0f, pos.y),
            ImVec2(grooveX + 2.0f, pos.y + size.y),
            IM_COL32(18, 20, 24, 255), 2.0f);

        const float unityY = pos.y + size.y - (1.0f / 1.5f) * size.y;
        drawList->AddLine(ImVec2(pos.x + 2, unityY),
            ImVec2(pos.x + size.x - 2, unityY),
            IM_COL32(90, 90, 100, 150), 1.0f);

        const float norm = *pGain / 1.5f;
        const float thumbY = pos.y + size.y - norm * size.y;

        ImVec2 thumbP0(pos.x + 2.0f, thumbY - 6.0f);
        ImVec2 thumbP1(pos.x + size.x - 2.0f, thumbY + 6.0f);
        const ImU32 color = held ? IM_COL32(250, 160, 40, 255)
            : (hovered ? IM_COL32(210, 215, 225, 255) : IM_COL32(160, 165, 175, 255));

        drawList->AddRectFilled(thumbP0, thumbP1, color, 2.0f);
        drawList->AddLine(ImVec2(thumbP0.x + 2, thumbY),
            ImVec2(thumbP1.x - 2, thumbY),
            IM_COL32(30, 32, 36, 255), 1.5f);

        return valueChanged;
    }

    inline bool RotaryKnob(const char* label, float* pValue, float vMin, float vMax,
        float radius = 17.0f) {
        ImGuiWindow* window = ImGui::GetCurrentWindow();
        if (window->SkipItems) return false;

        ImGuiContext& g = *GImGui;
        const ImGuiID id = window->GetID(label);
        ImVec2 pos = window->DC.CursorPos;
        ImVec2 size(radius * 2.0f, radius * 2.0f + ImGui::GetTextLineHeightWithSpacing());
        const ImRect bb(pos, ImVec2(pos.x + size.x, pos.y + size.y));

        ImGui::ItemSize(bb);
        if (!ImGui::ItemAdd(bb, id)) return false;

        bool hovered, held;
        ImGui::ButtonBehavior(bb, id, &hovered, &held);

        bool valueChanged = false;
        if (held) {
            float delta = -g.IO.MouseDelta.y * 0.005f * (vMax - vMin);
            if (g.IO.KeyShift) delta *= 0.2f;
            *pValue = std::clamp(*pValue + delta, vMin, vMax);
            valueChanged = true;
        }

        const float angleNorm = (*pValue - vMin) / std::max(0.0001f, vMax - vMin);
        const float angle = 0.75f * (float)DAW_PI + angleNorm * 1.5f * (float)DAW_PI;

        ImDrawList* drawList = window->DrawList;
        ImVec2 center(pos.x + radius, pos.y + radius);

        drawList->AddCircleFilled(center, radius, IM_COL32(30, 32, 36, 255), 32);
        drawList->AddCircle(center, radius,
            hovered ? IM_COL32(245, 145, 30, 255) : IM_COL32(60, 65, 75, 255),
            32, 2.0f);

        ImVec2 indicator(center.x + std::cos(angle) * (radius - 4.0f),
            center.y + std::sin(angle) * (radius - 4.0f));
        drawList->AddLine(center, indicator, IM_COL32(255, 160, 40, 255), 2.5f);

        ImVec2 textPos(pos.x, pos.y + radius * 2.0f + 2.0f);
        drawList->AddText(textPos, IM_COL32(190, 195, 205, 255), label);

        if (hovered) {
            ImGui::SetTooltip("%s: %.2f", label, *pValue);
        }

        return valueChanged;
    }

    inline void DrawEqCurveGraph(float lowGain, float midGain, float highGain,
        ImVec2 size = ImVec2(220, 65)) {
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImVec2 p1(p0.x + size.x, p0.y + size.y);

        drawList->AddRectFilled(p0, p1, IM_COL32(20, 22, 26, 255), 4.0f);
        drawList->AddRect(p0, p1, IM_COL32(50, 55, 65, 255), 4.0f);

        const float midY = p0.y + size.y * 0.5f;
        drawList->AddLine(ImVec2(p0.x, midY), ImVec2(p1.x, midY),
            IM_COL32(60, 65, 75, 180), 1.0f);

        const int pointsCount = 48;
        ImVec2 points[pointsCount];

        for (int i = 0; i < pointsCount; ++i) {
            const float normX = (float)i / (float)(pointsCount - 1);
            float boost = 0.0f;

            if (normX < 0.33f) {
                boost = (lowGain - 1.0f) * (1.0f - normX / 0.33f);
            }
            else if (normX < 0.66f) {
                boost = (midGain - 1.0f) * (1.0f - std::fabs(normX - 0.5f) / 0.16f);
            }
            else {
                boost = (highGain - 1.0f) * ((normX - 0.66f) / 0.34f);
            }

            const float px = p0.x + normX * size.x;
            const float py = midY - boost * (size.y * 0.35f);
            points[i] = ImVec2(px, std::clamp(py, p0.y + 2.0f, p1.y - 2.0f));
        }

        for (int i = 0; i < pointsCount - 1; ++i) {
            drawList->AddLine(points[i], points[i + 1], IM_COL32(250, 150, 30, 255), 2.0f);
        }

        ImGui::Dummy(size);
    }

    inline void StereoPeakMeter(float peakL, float peakR,
        ImVec2 size = ImVec2(18, 110)) {
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImVec2 p1(p0.x + size.x, p0.y + size.y);

        drawList->AddRectFilled(p0, p1, IM_COL32(18, 20, 22, 255), 3.0f);

        const float halfW = (size.x - 3.0f) * 0.5f;

        auto drawBar = [&](float peak, float xOffset) {
            const float h = std::clamp(peak, 0.0f, 1.2f) / 1.2f * size.y;
            ImVec2 barP0(p0.x + xOffset, p1.y - h);
            ImVec2 barP1(p0.x + xOffset + halfW, p1.y);

            ImU32 color = IM_COL32(40, 220, 80, 255);
            if (peak > 0.85f && peak <= 1.0f) color = IM_COL32(240, 200, 30, 255);
            else if (peak > 1.0f) color = IM_COL32(240, 40, 40, 255);

            drawList->AddRectFilled(barP0, barP1, color, 1.0f);
            };

        drawBar(peakL, 1.0f);
        drawBar(peakR, halfW + 2.0f);

        ImGui::Dummy(size);
    }

    inline double SnapBeat(double beat, int gridDiv) {
        if (gridDiv <= 0) return std::max(0.0, beat);
        const double grid = 1.0 / (double)gridDiv;
        return std::max(0.0, std::round(beat / grid) * grid);
    }

    inline ImU32 VelocityColor(float velocity) {
        const float v = std::clamp(velocity, 0.0f, 1.0f);
        const int g = 100 + (int)(110.0f * v);
        return IM_COL32(245, 145, 30, std::clamp(g, 0, 255));
    }

    inline void DrawPianoRollGrid(
        MidiPattern& pattern,
        PianoRollState& state,
        ImVec2 canvasSize,
        double playheadBeat = -1.0,
        const std::function<void(int, float)>& onAudition = nullptr,
        std::mutex* editLock = nullptr) {

        ImGui::PushID(&pattern);

        ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImVec2 p1(p0.x + canvasSize.x, p0.y + canvasSize.y);
        ImGui::InvisibleButton("##pianoroll_grid", canvasSize,
            ImGuiButtonFlags_MouseButtonLeft |
            ImGuiButtonFlags_MouseButtonRight);

        const bool hovered = ImGui::IsItemHovered();
        ImGuiIO& io = ImGui::GetIO();
        ImDrawList* drawList = ImGui::GetWindowDrawList();

        drawList->PushClipRect(p0, p1, true);
        drawList->AddRectFilled(p0, p1, IM_COL32(24, 26, 30, 255));

        const float keyWidth = 58.0f;
        const float gridX0 = p0.x + keyWidth;
        const float keyHeight = std::max(4.0f, state.keyHeight);
        const double beatWidth = std::max(8.0f, state.beatWidth);
        const int rows = std::max(1, state.numKeys);
        const double startBeat = std::max(0.0, state.scrollBeat);
        const double visibleBeats = std::max(0.0, (double)(p1.x - gridX0) / beatWidth);

        const double gridStep = 1.0 / std::max(1, state.gridDiv);
        double firstGrid = std::floor(startBeat / gridStep) * gridStep;

        for (double beat = firstGrid; beat <= startBeat + visibleBeats + 0.0001; beat += gridStep) {
            if (beat < 0.0) continue;

            const float x = gridX0 + (float)((beat - startBeat) * beatWidth);
            if (x < gridX0 - 1.0f) continue;

            const bool isBeat = std::fabs(beat - std::round(beat)) < 0.0001;
            const int beatInt = (int)std::floor(beat + 0.0001);
            const bool isBar = isBeat && (beatInt % 4 == 0);

            const ImU32 color = isBar ? IM_COL32(80, 85, 95, 255)
                : (isBeat ? IM_COL32(52, 57, 65, 255) : IM_COL32(36, 40, 46, 255));

            drawList->AddLine(ImVec2(x, p0.y), ImVec2(x, p1.y),
                color, isBar ? 1.5f : 1.0f);

            if (isBar) {
                char label[16];
                snprintf(label, sizeof(label), "%d", beatInt / 4 + 1);
                drawList->AddText(ImVec2(x + 3, p0.y + 2),
                    IM_COL32(160, 165, 175, 255), label);
            }
        }

        static const char* noteNames[12] = {
            "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
        };
        static const bool isBlackKey[12] = {
            false, true, false, true, false, false, true, false, true, false, true, false
        };

        for (int i = 0; i < rows; ++i) {
            const int pitch = state.startPitch - i;
            if (pitch < 0 || pitch > 127) continue;

            const float y = p0.y + (float)i * keyHeight;
            if (y + keyHeight < p0.y || y > p1.y) continue;

            const int noteIndex = ((pitch % 12) + 12) % 12;
            const bool black = isBlackKey[noteIndex];

            drawList->AddRectFilled(ImVec2(gridX0, y), ImVec2(p1.x, y + keyHeight),
                black ? IM_COL32(20, 22, 25, 255) : IM_COL32(27, 29, 34, 255));
            drawList->AddLine(ImVec2(gridX0, y), ImVec2(p1.x, y),
                IM_COL32(36, 40, 46, 255));

            drawList->AddRectFilled(ImVec2(p0.x, y), ImVec2(gridX0, y + keyHeight),
                black ? IM_COL32(32, 34, 40, 255) : IM_COL32(214, 219, 226, 255));
            drawList->AddRect(ImVec2(p0.x, y), ImVec2(gridX0, y + keyHeight),
                IM_COL32(55, 60, 68, 255));

            char label[16];
            snprintf(label, sizeof(label), "%s%d", noteNames[noteIndex], pitch / 12 - 1);
            drawList->AddText(ImVec2(p0.x + 5, y + 1),
                black ? IM_COL32(190, 195, 205, 255) : IM_COL32(25, 28, 32, 255),
                label);
        }

        for (const MidiNote& note : pattern.notes) {
            const int row = state.startPitch - note.pitch;
            if (row < 0 || row >= rows) continue;

            const float y0 = p0.y + (float)row * keyHeight + 1.0f;
            const float y1 = y0 + keyHeight - 2.0f;
            const float x0 = gridX0 + (float)((note.startBeat - startBeat) * beatWidth);
            const float x1 = x0 + (float)(note.lengthBeats * beatWidth);

            if (x1 < gridX0 || x0 > p1.x) continue;

            const float drawX0 = std::max(x0, gridX0);
            const float drawX1 = std::min(x1, p1.x);

            drawList->AddRectFilled(ImVec2(drawX0, y0), ImVec2(drawX1, y1),
                VelocityColor(note.velocity), 3.0f);
            drawList->AddRect(ImVec2(drawX0, y0), ImVec2(drawX1, y1),
                IM_COL32(255, 205, 120, 190), 3.0f);
        }

        if (playheadBeat >= 0.0) {
            const float x = gridX0 + (float)((playheadBeat - startBeat) * beatWidth);
            if (x >= gridX0 && x <= p1.x) {
                drawList->AddLine(ImVec2(x, p0.y), ImVec2(x, p1.y),
                    IM_COL32(240, 70, 70, 220), 1.5f);
            }
        }

        int mousePitch = state.startPitch - (int)std::floor((io.MousePos.y - p0.y) / keyHeight);
        mousePitch = std::clamp(mousePitch, 0, 127);
        const double mouseBeat = startBeat + (double)(io.MousePos.x - gridX0) / beatWidth;

        const bool overGrid = hovered && io.MousePos.x >= gridX0;
        const bool overKeys = hovered && io.MousePos.x >= p0.x && io.MousePos.x < gridX0;

        auto lockPattern = [&]() {
            return editLock
                ? std::unique_lock<std::mutex>(*editLock)
                : std::unique_lock<std::mutex>();
            };

        auto findNote = [&]() -> int {
            for (int i = (int)pattern.notes.size() - 1; i >= 0; --i) {
                const MidiNote& note = pattern.notes[(size_t)i];
                if (note.pitch != mousePitch) continue;

                const float x0 = gridX0 + (float)((note.startBeat - startBeat) * beatWidth);
                const float x1 = x0 + (float)(note.lengthBeats * beatWidth);

                if (io.MousePos.x >= x0 - 2.0f && io.MousePos.x <= x1 + 2.0f) return i;
            }
            return -1;
            };

        static MidiPattern* dragPattern = nullptr;
        static int dragIndex = -1;
        static int dragMode = 0; // 0 move, 1 resize, 2 velocity
        static ImVec2 dragMouseStart;
        static double dragStartBeat = 0.0;
        static double dragStartLength = 0.0;
        static int dragStartPitch = 0;
        static float dragStartVelocity = 0.0f;

        if (dragPattern != &pattern) {
            dragPattern = &pattern;
            dragIndex = -1;
        }

        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            if (overKeys) {
                if (onAudition) onAudition(mousePitch, 1.0f);
            }
            else if (overGrid) {
                const int noteIndex = findNote();
                if (noteIndex >= 0) {
                    MidiNote& note = pattern.notes[(size_t)noteIndex];
                    const float endX = gridX0 + (float)((note.startBeat + note.lengthBeats - startBeat) * beatWidth);

                    dragIndex = noteIndex;
                    dragMode = io.KeyCtrl ? 2 : ((io.MousePos.x > endX - 6.0f) ? 1 : 0);
                    dragMouseStart = io.MousePos;
                    dragStartBeat = note.startBeat;
                    dragStartLength = note.lengthBeats;
                    dragStartPitch = note.pitch;
                    dragStartVelocity = note.velocity;

                    if (onAudition) onAudition(note.pitch, note.velocity);
                }
                else {
                    const double snappedBeat = SnapBeat(mouseBeat, state.gridDiv);
                    {
                        auto lock = lockPattern();
                        pattern.AddNote(mousePitch, snappedBeat, state.noteLength, 0.85f);
                    }
                    if (onAudition) onAudition(mousePitch, 0.85f);
                }
            }
        }

        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right) && overGrid) {
            const int noteIndex = findNote();
            if (noteIndex >= 0) {
                auto lock = lockPattern();
                pattern.notes.erase(pattern.notes.begin() + noteIndex);
                dragIndex = -1;
            }
        }

        if (dragIndex >= 0 && dragIndex < (int)pattern.notes.size() && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            const float dx = io.MousePos.x - dragMouseStart.x;
            const float dy = io.MousePos.y - dragMouseStart.y;

            auto lock = lockPattern();
            MidiNote& note = pattern.notes[(size_t)dragIndex];

            if (dragMode == 0) {
                const double newStart = SnapBeat(dragStartBeat + dx / beatWidth, state.gridDiv);
                const int pitchDelta = (int)std::round(dy / keyHeight);
                note.startBeat = newStart;
                note.pitch = std::clamp(dragStartPitch - pitchDelta, 0, 127);
            }
            else if (dragMode == 1) {
                const double newLength = SnapBeat(dragStartLength + dx / beatWidth, state.gridDiv);
                note.lengthBeats = std::max(1.0 / std::max(1, state.gridDiv), newLength);
            }
            else {
                note.velocity = std::clamp(dragStartVelocity - dy * 0.01f, 0.05f, 1.0f);
            }
        }
        else if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
            dragIndex = -1;
        }

        if (hovered && io.MouseWheel != 0.0f) {
            if (io.KeyCtrl) {
                state.beatWidth = std::clamp(state.beatWidth * std::pow(1.15f, io.MouseWheel),
                    12.0f, 240.0f);
            }
            else if (overKeys) {
                state.startPitch = std::clamp(state.startPitch + (int)std::round(io.MouseWheel),
                    24, 120);
            }
            else {
                const double step = io.KeyShift ? 4.0 : 1.0;
                state.scrollBeat = std::max(0.0, state.scrollBeat - io.MouseWheel * step);
            }
        }
        if (hovered && io.MouseWheelH != 0.0f) {
            state.scrollBeat = std::max(0.0, state.scrollBeat - io.MouseWheelH);
        }

        drawList->PopClipRect();
        ImGui::PopID();
    }

} // namespace StudioUI