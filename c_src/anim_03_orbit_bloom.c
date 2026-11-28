#include "led_anim_common.h"

/* Slot 3 (Row 1, Col 0): Orbit Bloom
 * Exact 2000 ms 4-fold symmetric choreography verified frame-by-frame against HD source:
 *   Phase 1 [0.00..0.11]: Single blazing ivory-white center dot (4, 4).
 *   Phase 2 [0.11..0.38]: Expanding hollow Manhattan diamond (0 -> 3) glowing honey-gold /
 *                         sunlight-yellow (#F6D655) with warm amber center residue.
 *   Phase 3 [0.38..0.48]: Diamond edges fade out leaving 4 blazing ivory cardinal vertices.
 *   Phase 4 [0.48..0.77]: 4 dots orbit a full 180 deg (pi rad) clockwise along r = 3.0,
 *                         leaving a continuous glowing copper-amber circular ring trail,
 *                         then crisp-lock back onto the 4 cardinal vertices.
 *   Phase 5 [0.77..1.00]: 4 dots spiral clockwise inward by 45 deg -> flash crisp 2x2 white
 *                         square at (3,3),(5,3),(3,5),(5,5) -> implode into (4,4). */

static const led_rgb_t DEFAULT_COLOR = {255u, 114u, 18u};

static float eval_orbit_intensity(int x, int y, float p) {
    const float dx = (float)x - 4.0f;
    const float dy = (float)y - 4.0f;
    const float manh = fabsf(dx) + fabsf(dy);

    float val = 0.0f;

    /* Phase 1: Single blazing ivory center dot [0.00..0.12], lingers softly amber during diamond */
    if (x == 4 && y == 4 && p < 0.36f) {
        if (p < 0.11f) {
            val = 0.99f;
        } else {
            val = 0.99f * expf(-(p - 0.11f) / 0.10f);
        }
    }

    /* Phase 2 & 3: Expanding Manhattan diamond 0 -> 3 [0.10..0.49] */
    if (p >= 0.09f && p <= 0.50f) {
        float u = led_clampf((p - 0.10f) / 0.27f, 0.0f, 1.0f);
        float d_front = 3.0f * led_ease_in_out_cubic(u);
        float dist_to_front = fabsf(manh - d_front);

        /* Hollow golden-yellow diamond rim (~0.86 -> #F6D655 sunlight yellow) */
        float edge_v = expf(-(dist_to_front * dist_to_front) / 0.26f) * 0.87f;
        float wake_v = 0.0f;
        if (manh < d_front && manh > 0.1f) {
            float lag = d_front - manh;
            wake_v = expf(-lag * 1.65f) * 0.52f;
        }
        float diamond_v = (edge_v > wake_v) ? edge_v : wake_v;
        float fade = 1.0f - led_smoothstep(0.37f, 0.49f, p);
        diamond_v *= fade;
        if (manh > 3.15f) diamond_v = 0.0f;
        if (diamond_v > val) val = diamond_v;
    }

    /* Phase 3, 4 & 5: 4 symmetric dots (cardinal hold -> 180 deg orbit -> 2x2 inward collapse) */
    if (p >= 0.35f) {
        float orbit_v = 0.0f;

        /* Long smooth ring trail (22 samples x 0.011 = 480 ms) closes the glowing amber circle */
        const int trail_samples = 22;
        const float dt_step = 0.011f;

        for (int s = 0; s < trail_samples; ++s) {
            float ps = p - (float)s * dt_step;
            if (ps < 0.36f) continue;

            float rad, ang;
            float head_bright = 1.0f;
            if (ps < 0.48f) {
                /* Crisp cardinal vertex hold as diamond edges fade */
                rad = 3.0f;
                ang = 0.0f;
            } else if (ps < 0.76f) {
                /* Full 180 deg (pi) clockwise orbit on r = 3.0 */
                float u = (ps - 0.48f) / 0.28f;
                rad = 3.0f;
                ang = LED_PI * led_ease_in_out_cubic(u);
                /* During fast mid-orbit, dot heads glow warm honey-gold; brighten to white on lock-in */
                head_bright = 0.86f + 0.14f * (1.0f - sinf(LED_PI * u));
            } else if (ps < 0.80f) {
                /* Brief cardinal vertex lock before inward spiral */
                rad = 3.0f;
                ang = LED_PI;
            } else if (ps < 0.92f) {
                /* Spiral clockwise 45 deg inward from r=3.0 onto exact 2x2 square r=sqrt(2) */
                float u = (ps - 0.80f) / 0.12f;
                float e = led_ease_in_out_cubic(u);
                rad = led_lerpf(3.0f, 1.41421356f, e);
                ang = LED_PI + (LED_PI * 0.25f) * e;
                /* Crisp white flash right as it lands on the 2x2 square */
                head_bright = (u > 0.75f) ? 1.0f : 0.84f;
            } else {
                /* Rapid implode from 2x2 square (r=1.414) directly into center (4,4) */
                float u = (ps - 0.92f) / 0.08f;
                float e = led_ease_in_out_cubic(u);
                rad = 1.41421356f * (1.0f - e);
                ang = LED_PI * 1.25f;
                head_bright = 0.96f;
            }

            float decay;
            if (s == 0) {
                decay = head_bright;
            } else {
                /* Rich amber ring trail during 180-deg orbit; tighter clean decay during 2x2 collapse */
                float rate = (p > 0.78f) ? 0.45f : 0.13f;
                decay = expf(-(float)s * rate) * 0.68f;
                if (ps < 0.48f) decay *= 0.25f;
            }

            float sigma2 = (s == 0) ? 0.16f : 0.28f;
            float boost = (s == 0) ? 1.35f : 1.0f;

            for (int k = 0; k < 4; ++k) {
                float theta = ang + (float)k * (LED_PI * 0.5f);
                float px = rad * cosf(theta);
                float py = rad * sinf(theta);
                float d2 = (dx - px) * (dx - px) + (dy - py) * (dy - py);
                float g = expf(-d2 / sigma2) * decay * boost;
                if (g > orbit_v) orbit_v = g;
            }
        }

        float enter = led_smoothstep(0.35f, 0.40f, p);
        orbit_v *= enter;
        if (orbit_v > val) val = orbit_v;
    }

    /* Seamless handoff into center dot right at p -> 1.0 */
    if (p > 0.95f && x == 4 && y == 4) {
        float c_in = led_smoothstep(0.95f, 0.995f, p) * 0.99f;
        if (c_in > val) val = c_in;
    }

    return led_clampf(val, 0.0f, 1.0f);
}

void led_anim_render_orbit_bloom(uint32_t elapsed_ms,
                                 const led_anim_params_t *params,
                                 led_frame_9x9_t *out_frame) {
    if (out_frame == NULL) return;

    const led_resolved_params_t rp = led_resolve_params(params, DEFAULT_COLOR);
    const float phase = led_wrap_phase(elapsed_ms, rp.speed, LED_ANIM_PERIOD_ORBIT_BLOOM_MS);

    for (int y = 0; y < LED_MATRIX_HEIGHT; ++y) {
        for (int x = 0; x < LED_MATRIX_WIDTH; ++x) {
            float v = eval_orbit_intensity(x, y, phase);
            out_frame->pixels[y][x] = led_shade_phosphor(
                v, rp.color, rp.brightness, 0.58f, 1.0f);
        }
    }
}
