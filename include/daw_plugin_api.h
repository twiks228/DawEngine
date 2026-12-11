#pragma once

#include <stdint.h>

#define DAW_PLUGIN_API_VERSION 1

#ifdef __cplusplus
extern "C" {
#endif

    typedef struct DawPluginParamInfo {
        char name[64];
        char label[32];
        float minValue;
        float maxValue;
        float defaultValue;
    } DawPluginParamInfo;

    typedef struct DawPluginInterface {
        uint32_t apiVersion;
        const char* pluginName;
        const char* vendorName;
        uint32_t version;

        void* (*createInstance)(int sampleRate);
        void  (*destroyInstance)(void* instance);
        void  (*processAudio)(void* instance, float* left, float* right, int frameCount);
        int   (*getParamCount)(void* instance);
        void  (*getParamInfo)(void* instance, int index, DawPluginParamInfo* outInfo);
        float (*getParamValue)(void* instance, int index);
        void  (*setParamValue)(void* instance, int index, float value);
    } DawPluginInterface;

#ifdef _WIN32
#define DAW_PLUGIN_EXPORT __declspec(dllexport)
#else
#define DAW_PLUGIN_EXPORT __attribute__((visibility("default")))
#endif

    DAW_PLUGIN_EXPORT DawPluginInterface* DawGetPluginInterface(void);

#ifdef __cplusplus
}
#endif