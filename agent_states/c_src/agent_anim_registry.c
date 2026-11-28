#include "agent_anim.h"
#include <string.h>

static const agent_anim_info_t AGENT_REGISTRY[AGENT_ANIM_COUNT] = {
    {
        AGENT_ANIM_THINKING,
        "thinking",
        "Thinking",
        0u, 0u,
        AGENT_ANIM_PERIOD_THINKING_MS,
        {104u, 42u, 255u},
        agent_anim_render_thinking
    },
    {
        AGENT_ANIM_SEARCHING,
        "searching",
        "Searching",
        0u, 1u,
        AGENT_ANIM_PERIOD_SEARCHING_MS,
        {0u, 206u, 250u},
        agent_anim_render_searching
    },
    {
        AGENT_ANIM_TRANSLATING,
        "translating",
        "Translating",
        1u, 0u,
        AGENT_ANIM_PERIOD_TRANSLATING_MS,
        {246u, 224u, 96u},
        agent_anim_render_translating
    },
    {
        AGENT_ANIM_SORTING,
        "sorting",
        "Sorting",
        1u, 1u,
        AGENT_ANIM_PERIOD_SORTING_MS,
        {255u, 102u, 2u},
        agent_anim_render_sorting
    },
    {
        AGENT_ANIM_DEPLOYING,
        "deploying",
        "Deploying",
        2u, 0u,
        AGENT_ANIM_PERIOD_DEPLOYING_MS,
        {255u, 42u, 206u},
        agent_anim_render_deploying
    },
    {
        AGENT_ANIM_DONE,
        "done",
        "Done",
        2u, 1u,
        AGENT_ANIM_PERIOD_DONE_MS,
        {28u, 224u, 152u},
        agent_anim_render_done
    }
};

size_t agent_anim_count(void) {
    return (size_t)AGENT_ANIM_COUNT;
}

const agent_anim_info_t *agent_anim_get_by_index(size_t index) {
    if (index >= (size_t)AGENT_ANIM_COUNT) {
        return NULL;
    }
    return &AGENT_REGISTRY[index];
}

const agent_anim_info_t *agent_anim_get_by_id(const char *id) {
    if (id == NULL) return NULL;
    for (size_t i = 0; i < (size_t)AGENT_ANIM_COUNT; ++i) {
        if (strcmp(AGENT_REGISTRY[i].id, id) == 0) {
            return &AGENT_REGISTRY[i];
        }
    }
    return NULL;
}

agent_anim_params_t agent_anim_default_params(agent_anim_id_t enum_id) {
    agent_anim_params_t p;
    p.speed = 1.0f;
    p.brightness = 1.0f;
    if ((size_t)enum_id < (size_t)AGENT_ANIM_COUNT) {
        p.primary_color = AGENT_REGISTRY[(size_t)enum_id].default_color;
    } else {
        p.primary_color.r = 255u;
        p.primary_color.g = 255u;
        p.primary_color.b = 255u;
    }
    return p;
}

int agent_anim_render_by_index(size_t index,
                               uint32_t elapsed_ms,
                               const agent_anim_params_t *params,
                               uint8_t *out_rgb243) {
    if (index >= (size_t)AGENT_ANIM_COUNT || out_rgb243 == NULL) {
        return -1;
    }
    agent_frame_9x9_t frame;
    AGENT_REGISTRY[index].render(elapsed_ms, params, &frame);
    size_t dst = 0;
    for (int y = 0; y < AGENT_MATRIX_HEIGHT; ++y) {
        for (int x = 0; x < AGENT_MATRIX_WIDTH; ++x) {
            out_rgb243[dst++] = frame.pixels[y][x].r;
            out_rgb243[dst++] = frame.pixels[y][x].g;
            out_rgb243[dst++] = frame.pixels[y][x].b;
        }
    }
    return 0;
}
