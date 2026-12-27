#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PNDX_RETRO_API_VERSION 1

#define PNDX_RETRO_DEVICE_NONE   0
#define PNDX_RETRO_DEVICE_JOYPAD 1

#define PNDX_RETRO_ENVIRONMENT_SET_ROTATION               1
#define PNDX_RETRO_ENVIRONMENT_GET_OVERSCAN               2
#define PNDX_RETRO_ENVIRONMENT_GET_CAN_DUPE               3
#define PNDX_RETRO_ENVIRONMENT_SET_MESSAGE                6
#define PNDX_RETRO_ENVIRONMENT_SHUTDOWN                   7
#define PNDX_RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY       9
#define PNDX_RETRO_ENVIRONMENT_SET_PIXEL_FORMAT           10
#define PNDX_RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS      11
#define PNDX_RETRO_ENVIRONMENT_GET_VARIABLE               15
#define PNDX_RETRO_ENVIRONMENT_SET_VARIABLES              16
#define PNDX_RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE        17
#define PNDX_RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME        18
#define PNDX_RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY         31
#define PNDX_RETRO_ENVIRONMENT_SET_GEOMETRY               37

enum pndx_retro_pixel_format {
    PNDX_RETRO_PIXEL_FORMAT_0RGB1555 = 0,
    PNDX_RETRO_PIXEL_FORMAT_XRGB8888 = 1,
    PNDX_RETRO_PIXEL_FORMAT_RGB565   = 2
};

struct pndx_retro_system_info {
    const char* library_name;
    const char* library_version;
    const char* valid_extensions;
    bool need_fullpath;
    bool block_extract;
};

struct pndx_retro_game_geometry {
    unsigned base_width;
    unsigned base_height;
    unsigned max_width;
    unsigned max_height;
    float aspect_ratio;
};

struct pndx_retro_system_timing {
    double fps;
    double sample_rate;
};

struct pndx_retro_system_av_info {
    struct pndx_retro_game_geometry geometry;
    struct pndx_retro_system_timing timing;
};

struct pndx_retro_game_info {
    const char* path;
    const void* data;
    size_t size;
    const char* meta;
};

typedef bool (*pndx_retro_environment_t)(unsigned cmd, void* data);
typedef void (*pndx_retro_video_refresh_t)(const void* data, unsigned width, unsigned height, size_t pitch);
typedef void (*pndx_retro_audio_sample_t)(int16_t left, int16_t right);
typedef size_t (*pndx_retro_audio_sample_batch_t)(const int16_t* data, size_t frames);
typedef void (*pndx_retro_input_poll_t)(void);
typedef int16_t (*pndx_retro_input_state_t)(unsigned port, unsigned device, unsigned index, unsigned id);

#ifdef __cplusplus
}
#endif
