#ifndef C7_BOARD_H
#define C7_BOARD_H
#include "ti_msp_dl_config.h"
void board_init(void);
void board_tick(void);
char board_key(void);
bool board_emergency(void);
void board_line(unsigned row, const char *text);
extern volatile uint32_t board_ms;
extern volatile bool board_spi_fault;
#endif
