#include "agent_anim_common.h"

/* State 01: Thinking (Neural Constellation Graph)
 * Exact 1000 ms seamless cycle matched to source video dynamics:
 *   - Deep dark electric royal-indigo edges (#461BA9, RGB ~70,27,169) keep high contrast.
 *   - Fast, crisp blazing-white signal sparks travel smoothly along all 8 edges with
 *     bright orchid-lavender trailing wakes.
 *   - 6 hub nodes dynamically flare to blazing white (#FDFCFB) as incoming signals arrive
 *     and breathe back down to luminous lavender between hits (never frozen solid). */

static const agent_rgb_t DEFAULT_COLOR = {104u, 42u, 255u};

static const uint8_t HUBS[6][2] = {
    {1u, 1u}, {7u, 1u}, {4u, 4u}, {0u, 6u}, {8u, 5u}, {4u, 8u}
};

typedef struct {
    uint8_t len;
    uint8_t src_hub;
    uint8_t dst_hub;
    float   phase_offset;
    uint8_t pts[7][2];
} neural_edge_t;

static const neural_edge_t EDGES[8] = {
    {7u, 0u, 1u, 0.30f, {{1,1}, {2,1}, {3,1}, {4,1}, {5,1}, {6,1}, {7,1}}},
    {4u, 1u, 2u, 0.90f, {{7,1}, {6,2}, {5,3}, {4,4}}},
    {4u, 2u, 0u, 0.24f, {{4,4}, {3,3}, {2,2}, {1,1}}},
    {6u, 3u, 0u, 0.62f, {{0,6}, {0,5}, {0,4}, {1,3}, {1,2}, {1,1}}},
    {5u, 2u, 3u, 0.74f, {{4,4}, {3,5}, {2,5}, {1,6}, {0,6}}},
    {5u, 2u, 4u, 0.48f, {{4,4}, {5,4}, {6,5}, {7,5}, {8,5}}},
    {5u, 4u, 5u, 0.00f, {{8,5}, {7,6}, {6,7}, {5,7}, {4,8}}},
    {5u, 2u, 5u, 0.12f, {{4,4}, {4,5}, {4,6}, {4,7}, {4,8}}}
};

void agent_anim_render_thinking(uint32_t elapsed_ms,
                                const agent_anim_params_t *params,
                                agent_frame_9x9_t *out_frame) {
    if (out_frame == NULL) return;

    const agent_resolved_params_t rp = ag_resolve_params(params, DEFAULT_COLOR);
    const float phase = ag_wrap_phase(elapsed_ms, rp.speed, AGENT_ANIM_PERIOD_THINKING_MS);

    float grid[AGENT_MATRIX_HEIGHT][AGENT_MATRIX_WIDTH];
    memset(grid, 0, sizeof(grid));

    /* Track dynamic hub excitation whenever a pulse departs or arrives */
    float hub_energy[6] = {0.72f, 0.76f, 0.80f, 0.68f, 0.76f, 0.74f};

    for (int e = 0; e < 8; ++e) {
        const int len = (int)EDGES[e].len;
        float ep = phase - EDGES[e].phase_offset;
        if (ep < 0.0f) ep += 1.0f;

        /* Crisp travel across edge in 56% of cycle */
        const float travel_dur = 0.56f;
        float pulse_pos = -10.0f;
        if (ep < travel_dur) {
            float u = ep / travel_dur;
            pulse_pos = u * (float)(len - 1);

            /* Excite source hub at launch and destination hub on arrival */
            float launch = expf(-(u * u) / 0.03f);
            float arrive = expf(-((1.0f - u) * (1.0f - u)) / 0.04f);
            float hs = 0.72f + 0.28f * launch;
            float hd = 0.72f + 0.28f * arrive;
            if (hs > hub_energy[EDGES[e].src_hub]) hub_energy[EDGES[e].src_hub] = hs;
            if (hd > hub_energy[EDGES[e].dst_hub]) hub_energy[EDGES[e].dst_hub] = hd;
        } else {
            /* Brief lingering glow at destination hub right after arrival */
            float after = ep - travel_dur;
            float linger = expf(-after / 0.14f);
            float hd = 0.72f + 0.28f * linger;
            if (hd > hub_energy[EDGES[e].dst_hub]) hub_energy[EDGES[e].dst_hub] = hd;
        }

        for (int k = 0; k < len; ++k) {
            int x = (int)EDGES[e].pts[k][0];
            int y = (int)EDGES[e].pts[k][1];

            /* Deep royal-indigo resting web (~0.37 -> RGB 70,27,169) so sparks pop vividly */
            float v = 0.37f;

            float d = (float)k - pulse_pos;
            if (d <= 0.75f && d >= -1.85f) {
                float p_val = (d >= 0.0f)
                              ? expf(-(d * d) / 0.26f)
                              : expf(-(d * d) / 0.85f) * 0.88f;
                float sig = 0.37f + 0.63f * p_val;
                if (sig > v) v = sig;
            }

            if (v > grid[y][x]) grid[y][x] = v;
        }
    }

    /* Apply dynamic breathing hub glow */
    for (int h = 0; h < 6; ++h) {
        int hx = (int)HUBS[h][0];
        int hy = (int)HUBS[h][1];
        float v = hub_energy[h];
        if (v > grid[hy][hx]) grid[hy][hx] = v;
    }

    for (int y = 0; y < AGENT_MATRIX_HEIGHT; ++y) {
        for (int x = 0; x < AGENT_MATRIX_WIDTH; ++x) {
            out_frame->pixels[y][x] = ag_shade_hdr(
                grid[y][x], rp.color, rp.brightness, 0.56f, 1.0f);
        }
    }
}
