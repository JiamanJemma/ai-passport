// main/leitner_app.c — IELTS Leitner flashcard review application.
// Replaces the demo menu as the sole application on the device.
// UI is fully custom per the mandatory redesign rule.
#include "bsp_i2c.h"
#include "bsp_display.h"
#include "bsp_button.h"
#include "bsp_audio.h"
#include "bsp_battery.h"
#include "audio_player.h"
#include "card_data.h"
#include "card_render.h"
#include "leitner.h"
#include "lvgl.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static const char *TAG = "leitner_app";

#define INPUT_QUEUE_DEPTH 8
#define MAX_DUE_CARDS     300

typedef enum {
    APP_HOME = 0,
    APP_REVIEW,
    APP_DONE,
} app_state_t;

typedef struct {
    bsp_btn_t btn;
    bsp_btn_ev_t event;
} input_event_t;

static leitner_ctx_t s_ctx;
static card_ui_t s_ui;
static app_state_t s_state;
static QueueHandle_t s_input_queue;

static uint16_t s_due_indices[MAX_DUE_CARDS];
static size_t s_due_count;
static size_t s_current;
static uint16_t s_session_correct;
static uint16_t s_session_reviewed;
static lv_timer_t *s_advance_timer;

static void show_home(void) {
    uint16_t box_counts[LEITNER_BOX_COUNT];
    uint16_t total_reviewed, total_correct;
    leitner_stats(&s_ctx, box_counts, &total_reviewed, &total_correct);

    s_due_count = leitner_get_due(&s_ctx, s_due_indices, MAX_DUE_CARDS);

    card_ui_show_home(&s_ui, (uint16_t)s_due_count, box_counts,
                      total_reviewed, total_correct);
    s_state = APP_HOME;
}

static void start_review(void) {
    s_due_count = leitner_get_due(&s_ctx, s_due_indices, MAX_DUE_CARDS);
    if (s_due_count == 0) return;

    s_current = 0;
    s_session_correct = 0;
    s_session_reviewed = 0;
    s_state = APP_REVIEW;

    uint16_t ci = s_due_indices[s_current];
    card_ui_show_front(&s_ui, &g_cards[ci],
                       s_ctx.states[ci].box,
                       (uint16_t)s_current, (uint16_t)s_due_count);
    audio_player_play(ci);
}

static void advance_timer_cb(lv_timer_t *timer) {
    (void)timer;
    lv_timer_delete(s_advance_timer);
    s_advance_timer = NULL;

    s_current++;
    if (s_current >= s_due_count) {
        s_ctx.today++;
        leitner_save(&s_ctx);
        ESP_LOGI(TAG, "Session done, day advanced to %u", (unsigned)s_ctx.today);
        card_ui_show_done(&s_ui, s_session_reviewed, s_session_correct,
                          (uint16_t)s_due_count);
        s_state = APP_DONE;
        return;
    }

    uint16_t ci = s_due_indices[s_current];
    lv_obj_set_style_text_color(s_ui.front_word, lv_color_hex(0xE8E8E8), 0);
    card_ui_show_front(&s_ui, &g_cards[ci],
                       s_ctx.states[ci].box,
                       (uint16_t)s_current, (uint16_t)s_due_count);
    audio_player_play(ci);
}

static void show_result_and_advance(bool correct, uint8_t dest_box) {
    card_ui_show_result(&s_ui, correct, dest_box);
    s_ui.layer = LAYER_EXPLAIN;
    if (s_advance_timer) lv_timer_delete(s_advance_timer);
    s_advance_timer = lv_timer_create(advance_timer_cb, 800, NULL);
    lv_timer_set_repeat_count(s_advance_timer, 1);

    leitner_save(&s_ctx);
}

static void handle_home_key(bsp_btn_t btn, bsp_btn_ev_t ev) {
    if (ev == BSP_BTN_CLICK && btn == BSP_BTN_OK) {
        if (s_due_count > 0) start_review();
    }
    if (ev == BSP_BTN_CLICK && (btn == BSP_BTN_UP || btn == BSP_BTN_DOWN)) {
        s_ctx.today++;
        leitner_save(&s_ctx);
        show_home();
        ESP_LOGI(TAG, "Day advanced to %u", (unsigned)s_ctx.today);
    }
}

static void handle_review_key(bsp_btn_t btn, bsp_btn_ev_t ev) {
    if (ev == BSP_BTN_LONG && btn == BSP_BTN_OK) {
        leitner_save(&s_ctx);
        show_home();
        return;
    }
    if (ev != BSP_BTN_CLICK) return;

    uint16_t ci = s_due_indices[s_current];
    const card_entry_t *card = &g_cards[ci];

    switch (s_ui.layer) {
    case LAYER_FRONT:
        if (btn == BSP_BTN_OK) {
            audio_player_stop();
            card_ui_show_back(&s_ui, card);
        } else if (btn == BSP_BTN_DOWN) {
            audio_player_stop();
            leitner_mark_correct(&s_ctx, ci);
            s_session_correct++;
            s_session_reviewed++;
            uint8_t nb = s_ctx.states[ci].box;
            show_result_and_advance(true, nb);
        } else if (btn == BSP_BTN_UP) {
            audio_player_play(ci);
        }
        break;

    case LAYER_BACK:
        if (btn == BSP_BTN_DOWN || btn == BSP_BTN_OK) {
            audio_player_stop();
            leitner_mark_correct(&s_ctx, ci);
            s_session_correct++;
            s_session_reviewed++;
            uint8_t new_box = s_ctx.states[ci].box;
            show_result_and_advance(true, new_box);
        } else if (btn == BSP_BTN_UP) {
            audio_player_stop();
            leitner_mark_wrong(&s_ctx, ci);
            s_session_reviewed++;
            show_result_and_advance(false, 0);
        }
        break;

    case LAYER_EXPLAIN:
        break;
    }
}

static void handle_done_key(bsp_btn_t btn, bsp_btn_ev_t ev) {
    if (ev != BSP_BTN_CLICK) return;
    if (btn == BSP_BTN_OK) {
        show_home();
    } else if (btn == BSP_BTN_UP || btn == BSP_BTN_DOWN) {
        s_ctx.today++;
        leitner_save(&s_ctx);
        show_home();
        ESP_LOGI(TAG, "Day advanced to %u (from done)", (unsigned)s_ctx.today);
    }
}

static void process_input(const input_event_t *input) {
    static const char *state_names[] = {"HOME", "REVIEW", "DONE"};
    static const char *btn_names[] = {"UP", "OK", "DN"};
    const char *sn = s_state < 3 ? state_names[s_state] : "?";
    const char *bn = input->btn < 3 ? btn_names[input->btn] : "?";
    ESP_LOGI(TAG, "BTN %s %s state=%s", bn,
             input->event == BSP_BTN_CLICK ? "click" : "long", sn);

    if (!bsp_lvgl_lock(500)) return;

    switch (s_state) {
    case APP_HOME:   handle_home_key(input->btn, input->event); break;
    case APP_REVIEW: handle_review_key(input->btn, input->event); break;
    case APP_DONE:   handle_done_key(input->btn, input->event); break;
    }

    bsp_lvgl_unlock();
}

static void input_task(void *arg) {
    (void)arg;
    input_event_t input;
    for (;;) {
        if (xQueueReceive(s_input_queue, &input, portMAX_DELAY) == pdTRUE) {
            process_input(&input);
        }
    }
}

static void on_key(bsp_btn_t btn, bsp_btn_ev_t ev, void *user) {
    (void)user;
    if (!s_input_queue) return;
    if (ev == BSP_BTN_RELEASE) return;
    const input_event_t input = { .btn = btn, .event = ev };
    (void)xQueueSend(s_input_queue, &input, 0);
}

void app_main(void) {
    ESP_LOGI(TAG, "IELTS Leitner Review starting");

    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS partition issue (%s), erasing", esp_err_to_name(ret));
        nvs_flash_erase();
        ret = nvs_flash_init();
    }
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "NVS init failed: %s", esp_err_to_name(ret));
    }

    bsp_i2c_init();

    if (bsp_display_init() != ESP_OK || !bsp_lvgl_init()) {
        ESP_LOGE(TAG, "Display init failed");
        return;
    }
    bsp_display_backlight(100);

    bsp_audio_init();
    audio_player_init();

    if (leitner_init(&s_ctx, CARD_COUNT) != ESP_OK) {
        ESP_LOGE(TAG, "Leitner init failed");
        return;
    }
    esp_err_t load_err = leitner_load(&s_ctx);
    if (load_err != ESP_OK) {
        ESP_LOGW(TAG, "Load failed (%s), starting fresh", esp_err_to_name(load_err));
    }
    if (s_ctx.today == 0) s_ctx.today = 1;

    ESP_LOGI(TAG, "Loaded %u cards, day %u", (unsigned)CARD_COUNT, (unsigned)s_ctx.today);

    s_input_queue = xQueueCreate(INPUT_QUEUE_DEPTH, sizeof(input_event_t));
    if (!s_input_queue) {
        ESP_LOGE(TAG, "Queue create failed");
        return;
    }
    xTaskCreate(input_task, "leitner_input", 4096, NULL, 5, NULL);

    if (bsp_button_init(on_key, NULL) != ESP_OK) {
        ESP_LOGE(TAG, "Button init failed");
    }

    if (bsp_lvgl_lock(1000)) {
        card_ui_create(&s_ui);
        show_home();
        bsp_lvgl_unlock();
    }

    ESP_LOGI(TAG, "Ready");
}
