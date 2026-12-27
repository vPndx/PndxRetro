#include "../src/emulation/LibretroTypes.hpp"

#include <stdint.h>
#include <string.h>

#if defined(_WIN32)
#define PNDX_EXPORT __declspec(dllexport)
#else
#define PNDX_EXPORT __attribute__((visibility("default")))
#endif

static pndx_retro_environment_t g_env_cb = NULL;
static pndx_retro_video_refresh_t g_video_cb = NULL;
static pndx_retro_audio_sample_t g_audio_cb = NULL;
static pndx_retro_audio_sample_batch_t g_audio_batch_cb = NULL;
static pndx_retro_input_poll_t g_input_poll_cb = NULL;
static pndx_retro_input_state_t g_input_state_cb = NULL;

static uint32_t g_framebuffer[64 * 64];
static uint32_t g_frame_counter = 0;
static uint8_t g_save_ram[16];

PNDX_EXPORT unsigned retro_api_version(void) {
    return PNDX_RETRO_API_VERSION;
}

PNDX_EXPORT void retro_set_environment(pndx_retro_environment_t cb) { g_env_cb = cb; }
PNDX_EXPORT void retro_set_video_refresh(pndx_retro_video_refresh_t cb) { g_video_cb = cb; }
PNDX_EXPORT void retro_set_audio_sample(pndx_retro_audio_sample_t cb) { g_audio_cb = cb; }
PNDX_EXPORT void retro_set_audio_sample_batch(pndx_retro_audio_sample_batch_t cb) { g_audio_batch_cb = cb; }
PNDX_EXPORT void retro_set_input_poll(pndx_retro_input_poll_t cb) { g_input_poll_cb = cb; }
PNDX_EXPORT void retro_set_input_state(pndx_retro_input_state_t cb) { g_input_state_cb = cb; }

PNDX_EXPORT void retro_get_system_info(struct pndx_retro_system_info* info) {
    memset(info, 0, sizeof(*info));
    info->library_name = "PNDX Test Core";
    info->library_version = "0.2.0";
    info->valid_extensions = "nes|sfc";
    info->need_fullpath = false;
    info->block_extract = false;
}

PNDX_EXPORT void retro_get_system_av_info(struct pndx_retro_system_av_info* info) {
    memset(info, 0, sizeof(*info));
    info->geometry.base_width = 64;
    info->geometry.base_height = 64;
    info->geometry.max_width = 64;
    info->geometry.max_height = 64;
    info->geometry.aspect_ratio = 1.0f;
    info->timing.fps = 60.0;
    info->timing.sample_rate = 44100.0;
}

PNDX_EXPORT void retro_init(void) {
    g_frame_counter = 0;
    memset(g_save_ram, 0, sizeof(g_save_ram));
}

PNDX_EXPORT void retro_deinit(void) {}

PNDX_EXPORT bool retro_load_game(const struct pndx_retro_game_info* game) {
    if (!game || !game->data || game->size == 0) {
        return false;
    }
    if (g_env_cb) {
        enum pndx_retro_pixel_format fmt = PNDX_RETRO_PIXEL_FORMAT_XRGB8888;
        g_env_cb(PNDX_RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &fmt);
    }
    g_frame_counter = 0;
    return true;
}

PNDX_EXPORT void retro_unload_game(void) {}

PNDX_EXPORT void retro_reset(void) {
    g_frame_counter = 0;
}

PNDX_EXPORT void retro_run(void) {
    if (g_input_poll_cb) {
        g_input_poll_cb();
    }
    int16_t pressed = g_input_state_cb ? g_input_state_cb(0, PNDX_RETRO_DEVICE_JOYPAD, 0, 0) : 0;
    ++g_frame_counter;
    g_save_ram[0] = (uint8_t)(g_frame_counter & 0xFFu);

    uint32_t color = pressed ? 0x0000D1FFu : 0x00FF9F1Cu;
    for (size_t i = 0; i < 64 * 64; ++i) {
        g_framebuffer[i] = color;
    }
    if (g_video_cb) {
        g_video_cb(g_framebuffer, 64, 64, 64 * sizeof(uint32_t));
    }
    if (g_audio_batch_cb) {
        int16_t samples[4] = {100, -100, 200, -200};
        g_audio_batch_cb(samples, 2);
    }
}

PNDX_EXPORT size_t retro_serialize_size(void) {
    return sizeof(uint32_t);
}

PNDX_EXPORT bool retro_serialize(void* data, size_t size) {
    if (!data || size < sizeof(uint32_t)) return false;
    memcpy(data, &g_frame_counter, sizeof(uint32_t));
    return true;
}

PNDX_EXPORT bool retro_unserialize(const void* data, size_t size) {
    if (!data || size < sizeof(uint32_t)) return false;
    memcpy(&g_frame_counter, data, sizeof(uint32_t));
    return true;
}

PNDX_EXPORT void* retro_get_memory_data(unsigned id) {
    if (id == PNDX_RETRO_MEMORY_SAVE_RAM) {
        return g_save_ram;
    }
    return NULL;
}

PNDX_EXPORT size_t retro_get_memory_size(unsigned id) {
    if (id == PNDX_RETRO_MEMORY_SAVE_RAM) {
        return sizeof(g_save_ram);
    }
    return 0;
}

PNDX_EXPORT void retro_set_controller_port_device(unsigned port, unsigned device) {
    (void)port;
    (void)device;
}
