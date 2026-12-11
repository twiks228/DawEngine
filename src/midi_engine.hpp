#pragma once
#include <vector>
#include <string>
#include <algorithm>

struct MidiNote {
    int pitch = 60;
    double startBeat = 0.0;
    double lengthBeats = 1.0;
    float velocity = 0.85f;
};

class MidiPattern {
public:
    std::string name = "Pattern";
    std::vector<MidiNote> notes;
    double lengthBeats = 16.0;

    MidiPattern() {
        notes.reserve(512);
    }

    void AddNote(int pitch, double startBeat, double lengthBeats = 1.0, float velocity = 0.85f) {
        MidiNote note;
        note.pitch = std::clamp(pitch, 0, 127);
        note.startBeat = std::max(0.0, startBeat);
        note.lengthBeats = std::max(0.03125, lengthBeats);
        note.velocity = std::clamp(velocity, 0.05f, 1.0f);
        notes.push_back(note);
    }

    int FindNoteAt(int pitch, double beat, double toleranceBeat = 0.0) const {
        for (int i = (int)notes.size() - 1; i >= 0; --i) {
            const MidiNote& n = notes[(size_t)i];
            if (n.pitch != pitch) continue;
            const double start = n.startBeat - toleranceBeat;
            const double end = n.startBeat + n.lengthBeats + toleranceBeat;
            if (beat >= start && beat <= end) return i;
        }
        return -1;
    }

    bool RemoveNoteAt(int pitch, double beat, double toleranceBeat = 0.0) {
        const int index = FindNoteAt(pitch, beat, toleranceBeat);
        if (index < 0) return false;
        notes.erase(notes.begin() + index);
        return true;
    }

    void Clear() {
        notes.clear();
    }

    void Quantize(double grid) {
        if (grid <= 0.0) return;
        for (MidiNote& n : notes) {
            n.startBeat = std::max(0.0, std::round(n.startBeat / grid) * grid);
            n.lengthBeats = std::max(grid, std::round(n.lengthBeats / grid) * grid);
        }
    }

    void Transpose(int semitones) {
        for (MidiNote& n : notes) {
            n.pitch = std::clamp(n.pitch + semitones, 0, 127);
        }
    }
};

struct PianoRollState {
    int numKeys = 48;
    int startPitch = 72;       // C5 on top row
    float keyHeight = 12.0f;
    float beatWidth = 44.0f;
    int gridDiv = 4;           // 4 = 1/16 note
    float noteLength = 1.0f;
    double scrollBeat = 0.0;
};