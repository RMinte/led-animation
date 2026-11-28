#include "led_anim_common.h"

/* Slot 5 (Row 2, Col 0): Inward Spiral
 * Continuous cyan/ice-blue comet tracing all 81 cells of the 9x9 matrix along a
 * clockwise inward spiral from top-left (0, 0) into the center (4, 4).
 * Wraps seamlessly from (4, 4) back to (0, 0) so the center 3x3 phosphor tail fades
 * naturally right as the next outer perimeter lap launches from (0, 0). */

static const led_rgb_t DEFAULT_COLOR = {44u, 136u, 255u};

/* Precomputed rank [0..80] of each (y, x) cell along the clockwise inward spiral */
static const uint8_t SPIRAL_RANK[9][9] = {
    { 0u,  1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u},
    {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u,  9u},
    {30u, 55u, 56u, 57u, 58u, 59u, 60u, 39u, 10u},
    {29u, 54u, 71u, 72u, 73u, 74u, 61u, 40u, 11u},
    {28u, 53u, 70u, 79u, 80u, 75u, 62u, 41u, 12u},
    {27u, 52u, 69u, 78u, 77u, 76u, 63u, 42u, 13u},
    {26u, 51u, 68u, 67u, 66u, 65u, 64u, 43u, 14u},
    {25u, 50u, 49u, 48u, 47u, 46u, 45u, 44u, 15u},
    {24u, 23u, 22u, 21u, 20u, 19u, 18u, 17u, 16u}
};

void led_anim_render_inward_spiral(uint32_t elapsed_ms,
                                   const led_anim_params_t *params,
                                   led_frame_9x9_t *out_frame) {
    if (out_frame == NULL) return;

    const led_resolved_params_t rp = led_resolve_params(params, DEFAULT_COLOR);
    const float phase = led_wrap_phase(elapsed_ms, rp.speed, LED_ANIM_PERIOD_INWARD_SPIRAL_MS);
    const float head_pos = phase * 81.0f;

    /* Bright ice-white head ~4 cells, lush cerulean-to-cobalt phosphor tail ~22 cells */
    const float tail_len = 22.0f;

    for (int y = 0; y < LED_MATRIX_HEIGHT; ++y) {
        for (int x = 0; x < LED_MATRIX_WIDTH; ++x) {
            float rank = (float)SPIRAL_RANK[y][x];
            float lag = head_pos - rank;
            if (lag < 0.0f) lag += 81.0f;

            float intensity = 0.0f;
            if (lag < 0.65f) {
                /* Leading edge ramp-in for smooth sub-cell motion */
                intensity = 0.80f + 0.20f * (1.0f - lag / 0.65f);
            } else if (lag <= tail_len) {
                float u = (lag - 0.65f) / (tail_len - 0.65f);
                /* Hold bright ice-white near head (~3.5 cells), then rich cobalt decay */
                if (u < 0.16f) {
                    intensity = 1.0f - 0.12f * (u / 0.16f);
                } else {
                    float t = (u - 0.16f) / 0.84f;
                    intensity = 0.88f * expf(-t * 2.25f) * (1.0f - 0.88f * t);
                }
            } else if (lag > 80.5f) {
                float ahead = 81.0f - lag;
                intensity = (1.0f - ahead / 0.5f) * 0.55f;
            }

            out_frame->pixels[y][x] = led_shade_phosphor(
                intensity, rp.color, rp.brightness, 0.58f, 0.96f);
        }
    }
}
