#include "agent_anim_common.h"

/* State 02: Searching (Electric Cyan Radar Sweep + Persistent Target Blips)
 * Exact 2000 ms clockwise 360-deg radar sweep matched to video phosphor decay:
 *   - Leading radar beam flashes crisp ice-white (#E8F5F7) as it hits each dot,
 *     then decays smoothly through electric cyan (#1CDAF5 -> #03BDE3 -> #007792 -> #02404D)
 *     over ~280 ms (~50-75 deg luminous phosphor wedge).
 *   - 3 target blips at exact coordinates (6,5), (3,7), (2,2) flash blazing white for ~130 ms
 *     upon sweep contact, then linger vividly in electric cyan for ~650 ms (over 1/3 cycle!). */

static const agent_rgb_t DEFAULT_COLOR = {0u, 206u, 250u};

static const uint8_t BLIPS[3][2] = {
    {6u, 5u},
    {3u, 7u},
    {2u, 2u}
};

static float wrap_angle_pos(float a) {
    while (a < 0.0f) a += AGENT_TWO_PI;
    while (a >= AGENT_TWO_PI) a -= AGENT_TWO_PI;
    return a;
}

void agent_anim_render_searching(uint32_t elapsed_ms,
                                 const agent_anim_params_t *params,
                                 agent_frame_9x9_t *out_frame) {
    if (out_frame == NULL) return;

    const agent_resolved_params_t rp = ag_resolve_params(params, DEFAULT_COLOR);
    const float phase = ag_wrap_phase(elapsed_ms, rp.speed, AGENT_ANIM_PERIOD_SEARCHING_MS);
    const float period_s = (float)AGENT_ANIM_PERIOD_SEARCHING_MS / 1000.0f;

    /* Clockwise radar beam angle */
    const float beam_ang = phase * AGENT_TWO_PI;

    for (int y = 0; y < AGENT_MATRIX_HEIGHT; ++y) {
        for (int x = 0; x < AGENT_MATRIX_WIDTH; ++x) {
            if (x == 4 && y == 4) {
                /* Center radar pivot gleams steady bright ice-cyan white */
                out_frame->pixels[y][x] = ag_shade_hdr(
                    0.92f, rp.color, rp.brightness, 0.54f, 0.96f);
                continue;
            }

            float dx = (float)x - 4.0f;
            float dy = (float)y - 4.0f;
            float r = sqrtf(dx * dx + dy * dy);
            float intensity = 0.0f;

            if (r <= 4.35f) {
                float ang = atan2f(dy, dx);
                /* Exact elapsed time since the clockwise beam last swept over this pixel */
                float lag_rad = wrap_angle_pos(beam_ang - ang);
                float dt_s = (lag_rad / AGENT_TWO_PI) * period_s;

                /* Leading beam instant white flash + smooth phosphor oscilloscope decay */
                float radial_mask = 1.0f - ag_smoothstep(3.85f, 4.45f, r);
                if (dt_s < 0.055f) {
                    /* Razor-crisp white-hot leading ray */
                    float head = 1.0f - 0.14f * (dt_s / 0.055f);
                    intensity = head * radial_mask;
                } else if (dt_s < 0.52f) {
                    /* Smooth exponential electric-cyan -> deep-teal phosphor wedge */
                    float decay = 0.86f * expf(-(dt_s - 0.055f) / 0.145f);
                    intensity = decay * radial_mask;
                }
            }

            /* 3 target blips: instant 130 ms white flash, then long 650 ms luminous cyan persistence */
            for (int b = 0; b < 3; ++b) {
                if (x == (int)BLIPS[b][0] && y == (int)BLIPS[b][1]) {
                    float b_ang = atan2f((float)y - 4.0f, (float)x - 4.0f);
                    float b_lag = wrap_angle_pos(beam_ang - b_ang);
                    float b_dt = (b_lag / AGENT_TWO_PI) * period_s;
                    float blip_v = 0.0f;
                    if (b_dt < 0.13f) {
                        blip_v = 1.0f;
                    } else if (b_dt < 0.95f) {
                        blip_v = 0.96f * expf(-(b_dt - 0.13f) / 0.34f);
                    }
                    if (blip_v > intensity) intensity = blip_v;
                }
            }

            out_frame->pixels[y][x] = ag_shade_hdr(
                intensity, rp.color, rp.brightness, 0.54f, 0.96f);
        }
    }
}
