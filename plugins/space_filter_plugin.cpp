#include "daw_plugin_api.h"
#include <cmath>
#include <algorithm>

struct SpaceFilterState {
    float sampleRate = 44100.0f;
    float cutoffHz = 2500.0f;
    float stereoWidth = 1.4f;
    float drive = 1.5f;
    float zL = 0.0f, zR = 0.0f;
};

static void* Create(float sr) {
    auto* s = new SpaceFilterState();
    s->sampleRate = sr;
    return s;
}

static void Destroy(void* instance) {
    delete static_cast<SpaceFilterState*>(instance);
}

static void Process(void* instance, float* left, float* right, uint32_t frames) {
    auto* s = static_cast<SpaceFilterState*>(instance);
    float rc = 1.0f / (2.0f * 3.14159265f * std::max(40.0f, s->cutoffHz));
    float dt = 1.0f / s->sampleRate;
    float alpha = dt / (rc + dt);

    for (uint32_t i = 0; i < frames; ++i) {
        // Фильтрация нижних частот
        s->zL = s->zL + alpha * (left[i] - s->zL);
        s->zR = s->zR + alpha * (right[i] - s->zR);

        // Расширение стереобазы (Mid/Side обработка)
        float mid = (s->zL + s->zR) * 0.5f;
        float side = (s->zL - s->zR) * 0.5f * s->stereoWidth;

        left[i] = std::tanh((mid + side) * s->drive);
        right[i] = std::tanh((mid - side) * s->drive);
    }
}

static int GetParamCount(void*) { return 3; }

static void GetParamInfo(void*, int index, DawPluginParamInfo* info) {
    if (index == 0) *info = { "Filter Cutoff (Hz)", 80.0f, 12000.0f, 2500.0f };
    else if (index == 1) *info = { "Stereo Width", 0.0f, 2.5f, 1.4f };
    else *info = { "Warmth Drive", 1.0f, 4.0f, 1.5f };
}

static float GetParamValue(void* instance, int index) {
    auto* s = static_cast<SpaceFilterState*>(instance);
    if (index == 0) return s->cutoffHz;
    if (index == 1) return s->stereoWidth;
    return s->drive;
}

static void SetParamValue(void* instance, int index, float value) {
    auto* s = static_cast<SpaceFilterState*>(instance);
    if (index == 0) s->cutoffHz = value;
    else if (index == 1) s->stereoWidth = value;
    else if (index == 2) s->drive = value;
}

static const DawPluginInterface g_PluginInfo = {
    DAW_PLUGIN_API_VERSION,
    "Space Filter & Stereo Imager",
    "StudioFX Labs",
    Create, Destroy, Process,
    GetParamCount, GetParamInfo, GetParamValue, SetParamValue
};

DAW_PLUGIN_EXPORT const DawPluginInterface* DawGetPluginInterface() {
    return &g_PluginInfo;
}