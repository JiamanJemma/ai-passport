idf_component_register(
    SRCS "leitner_app.c"
         "leitner.c"
         "card_render.c"
         "card_data.c"
         "font_cjk_16.c"
         "audio_player.c"
    INCLUDE_DIRS "."
    REQUIRES bsp esp_timer nvs_flash
    EMBED_FILES "audio_blob.bin"
)
