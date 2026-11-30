#include "audio_player.h"
#include "bsp_audio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "audio_player";

extern const uint8_t audio_blob_start[] asm("_binary_audio_blob_bin_start");
extern const uint8_t audio_blob_end[]   asm("_binary_audio_blob_bin_end");

static volatile bool s_playing = false;
static volatile bool s_stop_req = false;
static volatile uint16_t s_card_idx = 0;
static TaskHandle_t s_task = NULL;

#define CHUNK_BYTES 1024
#define SAMPLE_RATE 8000
#define BITS        16
#define CHANNELS    1

static void play_task(void *arg) {
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        uint16_t idx = s_card_idx;
        s_stop_req = false;
        s_playing = true;

        const uint8_t *blob = audio_blob_start;
        uint32_t count;
        memcpy(&count, blob, 4);

        if (idx >= count) {
            ESP_LOGW(TAG, "card %u out of range (%u)", idx, (unsigned)count);
            s_playing = false;
            continue;
        }

        uint32_t offset, length;
        memcpy(&offset, blob + 4 + idx * 8, 4);
        memcpy(&length, blob + 4 + idx * 8 + 4, 4);

        if (length == 0 || offset + length > (uint32_t)(audio_blob_end - audio_blob_start)) {
            s_playing = false;
            continue;
        }

        bsp_audio_set_format(SAMPLE_RATE, BITS, CHANNELS);
        bsp_audio_set_volume(80);

        const uint8_t *pcm = blob + offset;
        size_t remaining = length;

        while (remaining > 0 && !s_stop_req) {
            size_t chunk = remaining < CHUNK_BYTES ? remaining : CHUNK_BYTES;
            bsp_audio_write(pcm, chunk);
            pcm += chunk;
            remaining -= chunk;
        }

        s_playing = false;
    }
}

esp_err_t audio_player_init(void) {
    if (s_task) return ESP_OK;
    BaseType_t ret = xTaskCreate(play_task, "audio_play", 4096, NULL, 4, &s_task);
    return ret == pdPASS ? ESP_OK : ESP_FAIL;
}

void audio_player_play(uint16_t card_index) {
    if (!s_task) return;
    if (s_playing) {
        s_stop_req = true;
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    s_card_idx = card_index;
    xTaskNotifyGive(s_task);
}

void audio_player_stop(void) {
    s_stop_req = true;
}

bool audio_player_is_playing(void) {
    return s_playing;
}
