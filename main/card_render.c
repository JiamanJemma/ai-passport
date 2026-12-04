#include "card_render.h"
#include "ui_pixel.h"
#include "esp_log.h"
#include <stdio.h>
#include <string.h>

LV_FONT_DECLARE(font_cjk_16);

static const char *TAG = "card_render";

#define SCREEN_W 240
#define SCREEN_H 320
#define HEADER_H 36
#define HINT_H   30
#define CONTENT_Y (HEADER_H + 4)
#define CONTENT_H (SCREEN_H - HEADER_H - HINT_H - 12)

#define CLR_BG      0x1A1A2E
#define CLR_CARD    0x16213E
#define CLR_ACCENT  0x7B68EE
#define CLR_TEXT    0xE8E8E8
#define CLR_DIM     0x888899
#define CLR_GREEN   0x4ADE80
#define CLR_RED     0xF87171
#define CLR_YELLOW  0xFBBF24

static const char *type_name(card_type_t t) {
    switch (t) {
    case CARD_VOCAB:      return "Vocab";
    case CARD_EXPRESSION: return "Expression";
    case CARD_CONNECTOR:  return "Connector";
    case CARD_GRAMMAR:    return "Grammar";
    case CARD_TEMPLATE:   return "Template";
    case CARD_HIGHLIGHT:  return "Highlight";
    case CARD_QUIZ:       return "Quiz";
    default:              return "Card";
    }
}

static const char *diff_name(card_difficulty_t d) {
    switch (d) {
    case DIFF_BASIC:    return "Basic";
    case DIFF_CORE:     return "Core";
    case DIFF_ADVANCED: return "Advanced";
    default:            return "";
    }
}

static lv_obj_t *make_label(lv_obj_t *parent, const lv_font_t *font,
                            uint32_t color, lv_text_align_t align) {
    lv_obj_t *lbl = lv_label_create(parent);
    lv_obj_set_style_text_color(lbl, lv_color_hex(color), 0);
    if (font) lv_obj_set_style_text_font(lbl, font, 0);
    lv_obj_set_style_text_align(lbl, align, 0);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(lbl, SCREEN_W - 24);
    return lbl;
}

void card_ui_create(card_ui_t *ui) {
    memset(ui, 0, sizeof(*ui));
    ui->scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(ui->scr, lv_color_hex(CLR_BG), 0);
    lv_obj_set_style_bg_opa(ui->scr, LV_OPA_COVER, 0);
    lv_obj_set_scrollbar_mode(ui->scr, LV_SCROLLBAR_MODE_OFF);

    ui->header_label = lv_label_create(ui->scr);
    lv_obj_set_style_text_color(ui->header_label, lv_color_hex(CLR_ACCENT), 0);
    lv_obj_set_style_text_font(ui->header_label, &lv_font_montserrat_14, 0);
    lv_obj_align(ui->header_label, LV_ALIGN_TOP_LEFT, 8, 8);

    ui->progress_bar = lv_bar_create(ui->scr);
    lv_obj_set_size(ui->progress_bar, SCREEN_W - 16, 4);
    lv_obj_align(ui->progress_bar, LV_ALIGN_TOP_LEFT, 8, HEADER_H - 2);
    lv_obj_set_style_bg_color(ui->progress_bar, lv_color_hex(0x333355), LV_PART_MAIN);
    lv_obj_set_style_bg_color(ui->progress_bar, lv_color_hex(CLR_ACCENT), LV_PART_INDICATOR);
    lv_bar_set_range(ui->progress_bar, 0, 100);

    ui->content_panel = lv_obj_create(ui->scr);
    lv_obj_set_size(ui->content_panel, SCREEN_W - 12, CONTENT_H);
    lv_obj_set_pos(ui->content_panel, 6, CONTENT_Y);
    lv_obj_set_style_bg_color(ui->content_panel, lv_color_hex(CLR_CARD), 0);
    lv_obj_set_style_bg_opa(ui->content_panel, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(ui->content_panel, 8, 0);
    lv_obj_set_style_border_width(ui->content_panel, 0, 0);
    lv_obj_set_style_pad_all(ui->content_panel, 10, 0);
    lv_obj_set_scrollbar_mode(ui->content_panel, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_scroll_dir(ui->content_panel, LV_DIR_VER);
    lv_obj_set_flex_flow(ui->content_panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_flex_main_place(ui->content_panel, LV_FLEX_ALIGN_START, 0);
    lv_obj_set_style_pad_row(ui->content_panel, 6, 0);

    ui->front_word = make_label(ui->content_panel, &lv_font_montserrat_24,
                                CLR_TEXT, LV_TEXT_ALIGN_CENTER);
    lv_obj_add_flag(ui->front_word, LV_OBJ_FLAG_HIDDEN);

    ui->back_word = make_label(ui->content_panel, &lv_font_montserrat_18,
                               CLR_ACCENT, LV_TEXT_ALIGN_LEFT);
    lv_obj_add_flag(ui->back_word, LV_OBJ_FLAG_HIDDEN);

    ui->back_meaning = make_label(ui->content_panel, &font_cjk_16,
                                  CLR_TEXT, LV_TEXT_ALIGN_LEFT);
    lv_obj_add_flag(ui->back_meaning, LV_OBJ_FLAG_HIDDEN);

    ui->back_example = make_label(ui->content_panel, &font_cjk_16,
                                  CLR_DIM, LV_TEXT_ALIGN_LEFT);
    lv_obj_add_flag(ui->back_example, LV_OBJ_FLAG_HIDDEN);

    ui->explain_text = make_label(ui->content_panel, &font_cjk_16,
                                  CLR_TEXT, LV_TEXT_ALIGN_LEFT);
    lv_obj_add_flag(ui->explain_text, LV_OBJ_FLAG_HIDDEN);

    ui->box_indicator = lv_label_create(ui->scr);
    lv_obj_set_style_text_color(ui->box_indicator, lv_color_hex(CLR_DIM), 0);
    lv_obj_set_style_text_font(ui->box_indicator, &lv_font_montserrat_12, 0);
    lv_obj_align(ui->box_indicator, LV_ALIGN_BOTTOM_LEFT, 8, -HINT_H - 4);

    ui->hint_label = lv_label_create(ui->scr);
    lv_obj_set_style_text_color(ui->hint_label, lv_color_hex(CLR_DIM), 0);
    lv_obj_set_style_text_font(ui->hint_label, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_align(ui->hint_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(ui->hint_label, SCREEN_W);
    lv_obj_align(ui->hint_label, LV_ALIGN_BOTTOM_MID, 0, -6);

    ui->layer = LAYER_FRONT;
    lv_screen_load(ui->scr);
}

void card_ui_destroy(card_ui_t *ui) {
    if (ui->scr) {
        lv_obj_delete(ui->scr);
        memset(ui, 0, sizeof(*ui));
    }
}

static void hide_all_content(card_ui_t *ui) {
    lv_obj_add_flag(ui->front_word, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ui->back_word, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ui->back_meaning, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ui->back_example, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ui->explain_text, LV_OBJ_FLAG_HIDDEN);
}

void card_ui_show_front(card_ui_t *ui, const card_entry_t *card,
                        uint8_t box, uint16_t current, uint16_t total) {
    char buf[48];
    snprintf(buf, sizeof(buf), "IELTS  %u/%u", (unsigned)current + 1, (unsigned)total);
    lv_label_set_text(ui->header_label, buf);

    if (total > 0) {
        lv_bar_set_value(ui->progress_bar, (int32_t)(current + 1) * 100 / total, LV_ANIM_ON);
    }

    hide_all_content(ui);
    lv_obj_set_style_flex_main_place(ui->content_panel, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_clear_flag(ui->front_word, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(ui->front_word, card->front);

    static const char *box_chars[] = {
        "Box: * . . . .",
        "Box: . * . . .",
        "Box: . . * . .",
        "Box: . . . * .",
        "Box: . . . . *",
    };
    if (box < LEITNER_BOX_COUNT) {
        lv_label_set_text(ui->box_indicator, box_chars[box]);
    }

    lv_label_set_text(ui->hint_label, "DN: got it  OK: flip  UP: play");
    lv_obj_scroll_to_y(ui->content_panel, 0, LV_ANIM_OFF);
    ui->layer = LAYER_FRONT;
}

void card_ui_show_back(card_ui_t *ui, const card_entry_t *card) {
    hide_all_content(ui);
    lv_obj_set_style_flex_main_place(ui->content_panel, LV_FLEX_ALIGN_START, 0);

    lv_obj_clear_flag(ui->back_word, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(ui->back_word, card->front);

    lv_obj_clear_flag(ui->back_meaning, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(ui->back_meaning, card->back);

    if (card->example && card->example[0]) {
        lv_obj_clear_flag(ui->back_example, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(ui->back_example, card->example);
    }

    char tag[64];
    snprintf(tag, sizeof(tag), "[%s / %s]",
             type_name(card->type), diff_name(card->difficulty));
    lv_obj_clear_flag(ui->explain_text, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(ui->explain_text, tag);
    lv_obj_set_style_text_color(ui->explain_text, lv_color_hex(CLR_DIM), 0);

    lv_label_set_text(ui->hint_label, "DN/OK: got it  UP: forgot");
    lv_obj_scroll_to_y(ui->content_panel, 0, LV_ANIM_OFF);
    ui->layer = LAYER_BACK;
}

void card_ui_show_explain(card_ui_t *ui, const card_entry_t *card) {
    hide_all_content(ui);
    lv_obj_set_style_flex_main_place(ui->content_panel, LV_FLEX_ALIGN_START, 0);

    lv_obj_clear_flag(ui->explain_text, LV_OBJ_FLAG_HIDDEN);

    char buf[512];
    int pos = 0;

    pos += snprintf(buf + pos, sizeof(buf) - pos, "%s\n", card->front);
    pos += snprintf(buf + pos, sizeof(buf) - pos, "%s\n", card->back);

    if (card->example && card->example[0]) {
        pos += snprintf(buf + pos, sizeof(buf) - pos, "\nEx: %s\n", card->example);
    }

    if (card->explanation && card->explanation[0]) {
        pos += snprintf(buf + pos, sizeof(buf) - pos, "\n%s\n", card->explanation);
    }

    snprintf(buf + pos, sizeof(buf) - pos, "\n[%s / %s]  %s",
             type_name(card->type), diff_name(card->difficulty), card->id);

    lv_label_set_text(ui->explain_text, buf);

    lv_label_set_text(ui->hint_label, "UP: got it  DN: forgot");
    lv_obj_scroll_to_y(ui->content_panel, 0, LV_ANIM_OFF);
    ui->layer = LAYER_EXPLAIN;
}

void card_ui_show_home(card_ui_t *ui, uint16_t due_count,
                       const uint16_t box_counts[LEITNER_BOX_COUNT],
                       uint16_t total_reviewed, uint16_t total_correct) {
    lv_label_set_text(ui->header_label, "IELTS Review");
    lv_bar_set_value(ui->progress_bar, 0, LV_ANIM_OFF);

    hide_all_content(ui);
    lv_obj_set_style_flex_main_place(ui->content_panel, LV_FLEX_ALIGN_START, 0);
    lv_obj_clear_flag(ui->explain_text, LV_OBJ_FLAG_HIDDEN);

    char buf[256];
    int accuracy = (total_reviewed > 0)
        ? (int)((uint32_t)total_correct * 100 / total_reviewed) : 0;

    uint16_t total_cards = 0;
    for (int i = 0; i < LEITNER_BOX_COUNT; i++) total_cards += box_counts[i];

    snprintf(buf, sizeof(buf),
        "IELTS Vocabulary\n"
        "Total: %u words\n\n"
        "Today: %u due\n\n"
        "New:%u  Learning:%u\n"
        "Review:%u  Good:%u\n"
        "Mastered:%u\n\n"
        "Accuracy: %d%%",
        (unsigned)total_cards,
        (unsigned)due_count,
        (unsigned)box_counts[0], (unsigned)box_counts[1],
        (unsigned)box_counts[2], (unsigned)box_counts[3],
        (unsigned)box_counts[4],
        accuracy);

    lv_label_set_text(ui->explain_text, buf);

    lv_label_set_text(ui->box_indicator, "");

    if (due_count > 0) {
        lv_label_set_text(ui->hint_label, "OK: start  UP/DN: next day");
    } else {
        lv_label_set_text(ui->hint_label, "Done today!  UP/DN: next day");
    }
    ui->layer = LAYER_FRONT;
}

void card_ui_show_result(card_ui_t *ui, bool correct, uint8_t dest_box) {
    hide_all_content(ui);
    lv_obj_set_style_flex_main_place(ui->content_panel, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_clear_flag(ui->front_word, LV_OBJ_FLAG_HIDDEN);

    static const char *box_names[] = {"New", "Learning", "Review", "Good", "Mastered"};
    char buf[64];
    if (correct) {
        snprintf(buf, sizeof(buf), "OK!\n-> %s",
                 dest_box < LEITNER_BOX_COUNT ? box_names[dest_box] : "?");
        lv_obj_set_style_text_color(ui->front_word, lv_color_hex(CLR_GREEN), 0);
    } else {
        snprintf(buf, sizeof(buf), "Again\n-> %s", box_names[0]);
        lv_obj_set_style_text_color(ui->front_word, lv_color_hex(CLR_RED), 0);
    }
    lv_label_set_text(ui->front_word, buf);
    lv_label_set_text(ui->hint_label, "");
    lv_label_set_text(ui->box_indicator, "");
}

void card_ui_show_done(card_ui_t *ui, uint16_t reviewed,
                       uint16_t correct, uint16_t total) {
    lv_label_set_text(ui->header_label, "Session Complete");
    lv_bar_set_value(ui->progress_bar, 100, LV_ANIM_ON);

    hide_all_content(ui);
    lv_obj_set_style_flex_main_place(ui->content_panel, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_clear_flag(ui->explain_text, LV_OBJ_FLAG_HIDDEN);

    int accuracy = (reviewed > 0)
        ? (int)((uint32_t)correct * 100 / reviewed) : 0;

    char buf[128];
    snprintf(buf, sizeof(buf),
        "Reviewed: %u / %u\n"
        "Correct: %u\n"
        "Accuracy: %d%%\n\n"
        "Great work!",
        (unsigned)reviewed, (unsigned)total,
        (unsigned)correct, accuracy);

    lv_label_set_text(ui->explain_text, buf);

    lv_label_set_text(ui->box_indicator, "");
    lv_label_set_text(ui->hint_label, "OK: back to home");
    ui->layer = LAYER_FRONT;
}
