#include "agent_anim_common.h"

/* State 05: Deploying (Sleek Neon-Magenta Rocket Launch)
 * Exact pixel structure & RGBs verified against source video:
 *   - Bottom launchpad row y=8, x=2..6 glows crisp magenta (#8F176D).
 *   - Razor-slim central rocket column x=4:
 *       * 2-dot pure white nose/body (#F4F4F5)
 *       * 1-dot blazing electric hot-pink nozzle core directly beneath (#FF60F2)
 *       * 1-dot vivid hot-magenta plume (#EB28B6)
 *       * 1-dot deep magenta tail (#5A1248)
 *   - Only a crisp 1-dot wide subtle exhaust V-spark flares at (3, ry+4) and (5, ry+4)
 *     during active climb (no wide muddy blob!). */

static const agent_rgb_t DEFAULT_COLOR = {255u, 42u, 206u};

void agent_anim_render_deploying(uint32_t elapsed_ms,
                                 const agent_anim_params_t *params,
                                 agent_frame_9x9_t *out_frame) {
    if (out_frame == NULL) return;

    const agent_resolved_params_t rp = ag_resolve_params(params, DEFAULT_COLOR);
    const float phase = ag_wrap_phase(elapsed_ms, rp.speed, AGENT_ANIM_PERIOD_DEPLOYING_MS);

    float grid[AGENT_MATRIX_HEIGHT][AGENT_MATRIX_WIDTH];
    memset(grid, 0, sizeof(grid));

    /* 1) Crisp 5-dot magenta launchpad at y=8, x=2..6 (#8F176D) */
    for (int x = 2; x <= 6; ++x) {
        grid[8][x] = 0.34f;
    }

    /* 2) Rocket ignition [0.07..0.18], dramatic heavy liftoff & climb [0.18..0.88], fade [0.88..0.96] */
    if (phase >= 0.07f && phase <= 0.95f) {
        float u = (phase - 0.07f) / 0.88f;
        /* Heavy dramatic ignition acceleration (starts slow on pad, then surges cleanly upward) */
        float climb = 0.58f * (u * u) + 0.42f * u;
        float nose_y = 7.3f - 10.6f * climb;

        float fade = 1.0f - ag_smoothstep(0.84f, 0.95f, phase);

        for (int y = 0; y < AGENT_MATRIX_HEIGHT; ++y) {
            float dy = (float)y - nose_y;

            /* Razor-slim central rocket column x = 4 */
            if (dy >= -0.35f && dy <= 1.25f) {
                /* 2-dot blazing pure-white nose & body (#F4F4F5) */
                float v = 0.99f * fade;
                if (v > grid[y][4]) grid[y][4] = v;
            } else if (dy > 1.25f && dy <= 2.45f) {
                /* Blazing electric hot-pink nozzle core (#FF60F2, ~0.78) */
                float t = (dy - 1.25f) / 1.20f;
                float v = (0.80f - 0.16f * t) * fade;
                if (v > grid[y][4]) grid[y][4] = v;
            } else if (dy > 2.45f && dy <= 4.6f) {
                /* Vivid hot-magenta flame fading cleanly to deep tail (#EB28B6 -> #5A1248) */
                float t = (dy - 2.45f) / 2.15f;
                float v = 0.62f * expf(-t * 2.2f) * fade;
                if (v > grid[y][4]) grid[y][4] = v;
            }

            /* Delicate crisp 1-dot V-flare exhaust spark at (3, nose_y+4) & (5, nose_y+4) */
            if (y >= 3 && y <= 7 && nose_y < 3.6f) {
                float ds = dy - 3.9f;
                float spark = expf(-(ds * ds) / 0.36f) * 0.30f * fade;
                /* Subtle organic flicker */
                float flick = 0.82f + 0.18f * sinf(AGENT_TWO_PI * phase * 9.0f + (float)y * 1.7f);
                spark *= flick;
                if (spark > grid[y][3]) grid[y][3] = spark;
                if (spark > grid[y][5]) grid[y][5] = spark;
            }
        }

        /* Crisp ignition reflection on launchpad center (4,8) while rocket is near pad */
        if (nose_y > 4.2f) {
            float ign = ag_smoothstep(4.2f, 7.2f, nose_y);
            float center_pad = 0.34f + 0.38f * ign;
            if (center_pad > grid[8][4]) grid[8][4] = center_pad;
        }
    }

    for (int y = 0; y < AGENT_MATRIX_HEIGHT; ++y) {
        for (int x = 0; x < AGENT_MATRIX_WIDTH; ++x) {
            out_frame->pixels[y][x] = ag_shade_hdr(
                grid[y][x], rp.color, rp.brightness, 0.56f, 1.0f);
        }
    }
}
