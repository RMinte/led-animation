#include "led_anim_common.h"

/* Slot 4 (Row 1, Col 1): Halo Pendulum
 * Symmetric purple/violet ring (r ~ 3.35) with a pulsing center dot (4, 4).
 * Two mirror-symmetric blazing white-lavender arcs oscillate vertically along the ring:
 *   top arch (y=0..1) -> split down left/right flanks -> merge at bottom arch (y=7..8)
 *   -> sweep back up flanks -> top arch (exact 1500 ms cycle).
 * Center dot brightens to crisp white as the arcs cross the equator (y=4). */

static const led_rgb_t DEFAULT_COLOR = {138u, 86u, 255u};

void led_anim_render_halo_pendulum(uint32_t elapsed_ms,
                                   const led_anim_params_t *params,
                                   led_frame_9x9_t *out_frame) {
    if (out_frame == NULL) return;

    const led_resolved_params_t rp = led_resolve_params(params, DEFAULT_COLOR);
    const float phase = led_wrap_phase(elapsed_ms, rp.speed, LED_ANIM_PERIOD_HALO_PENDULUM_MS);

    /* Polar angle alpha(t) moves from 0 (top, y=-r) to pi (bottom, y=+r) and back */
    const float alpha = 0.5f * LED_PI * (1.0f - cosf(LED_TWO_PI * phase));
    /* Center dot peaks bright pearl-white when alpha == pi/2 (equator), dims to royal violet at poles */
    const float eq = sinf(alpha);
    const float center_intensity = 0.36f + 0.64f * (eq * eq);

    const float alpha_prev = 0.5f * LED_PI * (1.0f - cosf(LED_TWO_PI * (phase - 0.04f)));

    for (int y = 0; y < LED_MATRIX_HEIGHT; ++y) {
        for (int x = 0; x < LED_MATRIX_WIDTH; ++x) {
            if (x == 4 && y == 4) {
                out_frame->pixels[y][x] = led_shade_phosphor(
                    center_intensity, rp.color, rp.brightness, 0.58f, 1.0f);
                continue;
            }

            float dx = (float)x - 4.0f;
            float dy = (float)y - 4.0f;
            float r = sqrtf(dx * dx + dy * dy);

            /* Full 2-dot-thick luminous ring band centered around r = 3.35 */
            float dr = r - 3.35f;
            float ring_mask = expf(-(dr * dr) / 0.68f);
            if (r < 2.15f || r > 4.55f) {
                ring_mask = 0.0f;
            }

            float intensity = 0.0f;
            if (ring_mask > 0.02f) {
                /* Mirror-symmetric polar angle from top (0 = top, pi/2 = sides, pi = bottom) */
                float phi = atan2f(fabsf(dx), -dy); /* [0, pi] */

                /* Tight crisp crown at top/bottom poles, fuller vertical crescents at equator */
                float lobe_var = 0.30f + 0.14f * (eq * eq);
                float dphi = phi - alpha;
                float main_lobe = expf(-(dphi * dphi) / lobe_var);

                /* Subtle trailing violet shadow behind the sweeping arcs */
                float dphi_t = phi - alpha_prev;
                float trail_lobe = expf(-(dphi_t * dphi_t) / 0.46f) * 0.44f;

                float lobe = (main_lobe > trail_lobe) ? main_lobe : trail_lobe;
                intensity = led_clampf(ring_mask * lobe * 1.42f, 0.0f, 1.0f);
            }

            out_frame->pixels[y][x] = led_shade_phosphor(
                intensity, rp.color, rp.brightness, 0.58f, 1.0f);
        }
    }
}
