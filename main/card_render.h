#pragma once
#include "lvgl.h"
#include "card_data.h"
#include "leitner.h"
#include <stdbool.h>

typedef enum {
    LAYER_FRONT = 0,
    LAYER_BACK,
    LAYER_EXPLAIN,
} card_layer_t;

typedef struct {
    lv_obj_t *scr;
    lv_obj_t *header_label;
    lv_obj_t *progress_bar;
    lv_obj_t *content_panel;
    lv_obj_t *front_word;
    lv_obj_t *back_word;
    lv_obj_t *back_meaning;
    lv_obj_t *back_example;
    lv_obj_t *explain_text;
    lv_obj_t *hint_label;
    lv_obj_t *box_indicator;
    card_layer_t layer;
} card_ui_t;

void card_ui_create(card_ui_t *ui);
void card_ui_destroy(card_ui_t *ui);

void card_ui_show_front(card_ui_t *ui, const card_entry_t *card,
                        uint8_t box, uint16_t current, uint16_t total);

void card_ui_show_back(card_ui_t *ui, const card_entry_t *card);
void card_ui_show_explain(card_ui_t *ui, const card_entry_t *card);

void card_ui_show_home(card_ui_t *ui, uint16_t due_count,
                       const uint16_t box_counts[LEITNER_BOX_COUNT],
                       uint16_t total_reviewed, uint16_t total_correct);

void card_ui_show_result(card_ui_t *ui, bool correct, uint8_t dest_box);

void card_ui_show_done(card_ui_t *ui, uint16_t reviewed,
                       uint16_t correct, uint16_t total);
