#pragma once
#define PICO_UNIQUE_BOARD_ID_SIZE_BYTES 8
struct pico_unique_board_id_t { unsigned char id[8]; };
inline void pico_get_unique_board_id(pico_unique_board_id_t *id){ for(int i = 0; i < 8; i++) id->id[i] = i; }
