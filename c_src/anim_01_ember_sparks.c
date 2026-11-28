#include "led_anim_common.h"

/* Slot 1 (Row 0, Col 0): Ember Sparks
 * Periodic deterministic spark ignitions every 240 ms (10 sparks over 2400 ms).
 * Matches HD source: crisp single-dot white ignition (~130 ms) -> brief glowing
 * coral-peach hot coal core (~2x2/3x3) -> localized crimson-vermilion heat ripple
 * with dark breathing space between ember clusters. */

static const led_rgb_t DEFAULT_COLOR = {255u, 58u, 32u};

typedef struct {
    uint8_t x;
    uint8_t y;
    float   phase; /* ignition time in [0, 1) */
} ember_spark_t;

/* 10 spatially balanced spark sites across the 9x9 matrix (240 ms spacing) */
static const ember_spark_t SPARKS[10] = {
    {2u, 4u, 0.0f / 10.0f},
    {6u, 1u, 1.0f / 10.0f},
    {6u, 7u, 2.0f / 10.0f},
    {7u, 5u, 3.0f / 10.0f},
    {5u, 2u, 4.0f / 10.0f},
    {4u, 5u, 5.0f / 10.0f},
    {1u, 2u, 6.0f / 10.0f},
    {2u, 7u, 7.0f / 10.0f},
    {7u, 3u, 8.0f / 10.0f},
    {4u, 1u, 9.0f / 10.0f}
};

void led_anim_render_ember_sparks(uint32_t elapsed_ms,
                                  const led_anim_params_t *params,
                                  led_frame_9x9_t *out_frame) {
    if (out_frame == NULL) return;

    const led_resolved_params_t rp = led_resolve_params(params, DEFAULT_COLOR);
    const float period_s = (float)LED_ANIM_PERIOD_EMBER_SPARKS_MS / 1000.0f;
    const float phase = led_wrap_phase(elapsed_ms, rp.speed, LED_ANIM_PERIOD_EMBER_SPARKS_MS);

    for (int y = 0; y < LED_MATRIX_HEIGHT; ++y) {
        for (int x = 0; x < LED_MATRIX_WIDTH; ++x) {
            float heat = 0.0f;
            float core = 0.0f;

            for (int i = 0; i < 10; ++i) {
                float dp = phase - SPARKS[i].phase;
                if (dp < 0.0f) dp += 1.0f;
                float age_s = dp * period_s;
                if (age_s > 0.92f) continue;

                float dx = (float)x - (float)SPARKS[i].x;
                float dy = (float)y - (float)SPARKS[i].y;
                float dist = sqrtf(dx * dx + dy * dy);

                /* 1) Crisp white spark ignition on seed dot (~130 ms hold) */
                if (dist < 0.1f) {
                    float c = (age_s < 0.13f)
                              ? 1.0f
                              : expf(-(age_s - 0.13f) / 0.17f);
                    if (c > core) core = c;
                }

                /* 2) Brief hot-peach ember coal bloom (r <= 1.45, peaks ~0.20s after ignition) */
                if (dist <= 1.8f && age_s > 0.08f) {
                    float t_bloom = age_s - 0.08f;
                    float env_b = (t_bloom / 0.14f) * expf(1.0f - t_bloom / 0.14f);
                    float spatial = expf(-(dist * dist) / 1.05f);
                    heat += env_b * spatial * 0.92f;
                }

                /* 3) Localized expanding crimson-vermilion wave leaving dark breathing room */
                float wave_age = age_s - 0.06f;
                if (wave_age > 0.0f) {
                    float radius = wave_age * 3.2f;
                    float dr = dist - radius;
                    float ring = expf(-(dr * dr) / 0.56f);
                    float env = expf(-wave_age / 0.28f);
                    heat += ring * env * 0.95f;
                }
            }

            float blended_heat = 1.0f - expf(-heat * 1.18f);
            /* Crisp dark cut keeps unlit background deep black between ember clusters */
            if (blended_heat < 0.055f) blended_heat = 0.0f;

            float intensity = (core > blended_heat) ? core : blended_heat;
            if (core > 0.78f) {
                intensity = 0.90f + 0.10f * core;
            } else {
                intensity = led_clampf(intensity * 0.92f, 0.0f, 0.87f);
            }

            out_frame->pixels[y][x] = led_shade_phosphor(
                intensity, rp.color, rp.brightness, 0.56f, 1.0f);
        }
    }
}
