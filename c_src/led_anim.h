#ifndef LED_ANIM_H
#define LED_ANIM_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LED_MATRIX_WIDTH   9
#define LED_MATRIX_HEIGHT  9
#define LED_MATRIX_PIXELS  (LED_MATRIX_WIDTH * LED_MATRIX_HEIGHT)
#define LED_ANIM_COUNT     8

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} led_rgb_t;

/* Complete 9x9 RGB frame.
 * Coordinate system: origin (0, 0) is top-left, y is row [0..8], x is col [0..8].
 * Unlit pixels are strictly pure black (0, 0, 0). */
typedef struct {
    led_rgb_t pixels[LED_MATRIX_HEIGHT][LED_MATRIX_WIDTH];
} led_frame_9x9_t;

/* Tunable animation parameters.
 * Pass NULL to any render function to use the animation's defaults.
 * Non-NULL rules:
 *   - speed <= 0.0f         -> defaults to 1.0f
 *   - primary_color == 0    -> defaults to animation's default_color
 *   - brightness < 0.0f     -> defaults to 1.0f (otherwise clamped to [0.0f, 1.0f]) */
typedef struct {
    float     speed;
    led_rgb_t primary_color;
    float     brightness;
} led_anim_params_t;

typedef enum {
    LED_ANIM_EMBER_SPARKS   = 0, /* Row 0, Col 0: Red/orange spark bursts & heat ripples */
    LED_ANIM_RADIAL_BREATHE = 1, /* Row 0, Col 1: Blue breathing concentric radial wave */
    LED_ANIM_ORBIT_BLOOM    = 2, /* Row 1, Col 0: Amber diamond bloom & orbital collapse */
    LED_ANIM_HALO_PENDULUM  = 3, /* Row 1, Col 1: Violet dual-arc vertical ring pendulum */
    LED_ANIM_INWARD_SPIRAL  = 4, /* Row 2, Col 0: Cyan 81-cell clockwise inward spiral */
    LED_ANIM_HEARTBEAT_ECG  = 5, /* Row 2, Col 1: Amber 9-column ECG heartbeat sweep */
    LED_ANIM_RIBBON_LOOP    = 6, /* Row 3, Col 0: Violet ping-pong ribbon curve comet */
    LED_ANIM_GLIDER_LIFE    = 7  /* Row 3, Col 1: Crimson-white toroidal Game of Life glider */
} led_anim_id_t;

typedef void (*led_anim_render_fn)(uint32_t elapsed_ms,
                                   const led_anim_params_t *params,
                                   led_frame_9x9_t *out_frame);

typedef struct {
    led_anim_id_t      enum_id;
    const char        *id;            /* Stable string identifier */
    const char        *name;          /* Human-readable name */
    uint8_t            grid_row;      /* 0..3 in 2x4 overview layout */
    uint8_t            grid_col;      /* 0..1 in 2x4 overview layout */
    uint32_t           period_ms;     /* Default seamless loop period (ms) */
    led_rgb_t          default_color; /* Default primary RGB color */
    led_anim_render_fn render;        /* Independent render function */
} led_anim_info_t;

/* Default loop periods (ms) - all exact submultiples of the 12000 ms master cycle */
#define LED_ANIM_PERIOD_EMBER_SPARKS_MS    2400u
#define LED_ANIM_PERIOD_RADIAL_BREATHE_MS  3000u
#define LED_ANIM_PERIOD_ORBIT_BLOOM_MS     2000u
#define LED_ANIM_PERIOD_HALO_PENDULUM_MS   1500u
#define LED_ANIM_PERIOD_INWARD_SPIRAL_MS   4000u
#define LED_ANIM_PERIOD_HEARTBEAT_ECG_MS   1500u
#define LED_ANIM_PERIOD_RIBBON_LOOP_MS     3000u
#define LED_ANIM_PERIOD_GLIDER_LIFE_MS    12000u

/* Independent render functions for all 8 animations */
void led_anim_render_ember_sparks(uint32_t elapsed_ms,
                                  const led_anim_params_t *params,
                                  led_frame_9x9_t *out_frame);

void led_anim_render_radial_breathe(uint32_t elapsed_ms,
                                    const led_anim_params_t *params,
                                    led_frame_9x9_t *out_frame);

void led_anim_render_orbit_bloom(uint32_t elapsed_ms,
                                 const led_anim_params_t *params,
                                 led_frame_9x9_t *out_frame);

void led_anim_render_halo_pendulum(uint32_t elapsed_ms,
                                   const led_anim_params_t *params,
                                   led_frame_9x9_t *out_frame);

void led_anim_render_inward_spiral(uint32_t elapsed_ms,
                                   const led_anim_params_t *params,
                                   led_frame_9x9_t *out_frame);

void led_anim_render_heartbeat_ecg(uint32_t elapsed_ms,
                                   const led_anim_params_t *params,
                                   led_frame_9x9_t *out_frame);

void led_anim_render_ribbon_loop(uint32_t elapsed_ms,
                                 const led_anim_params_t *params,
                                 led_frame_9x9_t *out_frame);

void led_anim_render_glider_life(uint32_t elapsed_ms,
                                 const led_anim_params_t *params,
                                 led_frame_9x9_t *out_frame);

/* Registry API */
size_t                 led_anim_count(void);
const led_anim_info_t *led_anim_get_by_index(size_t index);
const led_anim_info_t *led_anim_get_by_id(const char *id);
led_anim_params_t      led_anim_default_params(led_anim_id_t enum_id);

/* Flat-buffer helper for C callers and FFI (e.g., Python ctypes).
 * Writes 9 * 9 * 3 = 243 bytes (row-major RGB) into out_rgb243.
 * Returns 0 on success, -1 on invalid arguments. */
int led_anim_render_by_index(size_t index,
                             uint32_t elapsed_ms,
                             const led_anim_params_t *params,
                             uint8_t *out_rgb243);

#ifdef __cplusplus
}
#endif

#endif /* LED_ANIM_H */
