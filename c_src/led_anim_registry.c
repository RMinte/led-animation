#include "led_anim.h"
#include <string.h>

static const led_anim_info_t ANIM_REGISTRY[LED_ANIM_COUNT] = {
    {
        LED_ANIM_EMBER_SPARKS,
        "ember_sparks",
        "Ember Sparks",
        0u, 0u,
        LED_ANIM_PERIOD_EMBER_SPARKS_MS,
        {255u, 58u, 32u},
        led_anim_render_ember_sparks
    },
    {
        LED_ANIM_RADIAL_BREATHE,
        "radial_breathe",
        "Radial Breathe",
        0u, 1u,
        LED_ANIM_PERIOD_RADIAL_BREATHE_MS,
        {44u, 136u, 255u},
        led_anim_render_radial_breathe
    },
    {
        LED_ANIM_ORBIT_BLOOM,
        "orbit_bloom",
        "Orbit Bloom",
        1u, 0u,
        LED_ANIM_PERIOD_ORBIT_BLOOM_MS,
        {255u, 114u, 18u},
        led_anim_render_orbit_bloom
    },
    {
        LED_ANIM_HALO_PENDULUM,
        "halo_pendulum",
        "Halo Pendulum",
        1u, 1u,
        LED_ANIM_PERIOD_HALO_PENDULUM_MS,
        {138u, 86u, 255u},
        led_anim_render_halo_pendulum
    },
    {
        LED_ANIM_INWARD_SPIRAL,
        "inward_spiral",
        "Inward Spiral",
        2u, 0u,
        LED_ANIM_PERIOD_INWARD_SPIRAL_MS,
        {44u, 136u, 255u},
        led_anim_render_inward_spiral
    },
    {
        LED_ANIM_HEARTBEAT_ECG,
        "heartbeat_ecg",
        "Heartbeat ECG",
        2u, 1u,
        LED_ANIM_PERIOD_HEARTBEAT_ECG_MS,
        {255u, 110u, 18u},
        led_anim_render_heartbeat_ecg
    },
    {
        LED_ANIM_RIBBON_LOOP,
        "ribbon_loop",
        "Ribbon Loop",
        3u, 0u,
        LED_ANIM_PERIOD_RIBBON_LOOP_MS,
        {138u, 86u, 255u},
        led_anim_render_ribbon_loop
    },
    {
        LED_ANIM_GLIDER_LIFE,
        "glider_life",
        "Glider Life",
        3u, 1u,
        LED_ANIM_PERIOD_GLIDER_LIFE_MS,
        {224u, 82u, 108u},
        led_anim_render_glider_life
    }
};

size_t led_anim_count(void) {
    return (size_t)LED_ANIM_COUNT;
}

const led_anim_info_t *led_anim_get_by_index(size_t index) {
    if (index >= (size_t)LED_ANIM_COUNT) {
        return NULL;
    }
    return &ANIM_REGISTRY[index];
}

const led_anim_info_t *led_anim_get_by_id(const char *id) {
    if (id == NULL) return NULL;
    for (size_t i = 0; i < (size_t)LED_ANIM_COUNT; ++i) {
        if (strcmp(ANIM_REGISTRY[i].id, id) == 0) {
            return &ANIM_REGISTRY[i];
        }
    }
    return NULL;
}

led_anim_params_t led_anim_default_params(led_anim_id_t enum_id) {
    led_anim_params_t p;
    p.speed = 1.0f;
    p.brightness = 1.0f;
    if ((size_t)enum_id < (size_t)LED_ANIM_COUNT) {
        p.primary_color = ANIM_REGISTRY[(size_t)enum_id].default_color;
    } else {
        p.primary_color.r = 255u;
        p.primary_color.g = 255u;
        p.primary_color.b = 255u;
    }
    return p;
}

int led_anim_render_by_index(size_t index,
                             uint32_t elapsed_ms,
                             const led_anim_params_t *params,
                             uint8_t *out_rgb243) {
    if (index >= (size_t)LED_ANIM_COUNT || out_rgb243 == NULL) {
        return -1;
    }
    led_frame_9x9_t frame;
    ANIM_REGISTRY[index].render(elapsed_ms, params, &frame);
    size_t dst = 0;
    for (int y = 0; y < LED_MATRIX_HEIGHT; ++y) {
        for (int x = 0; x < LED_MATRIX_WIDTH; ++x) {
            out_rgb243[dst++] = frame.pixels[y][x].r;
            out_rgb243[dst++] = frame.pixels[y][x].g;
            out_rgb243[dst++] = frame.pixels[y][x].b;
        }
    }
    return 0;
}
