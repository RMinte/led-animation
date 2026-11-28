#ifndef AGENT_ANIM_H
#define AGENT_ANIM_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AGENT_MATRIX_WIDTH   9
#define AGENT_MATRIX_HEIGHT  9
#define AGENT_MATRIX_PIXELS  (AGENT_MATRIX_WIDTH * AGENT_MATRIX_HEIGHT)
#define AGENT_ANIM_COUNT     6

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} agent_rgb_t;

/* Complete 9x9 RGB frame: origin (0, 0) top-left, y = row [0..8], x = col [0..8].
 * Unlit pixels are strictly pure black (0, 0, 0). */
typedef struct {
    agent_rgb_t pixels[AGENT_MATRIX_HEIGHT][AGENT_MATRIX_WIDTH];
} agent_frame_9x9_t;

/* Tunable parameters. Pass NULL to use animation defaults.
 * Non-NULL rules:
 *   - speed <= 0.0f      -> 1.0f
 *   - primary_color == 0 -> animation default_color
 *   - brightness < 0.0f  -> 1.0f (else clamped to [0.0f, 1.0f]) */
typedef struct {
    float       speed;
    agent_rgb_t primary_color;
    float       brightness;
} agent_anim_params_t;

typedef enum {
    AGENT_ANIM_THINKING    = 0, /* 01: Violet neural constellation & edge pulses */
    AGENT_ANIM_SEARCHING   = 1, /* 02: Cyan radar sweep with target blips */
    AGENT_ANIM_TRANSLATING = 2, /* 03: Gold vertical scan-bar glyph morph (A <-> 文) */
    AGENT_ANIM_SORTING     = 3, /* 04: Amber live bubble-sort bar chart */
    AGENT_ANIM_DEPLOYING   = 4, /* 05: Magenta rocket launch & exhaust plume */
    AGENT_ANIM_DONE        = 5  /* 06: Emerald checkmark with outward radial ripple */
} agent_anim_id_t;

typedef void (*agent_anim_render_fn)(uint32_t elapsed_ms,
                                     const agent_anim_params_t *params,
                                     agent_frame_9x9_t *out_frame);

typedef struct {
    agent_anim_id_t      enum_id;
    const char          *id;
    const char          *name;
    uint8_t              grid_row;
    uint8_t              grid_col;
    uint32_t             period_ms;
    agent_rgb_t          default_color;
    agent_anim_render_fn render;
} agent_anim_info_t;

/* Default seamless loop periods (ms) */
#define AGENT_ANIM_PERIOD_THINKING_MS     1000u
#define AGENT_ANIM_PERIOD_SEARCHING_MS    2000u
#define AGENT_ANIM_PERIOD_TRANSLATING_MS  3000u
#define AGENT_ANIM_PERIOD_SORTING_MS      2400u
#define AGENT_ANIM_PERIOD_DEPLOYING_MS    2000u
#define AGENT_ANIM_PERIOD_DONE_MS         1500u

/* Independent render functions */
void agent_anim_render_thinking(uint32_t elapsed_ms,
                                const agent_anim_params_t *params,
                                agent_frame_9x9_t *out_frame);

void agent_anim_render_searching(uint32_t elapsed_ms,
                                 const agent_anim_params_t *params,
                                 agent_frame_9x9_t *out_frame);

void agent_anim_render_translating(uint32_t elapsed_ms,
                                   const agent_anim_params_t *params,
                                   agent_frame_9x9_t *out_frame);

void agent_anim_render_sorting(uint32_t elapsed_ms,
                               const agent_anim_params_t *params,
                               agent_frame_9x9_t *out_frame);

void agent_anim_render_deploying(uint32_t elapsed_ms,
                                 const agent_anim_params_t *params,
                                 agent_frame_9x9_t *out_frame);

void agent_anim_render_done(uint32_t elapsed_ms,
                            const agent_anim_params_t *params,
                            agent_frame_9x9_t *out_frame);

/* Registry API */
size_t                   agent_anim_count(void);
const agent_anim_info_t *agent_anim_get_by_index(size_t index);
const agent_anim_info_t *agent_anim_get_by_id(const char *id);
agent_anim_params_t      agent_anim_default_params(agent_anim_id_t enum_id);

/* Flat-buffer FFI helper (243 bytes = 9*9*3 row-major RGB). Returns 0 on success, -1 on error. */
int agent_anim_render_by_index(size_t index,
                               uint32_t elapsed_ms,
                               const agent_anim_params_t *params,
                               uint8_t *out_rgb243);

#ifdef __cplusplus
}
#endif

#endif /* AGENT_ANIM_H */
