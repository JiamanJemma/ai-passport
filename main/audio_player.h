#pragma once
#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

esp_err_t audio_player_init(void);
void audio_player_play(uint16_t card_index);
void audio_player_stop(void);
bool audio_player_is_playing(void);
