#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "esp_err.h"

#define LEITNER_BOX_COUNT 5
#define LEITNER_NVS_NS "leitner"

typedef struct {
    uint8_t box;
    uint32_t last_review;  // epoch days since a fixed origin
    uint16_t review_count;
    uint16_t correct_count;
} card_state_t;

typedef struct {
    card_state_t *states;
    size_t card_count;
    uint32_t today;
} leitner_ctx_t;

// Box intervals in days: box 0 = every day, box 1 = 2 days, etc.
static const uint8_t LEITNER_INTERVALS[LEITNER_BOX_COUNT] = {1, 2, 4, 8, 16};

esp_err_t leitner_init(leitner_ctx_t *ctx, size_t card_count);
void leitner_set_today(leitner_ctx_t *ctx, uint32_t epoch_days);

// Get indices of cards due for review today, sorted by priority (box 0 first).
// Returns actual count written to out_indices (up to max_count).
size_t leitner_get_due(const leitner_ctx_t *ctx, uint16_t *out_indices, size_t max_count);

// Mark card as remembered → promote to next box (capped at box 4).
void leitner_mark_correct(leitner_ctx_t *ctx, uint16_t card_index);

// Mark card as forgotten → demote to box 0.
void leitner_mark_wrong(leitner_ctx_t *ctx, uint16_t card_index);

// Persist all card states to NVS.
esp_err_t leitner_save(const leitner_ctx_t *ctx);

// Load card states from NVS; initializes to box 0 if no data.
esp_err_t leitner_load(leitner_ctx_t *ctx);

// Get summary stats.
void leitner_stats(const leitner_ctx_t *ctx,
                   uint16_t box_counts[LEITNER_BOX_COUNT],
                   uint16_t *total_reviewed, uint16_t *total_correct);

void leitner_free(leitner_ctx_t *ctx);
