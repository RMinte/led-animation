#include "led_anim_common.h"

/* Slot 6 (Row 2, Col 1): Heartbeat ECG
 * 9-column amber/gold ECG pulse mask swept left-to-right across x = 0..8.
 * Exact waveform mask measured from source video:
 *   x=0..2: baseline y=4
 *   x=3:    Q-dip    y=4..5
 *   x=4:    R-rise   y=1..5
 *   x=5:    R-S drop y=1..7
 *   x=6:    S-up     y=3..7
 *   x=7:    T-bump   y=3..4
 *   x=8:    baseline y=4
 * Column steps trigger every ~133 ms (9 cols = 1200 ms) + 300 ms decay beat = 1500 ms. */

static const led_rgb_t DEFAULT_COLOR = {255u, 110u, 18u};

/* Bitmask of lit rows (bit y) for each column x in [0..8] */
static const uint16_t ECG_COL_MASK[9] = {
    (1u << 4),                                                                   /* x=0: y=4 */
    (1u << 4),                                                                   /* x=1: y=4 */
    (1u << 4),                                                                   /* x=2: y=4 */
    (1u << 4) | (1u << 5),                                                       /* x=3: y=4,5 */
    (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4) | (1u << 5),                   /* x=4: y=1..5 */
    (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4) | (1u << 5) | (1u << 6) | (1u << 7), /* x=5: y=1..7 */
    (1u << 3) | (1u << 4) | (1u << 5) | (1u << 6) | (1u << 7),                   /* x=6: y=3..7 */
    (1u << 3) | (1u << 4),                                                       /* x=7: y=3,4 */
    (1u << 4)                                                                    /* x=8: y=4 */
};

void led_anim_render_heartbeat_ecg(uint32_t elapsed_ms,
                                   const led_anim_params_t *params,
                                   led_frame_9x9_t *out_frame) {
    if (out_frame == NULL) return;

    const led_resolved_params_t rp = led_resolve_params(params, DEFAULT_COLOR);
    const float period_s = (float)LED_ANIM_PERIOD_HEARTBEAT_ECG_MS / 1000.0f;
    const float phase = led_wrap_phase(elapsed_ms, rp.speed, LED_ANIM_PERIOD_HEARTBEAT_ECG_MS);
    const float t_s = phase * period_s;

    /* 9 discrete column triggers spaced by 133.33 ms (= 1.20 s), followed by 0.30 s decay */
    const float col_step_s = 1.20f / 9.0f;

    led_clear_frame(out_frame);

    for (int x = 0; x < LED_MATRIX_WIDTH; ++x) {
        float trigger_s = (float)x * col_step_s;
        float age_s = t_s - trigger_s;
        if (age_s < 0.0f) age_s += period_s;

        /* Bright ivory-white hold for 1 step (~0.133s), then warm golden -> copper afterglow
         * that lingers across the QRS complex right until the next sweep triggers */
        float col_intensity = 0.0f;
        if (age_s < col_step_s) {
            col_intensity = 1.0f;
        } else {
            float decay_t = age_s - col_step_s;
            col_intensity = 0.94f * expf(-decay_t / 0.52f);
            if (col_intensity < 0.03f) col_intensity = 0.0f;
        }

        uint16_t mask = ECG_COL_MASK[x];
        for (int y = 0; y < LED_MATRIX_HEIGHT; ++y) {
            if ((mask & (1u << y)) != 0u) {
                /* Slight extra vertical brightness at the R/S peaks for crisp visual weight */
                float v = col_intensity;
                out_frame->pixels[y][x] = led_shade_phosphor(
                    v, rp.color, rp.brightness, 0.58f, 1.0f);
            }
        }
    }
}
