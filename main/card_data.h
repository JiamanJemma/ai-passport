#pragma once
#include <stdint.h>
#include <stddef.h>

typedef enum {
    CARD_VOCAB = 0,
    CARD_EXPRESSION,
    CARD_CONNECTOR,
    CARD_GRAMMAR,
    CARD_TEMPLATE,
    CARD_HIGHLIGHT,
    CARD_QUIZ,
} card_type_t;

typedef enum {
    DIFF_BASIC = 0,
    DIFF_CORE,
    DIFF_ADVANCED,
} card_difficulty_t;

typedef struct {
    const char *id;
    card_type_t type;
    card_difficulty_t difficulty;
    const char *front;
    const char *back;
    const char *example;
    const char *explanation;
} card_entry_t;

#define CARD_COUNT 285

extern const card_entry_t g_cards[CARD_COUNT];
