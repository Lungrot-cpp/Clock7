#include "board.h"
#include "clock7.h"
#include "spi0_oled.h"
#include <string.h>
typedef struct
{
    GPIO_Regs *port;
    uint32_t pin;
} Pin;
#define MP(a, b) {MOTOR_M##a##_IN##b##_PORT, MOTOR_M##a##_IN##b##_PIN}
static const Pin motor[4][4] = {{MP(0, 1), MP(0, 2), MP(0, 3), MP(0, 4)},
                                {MP(1, 1), MP(1, 2), MP(1, 3), MP(1, 4)},
                                {MP(2, 1), MP(2, 2), MP(2, 3), MP(2, 4)},
                                {MP(3, 1), MP(3, 2), MP(3, 3), MP(3, 4)}};
static const uint32_t rows[4] = {VH_H1_PIN, VH_H2_PIN, VH_H3_PIN, VH_H4_PIN};
static const uint32_t cols[4] = {VH_V1_PIN, VH_V2_PIN, VH_V3_PIN, VH_V4_PIN};
static const char labels[16] = "123A456B789C*0#D";
static volatile char queue[8];
static volatile uint8_t wr, rd;
static uint8_t scan_row, stable_count;
static uint16_t sample, last, stable;
volatile uint32_t board_ms;
volatile bool board_spi_fault;
void c7_coils(unsigned a, uint8_t mask)
{
    unsigned j;
    for (j = 0; j < 4; j++)
        if (!(mask & (1u << j)))
            DL_GPIO_clearPins(motor[a][j].port, motor[a][j].pin);
    for (j = 0; j < 4; j++)
        if (mask & (1u << j))
            DL_GPIO_setPins(motor[a][j].port, motor[a][j].pin);
}
void board_init(void)
{
    unsigned a;
    for (a = 0; a < 4; a++)
        c7_coils(a, 0);
    DL_GPIO_disableOutput(GPIOB, VH_H1_PIN | VH_H2_PIN | VH_H3_PIN | VH_H4_PIN);
    DL_GPIO_clearPins(GPIOB, VH_H1_PIN | VH_H2_PIN | VH_H3_PIN | VH_H4_PIN);
    DL_GPIO_enableOutput(GPIOB, rows[0]);
}
bool board_emergency(void)
{
    return DL_GPIO_readPins(USER_PORT, USER_USER1_PIN) == 0;
}
void board_tick(void)
{
    unsigned j;
    board_ms++;
    for (j = 0; j < 4; j++)
        if (!DL_GPIO_readPins(GPIOB, cols[j]))
            sample |= (uint16_t)(1u << (scan_row * 4 + j));
    DL_GPIO_disableOutput(GPIOB, rows[scan_row]);
    scan_row = (uint8_t)((scan_row + 1) & 3);
    DL_GPIO_enableOutput(GPIOB, rows[scan_row]);
    if (scan_row == 0)
    {
        if (sample == last)
        {
            if (stable_count < 5)
                stable_count++;
        }
        else
        {
            last = sample;
            stable_count = 0;
        }
        if (stable_count == 5 && sample != stable)
        {
            stable = sample;
            if (sample && (sample & (sample - 1)) == 0)
            {
                uint8_t next = (uint8_t)((wr + 1) & 7);
                for (j = 0; j < 16; j++)
                    if (sample == (1u << j) && next != rd)
                    {
                        queue[wr] = labels[j];
                        wr = next;
                        break;
                    }
            }
        }
        sample = 0;
    }
}
char board_key(void)
{
    char k;
    if (rd == wr)
        return 0;
    k = queue[rd];
    rd = (uint8_t)((rd + 1) & 7);
    return k;
}
void board_line(unsigned row, const char *text)
{
    static char old[4][17];
    char line[17];
    unsigned n = (unsigned)strlen(text);
    if (row > 3)
        return;
    if (n > 16)
        n = 16;
    memset(line, ' ', 16);
    memcpy(line, text, n);
    line[16] = 0;
    if (memcmp(old[row], line, 17))
    {
        OLED_ShowString(0, (uint8_t)(row * 2), (uint8_t *)line);
        memcpy(old[row], line, 17);
    }
}
