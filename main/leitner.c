#include "leitner.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"
#include <stdlib.h>
#include <string.h>

static const char *TAG = "leitner";

esp_err_t leitner_init(leitner_ctx_t *ctx, size_t card_count) {
    ctx->card_count = card_count;
    ctx->today = 0;
    ctx->states = calloc(card_count, sizeof(card_state_t));
    if (!ctx->states) {
        ESP_LOGE(TAG, "Failed to allocate %u card states", (unsigned)card_count);
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void leitner_set_today(leitner_ctx_t *ctx, uint32_t epoch_days) {
    ctx->today = epoch_days;
}

size_t leitner_get_due(const leitner_ctx_t *ctx, uint16_t *out_indices, size_t max_count) {
    size_t count = 0;

    for (uint8_t box = 0; box < LEITNER_BOX_COUNT && count < max_count; box++) {
        uint8_t interval = LEITNER_INTERVALS[box];
        for (size_t i = 0; i < ctx->card_count && count < max_count; i++) {
            const card_state_t *s = &ctx->states[i];
            if (s->box != box) continue;
            uint32_t days_since = ctx->today - s->last_review;
            if (days_since >= interval || s->review_count == 0) {
                out_indices[count++] = (uint16_t)i;
            }
        }
    }
    return count;
}

void leitner_mark_correct(leitner_ctx_t *ctx, uint16_t card_index) {
    if (card_index >= ctx->card_count) return;
    card_state_t *s = &ctx->states[card_index];
    if (s->box < LEITNER_BOX_COUNT - 1) s->box++;
    s->last_review = ctx->today;
    s->review_count++;
    s->correct_count++;
}

void leitner_mark_wrong(leitner_ctx_t *ctx, uint16_t card_index) {
    if (card_index >= ctx->card_count) return;
    card_state_t *s = &ctx->states[card_index];
    s->box = 0;
    s->last_review = ctx->today;
    s->review_count++;
}

static void log_box_distribution(const char *label, const leitner_ctx_t *ctx) {
    uint16_t bc[LEITNER_BOX_COUNT] = {0};
    for (size_t i = 0; i < ctx->card_count; i++) {
        uint8_t b = ctx->states[i].box;
        if (b < LEITNER_BOX_COUNT) bc[b]++;
    }
    ESP_LOGI(TAG, "%s: N=%u L=%u R=%u G=%u M=%u day=%u",
             label, bc[0], bc[1], bc[2], bc[3], bc[4], (unsigned)ctx->today);
}

esp_err_t leitner_save(const leitner_ctx_t *ctx) {
    nvs_handle_t h;
    esp_err_t err = nvs_open(LEITNER_NVS_NS, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_open failed: %s", esp_err_to_name(err));
        return err;
    }

    size_t blob_size = ctx->card_count * sizeof(card_state_t);
    err = nvs_set_blob(h, "states", ctx->states, blob_size);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set_blob failed (%u bytes): %s",
                 (unsigned)blob_size, esp_err_to_name(err));
        nvs_close(h);
        return err;
    }

    err = nvs_set_u32(h, "today", ctx->today);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set_u32 failed: %s", esp_err_to_name(err));
        nvs_close(h);
        return err;
    }

    err = nvs_commit(h);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_commit failed: %s", esp_err_to_name(err));
    } else {
        log_box_distribution("SAVED", ctx);
    }
    nvs_close(h);
    return err;
}

esp_err_t leitner_load(leitner_ctx_t *ctx) {
    nvs_handle_t h;
    esp_err_t err = nvs_open(LEITNER_NVS_NS, NVS_READONLY, &h);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGI(TAG, "No saved state, starting fresh");
        return ESP_OK;
    }
    if (err != ESP_OK) return err;

    size_t required = ctx->card_count * sizeof(card_state_t);

    size_t stored_len = 0;
    err = nvs_get_blob(h, "states", NULL, &stored_len);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGI(TAG, "No saved state blob, starting fresh");
        nvs_close(h);
        return ESP_OK;
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_get_blob size query failed: %s", esp_err_to_name(err));
        nvs_close(h);
        return err;
    }

    if (stored_len % sizeof(card_state_t) != 0) {
        ESP_LOGE(TAG, "Corrupt NVS blob (size %u not aligned to %u), starting fresh",
                 (unsigned)stored_len, (unsigned)sizeof(card_state_t));
        nvs_close(h);
        return ESP_OK;
    }

    if (stored_len == required) {
        size_t len = required;
        err = nvs_get_blob(h, "states", ctx->states, &len);
    } else {
        size_t old_count = stored_len / sizeof(card_state_t);
        size_t copy_count = old_count < ctx->card_count ? old_count : ctx->card_count;
        ESP_LOGW(TAG, "Card count changed (%u -> %u), migrating %u cards",
                 (unsigned)old_count, (unsigned)ctx->card_count, (unsigned)copy_count);

        void *tmp = malloc(stored_len);
        if (tmp) {
            size_t len = stored_len;
            err = nvs_get_blob(h, "states", tmp, &len);
            if (err == ESP_OK) {
                memcpy(ctx->states, tmp, copy_count * sizeof(card_state_t));
            }
            free(tmp);
        } else {
            ESP_LOGE(TAG, "Failed to alloc migration buffer");
            err = ESP_ERR_NO_MEM;
        }
    }

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_get_blob failed: %s", esp_err_to_name(err));
        nvs_close(h);
        return err;
    }

    uint32_t saved_today = 0;
    if (nvs_get_u32(h, "today", &saved_today) == ESP_OK) {
        ctx->today = saved_today;
    }

    nvs_close(h);
    log_box_distribution("LOADED", ctx);
    return ESP_OK;
}

void leitner_stats(const leitner_ctx_t *ctx,
                   uint16_t box_counts[LEITNER_BOX_COUNT],
                   uint16_t *total_reviewed, uint16_t *total_correct) {
    memset(box_counts, 0, LEITNER_BOX_COUNT * sizeof(uint16_t));
    uint16_t reviewed = 0, correct = 0;
    for (size_t i = 0; i < ctx->card_count; i++) {
        const card_state_t *s = &ctx->states[i];
        if (s->box < LEITNER_BOX_COUNT) box_counts[s->box]++;
        reviewed += s->review_count;
        correct += s->correct_count;
    }
    if (total_reviewed) *total_reviewed = reviewed;
    if (total_correct) *total_correct = correct;
}

void leitner_free(leitner_ctx_t *ctx) {
    free(ctx->states);
    ctx->states = NULL;
    ctx->card_count = 0;
}
