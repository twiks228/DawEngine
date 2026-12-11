#include "daw_plugin_api.h"
#include <cmath>
#include <algorithm>

struct BitcrusherState {
    float sampleRate = 44100.0f;
    float downsampling = 4.0f;
    float bitDepth = 8.0f;
    float mix = 0.75f;
    float holdL = 0.0f, holdR = 0.0f;
    int counter = 0;
};

static void* Create(float sr) {
    auto* s = new BitcrusherState();
    s->sampleRate = sr;
    return s;
}

static void Destroy(void* instance) {
    delete static_cast<BitcrusherState*>(instance);
}

static void Process(void* instance, float* left, float* right, uint32_t frames) {
    auto* s = static_cast<BitcrusherState*>(instance);
    int step = std::max(1, static_cast<int>(s->downsampling));
    float levels = std::pow(2.0f, s->bitDepth);

    for (uint32_t i = 0; i < frames; ++i) {
        if (s->counter % step == 0) {
            s->holdL = std::round(left[i] * levels) / levels;
            s->holdR = std::round(right[i] * levels) / levels;
        }
        s->counter++;
        left[i] = left[i] * (1.0f - s->mix) + s->holdL * s->mix;
        right[i] = right[i] * (1.0f - s->mix) + s->holdR * s->mix;
    }
}

static int GetParamCount(void*) { return 3; }

static void GetParamInfo(void*, int index, DawPluginParamInfo* info) {
    if (index == 0) *info = { "Sample Crush", 1.0f, 32.0f, 4.0f };
    else if (index == 1) *info = { "Bit Depth", 2.0f, 16.0f, 8.0f };
    else *info = { "Dry / Wet Mix", 0.0f, 1.0f, 0.75f };
}

static float GetParamValue(void* instance, int index) {
    auto* s = static_cast<BitcrusherState*>(instance);
    if (index == 0) return s->downsampling;
    if (index == 1) return s->bitDepth;
    return s->mix;
}

static void SetParamValue(void* instance, int index, float value) {
    auto* s = static_cast<BitcrusherState*>(instance);
    if (index == 0) s->downsampling = value;
    else if (index == 1) s->bitDepth = value;
    else if (index == 2) s->mix = value;
}

static const DawPluginInterface g_PluginInfo = {
    DAW_PLUGIN_API_VERSION,
    "Retro 8-Bit Crusher PRO",
    "StudioFX Labs",
    Create, Destroy, Process,
    GetParamCount, GetParamInfo, GetParamValue, SetParamValue
};

DAW_PLUGIN_EXPORT const DawPluginInterface* DawGetPluginInterface() {
    return &g_PluginInfo;
}