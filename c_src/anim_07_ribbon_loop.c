#include "led_anim_common.h"

/* Slot 7 (Row 3, Col 0): Ribbon Loop
 * Symmetric cubic Bezier awareness-ribbon loop from (0,8) -> crosses (4,6) ->
 * right arc (8,2) -> top (4,0) -> left arc (0,2) -> crosses (4,6) -> (8,8),
 * smoothly ping-ponging over 3000 ms.
 * Matches HD source: a rich glowing violet ribbon tail glides back and forth along
 * the curve while a crisp pearlescent white-lilac synaptic pulse races forward
 * along the active tail segment every ~125 ms (24 pulses per 3000 ms cycle). */

static const led_rgb_t DEFAULT_COLOR = {138u, 86u, 255u};

static void ribbon_point(float u, float *ox, float *oy) {
    const float inv = 1.0f - u;
    const float b0 = inv * inv * inv;
    const float b1 = 3.0f * inv * inv * u;
    const float b2 = 3.0f * inv * u * u;
    const float b3 = u * u * u;

    *ox = b0 * 0.0f + b1 * 20.8f + b2 * (-12.8f) + b3 * 8.0f;
    *oy = b0 * 8.0f + b1 * (-2.67f) + b2 * (-2.67f) + b3 * 8.0f;
}

static float ribbon_u_at_phase(float phase) {
    return 0.5f - 0.5f * cosf(LED_TWO_PI * phase);
}

void led_anim_render_ribbon_loop(uint32_t elapsed_ms,
                                 const led_anim_params_t *params,
                                 led_frame_9x9_t *out_frame) {
    if (out_frame == NULL) return;

    const led_resolved_params_t rp = led_resolve_params(params, DEFAULT_COLOR);
    const float phase = led_wrap_phase(elapsed_ms, rp.speed, LED_ANIM_PERIOD_RIBBON_LOOP_MS);

    float grid[LED_MATRIX_HEIGHT][LED_MATRIX_WIDTH];
    memset(grid, 0, sizeof(grid));

    /* Fast synaptic spark zips along the active tail segment 24 times per 3000 ms (= 125 ms/pulse) */
    const float pulse_frac = fmodf(phase * 24.0f, 1.0f); /* 0 = rear of active segment, 1 = leading head */
    const int trail_steps = 44;
    const float dphase = 0.0052f; /* covers ~680 ms ribbon tail */
    const float pulse_step_pos = (1.0f - pulse_frac) * 18.0f; /* zips from s=18 -> s=0 */

    for (int s = 0; s < trail_steps; ++s) {
        float ps = phase - (float)s * dphase;
        if (ps < 0.0f) ps += 1.0f;

        float u = ribbon_u_at_phase(ps);
        float px, py;
        ribbon_point(u, &px, &py);

        /* Base glowing violet ribbon tail */
        float base = expf(-(float)s * 0.058f) * 0.72f;
        /* Bright leading head + racing synaptic white-lilac spark along the active arc */
        float head = (s == 0) ? 0.94f : 0.0f;
        float ds_p = (float)s - pulse_step_pos;
        float spark = expf(-(ds_p * ds_p) / 4.2f) * 1.48f;

        float weight = base;
        if (head > weight) weight = head;
        if (spark > weight) weight = spark;

        float sigma2 = (spark > 0.85f || s == 0) ? 0.42f : 0.38f;

        for (int y = 0; y < LED_MATRIX_HEIGHT; ++y) {
            float dy = (float)y - py;
            if (fabsf(dy) > 2.2f) continue;
            for (int x = 0; x < LED_MATRIX_WIDTH; ++x) {
                float dx = (float)x - px;
                if (fabsf(dx) > 2.2f) continue;
                float g = expf(-(dx * dx + dy * dy) / sigma2) * weight;
                if (g > grid[y][x]) {
                    grid[y][x] = g;
                }
            }
        }
    }

    for (int y = 0; y < LED_MATRIX_HEIGHT; ++y) {
        for (int x = 0; x < LED_MATRIX_WIDTH; ++x) {
            float v = led_clampf(grid[y][x], 0.0f, 1.0f);
            out_frame->pixels[y][x] = led_shade_phosphor(
                v, rp.color, rp.brightness, 0.58f, 0.96f);
        }
    }
}
