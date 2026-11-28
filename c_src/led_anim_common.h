#ifndef LED_ANIM_COMMON_H
#define LED_ANIM_COMMON_H

#include "led_anim.h"
#include <math.h>
#include <string.h>

#ifndef LED_PI
#define LED_PI 3.14159265358979323846f
#endif

#ifndef LED_TWO_PI
#define LED_TWO_PI 6.28318530717958647692f
#endif

typedef struct {
    float     speed;
    led_rgb_t color;
    float     brightness;
} led_resolved_params_t;

static inline float led_clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static inline float led_lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

static inline float led_smoothstep(float edge0, float edge1, float x) {
    float t = led_clampf((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

static inline float led_ease_in_out_cubic(float t) {
    t = led_clampf(t, 0.0f, 1.0f);
    if (t < 0.5f) {
        return 4.0f * t * t * t;
    }
    float f = -2.0f * t + 2.0f;
    return 1.0f - 0.5f * f * f * f;
}

static inline float led_wrap_phase(uint32_t elapsed_ms, float speed, uint32_t period_ms) {
    double scaled = (double)elapsed_ms * (double)speed;
    double p = (double)period_ms;
    double mod = fmod(scaled, p);
    if (mod < 0.0) mod += p;
    return (float)(mod / p);
}

static inline led_resolved_params_t led_resolve_params(const led_anim_params_t *params,
                                                       led_rgb_t default_color) {
    led_resolved_params_t rp;
    rp.speed = 1.0f;
    rp.color = default_color;
    rp.brightness = 1.0f;
    if (params != NULL) {
        if (params->speed > 0.0f) {
            rp.speed = params->speed;
        }
        if ((params->primary_color.r | params->primary_color.g | params->primary_color.b) != 0u) {
            rp.color = params->primary_color;
        }
        if (params->brightness >= 0.0f) {
            rp.brightness = led_clampf(params->brightness, 0.0f, 1.0f);
        }
    }
    return rp;
}

static inline uint8_t led_to_u8(float v) {
    if (v <= 0.0f) return 0u;
    if (v >= 255.0f) return 255u;
    return (uint8_t)(v + 0.5f);
}

/* Rank-aware optical LED color ramp matched directly to the HD source video's RGB curves:
 *   - Stage 1 (v <= knee): pure linear-saturation chroma ramp up to full primary intensity.
 *   - Stage 2 (v > knee): dominant channel locks at optical ceiling (~248), middle channel lifts
 *     fastest (natural optical hue shift), and lowest channel rises smoothly so gold stays
 *     creamy champagne (never harsh acid yellow) and peaks soften into pearl white.
 *   - Unlit pixels (intensity <= 0.015f) strictly emit pure black (0, 0, 0). */
static inline led_rgb_t led_shade_phosphor(float intensity,
                                           led_rgb_t primary,
                                           float brightness,
                                           float knee,
                                           float white_mix) {
    led_rgb_t out = {0u, 0u, 0u};
    if (intensity <= 0.015f || brightness <= 0.0f) {
        return out;
    }

    float v = led_clampf(intensity, 0.0f, 1.0f);
    float p[3] = {
        (float)primary.r / 255.0f,
        (float)primary.g / 255.0f,
        (float)primary.b / 255.0f
    };
    float mx = p[0];
    if (p[1] > mx) mx = p[1];
    if (p[2] > mx) mx = p[2];
    if (mx < 1e-5f) return out;
    p[0] /= mx;
    p[1] /= mx;
    p[2] /= mx;

    const float ceiling = 248.0f * brightness;

    if (v <= knee) {
        float g = powf(v / knee, 1.06f);
        out.r = led_to_u8(p[0] * g * ceiling);
        out.g = led_to_u8(p[1] * g * ceiling);
        out.b = led_to_u8(p[2] * g * ceiling);
        return out;
    }

    float u = (v - knee) / (1.0f - knee);
    int ord[3] = {0, 1, 2};
    if (p[ord[0]] > p[ord[1]]) { int t = ord[0]; ord[0] = ord[1]; ord[1] = t; }
    if (p[ord[1]] > p[ord[2]]) { int t = ord[1]; ord[1] = ord[2]; ord[2] = t; }
    if (p[ord[0]] > p[ord[1]]) { int t = ord[0]; ord[0] = ord[1]; ord[1] = t; }

    float c[3];
    c[ord[2]] = 1.0f;
    float u_mid = powf(u, 0.72f) * white_mix;
    c[ord[1]] = p[ord[1]] + (1.0f - p[ord[1]]) * u_mid;
    float u_low = (0.32f * u + 0.68f * powf(u, 1.85f)) * white_mix;
    c[ord[0]] = p[ord[0]] + (1.0f - p[ord[0]]) * u_low;

    out.r = led_to_u8(c[0] * ceiling);
    out.g = led_to_u8(c[1] * ceiling);
    out.b = led_to_u8(c[2] * ceiling);
    return out;
}

static inline void led_clear_frame(led_frame_9x9_t *frame) {
    memset(frame, 0, sizeof(*frame));
}

#endif /* LED_ANIM_COMMON_H */
