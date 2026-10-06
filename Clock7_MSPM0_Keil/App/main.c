#include "clock7.h"
#include "board.h"
#include "storage.h"
#include "rtc.h"
#include "spi0_oled.h"
#include <stdio.h>
#include <string.h>
static C7 clock7;
static volatile bool emergency_event;
static const char *axis_name[4] = {"HT", "HO", "MT", "MO"};
typedef enum
{
    CAL,
    TIMESET,
    RUN,
    STEPS,
    RATE
} Page;
static Page page = CAL;
static unsigned selected, jog_index = 1, entry_len;
static const int jog_amount[3] = {1, 8, 64};
static char entry[5];
static bool rtc_present, rtc_valid, save_failed;
static uint32_t message_until;
static char message[17];
static uint32_t lock(void)
{
    uint32_t p = __get_PRIMASK();
    __disable_irq();
    return p;
}
static void unlock(uint32_t p)
{
    __set_PRIMASK(p);
}
static void tell(const char *s)
{
    snprintf(message, sizeof(message), "%s", s);
    message_until = board_ms + 2000;
}
static bool idle(void)
{
    uint32_t p = lock();
    bool value = !c7_busy(&clock7);
    unlock(p);
    if (!value)
        tell("WAIT FOR MOTOR");
    return value;
}
static void save(void)
{
    C7Config cfg;
    uint32_t p = lock();
    unsigned a;
    cfg = clock7.cfg;
    for (a = 0; a < 4; a++)
        c7_coils(a, 0);
    unlock(p);
    save_failed = !storage_save(&cfg);
    if (save_failed)
        tell("FLASH SAVE FAIL");
}
static void calibrate(void)
{
    uint32_t p = lock();
    c7_stop(&clock7);
    unlock(p);
    selected = 0;
    page = CAL;
    entry_len = 0;
}
void SysTick_Handler(void)
{
    static unsigned stop_count;
    board_tick();
    if (board_emergency())
    {
        if (stop_count < 3)
            stop_count++;
        if (stop_count >= 3)
        {
            c7_stop(&clock7);
            if (stop_count == 3)
            {
                emergency_event = true;
                stop_count++;
            }
            return;
        }
    }
    else
        stop_count = 0;
    c7_tick(&clock7);
}
static void key(char k)
{
    uint32_t p;
    bool ok;
    unsigned h, m;
    if (k == '*')
    {
        calibrate();
        tell("STOP - REZERO");
        return;
    }
    switch (page)
    {
    case CAL:
        if (k >= '1' && k <= '4')
        {
            if (idle())
                selected = (unsigned)(k - '1');
        }
        else if (k == 'A')
            jog_index = (jog_index + 1) % 3;
        else if (k == '7' || k == '9')
        {
            p = lock();
            ok = c7_jog(&clock7, selected, (k == '7' ? -1 : 1) * jog_amount[jog_index]);
            clock7.calibrated &= (uint8_t)~(1u << selected);
            unlock(p);
            if (!ok)
                tell("WAIT FOR MOTOR");
        }
        else if (k == 'B' && idle())
        {
            p = lock();
            clock7.cfg.direction[selected] *= -1;
            clock7.calibrated &= (uint8_t)~(1u << selected);
            unlock(p);
            tell("DIRECTION FLIP");
        }
        else if (k == '6' && idle())
        {
            p = lock();
            ok = c7_next(&clock7, selected);
            unlock(p);
            tell(ok ? "NEXT DIGIT TEST" : "ZERO AXIS FIRST");
        }
        else if (k == 'C' && idle())
        {
            p = lock();
            ok = c7_jog(&clock7, selected, (int32_t)clock7.cfg.steps[selected]);
            unlock(p);
            if (ok)
                tell("ONE TURN TEST");
        }
        else if (k == 'D' && idle())
        {
            p = lock();
            c7_stop(&clock7);
            unlock(p);
            page = STEPS;
        }
        else if (k == '#' && idle())
        {
            p = lock();
            ok = c7_zero(&clock7, selected);
            unlock(p);
            if (ok)
            {
                if (clock7.calibrated == 15)
                {
                    save();
                    page = TIMESET;
                    entry_len = 0;
                }
                else
                {
                    do
                    {
                        selected = (selected + 1) % 4;
                    } while (clock7.calibrated & (1u << selected));
                }
            }
        }
        break;
    case STEPS:
        if (k == '4' || k == '6' || k == '7' || k == '9')
        {
            int n = (int)clock7.cfg.steps[selected] + (k == '4'   ? -1
                                                       : k == '6' ? 1
                                                       : k == '7' ? -10
                                                                  : 10);
            if (n >= (int)C7_MIN_STEPS && n <= (int)C7_MAX_STEPS)
                clock7.cfg.steps[selected] = (uint32_t)n;
        }
        else if (k == '0')
            clock7.cfg.steps[selected] = C7_DEFAULT_STEPS;
        else if (k == '#')
        {
            save();
            page = CAL;
            tell("REZERO ALL AXES");
        }
        break;
    case TIMESET:
        if (k >= '0' && k <= '9')
        {
            if (entry_len == 4)
                entry_len = 0;
            entry[entry_len++] = k;
            entry[entry_len] = 0;
        }
        else if (k == 'A')
            entry_len = 0;
        else if (k == 'B')
            calibrate();
        else if (k == '#' && idle())
        {
            uint32_t seconds = clock7.seconds;
            if (entry_len != 0 && entry_len != 4)
            {
                tell("ENTER 4 DIGITS");
                break;
            }
            if (entry_len == 4)
            {
                h = (unsigned)(entry[0] - '0') * 10 + (unsigned)(entry[1] - '0');
                m = (unsigned)(entry[2] - '0') * 10 + (unsigned)(entry[3] - '0');
                if (h > 23 || m > 59)
                {
                    tell("INVALID HHMM");
                    break;
                }
                seconds = h * 3600 + m * 60;
                if (rtc_present)
                {
                    rtc_valid = rtc_write(seconds);
                    if (!rtc_valid)
                        tell("RTC WRITE FAIL");
                }
            }
            else if (rtc_present)
            {
                rtc_valid = rtc_read(&seconds);
            }
            p = lock();
            ok = c7_start(&clock7, seconds);
            unlock(p);
            if (ok)
                page = RUN;
            else
                tell("CALIBRATE FIRST");
        }
        break;
    case RUN:
        if (k == 'B')
        {
            calibrate();
            break;
        }
        if ((k == 'A' || k == 'D') && idle())
        {
            p = lock();
            clock7.running = false;
            unlock(p);
            page = k == 'A' ? TIMESET : RATE;
            entry_len = 0;
        }
        break;
    case RATE:
        if (k == '4' || k == '6' || k == '7' || k == '9')
        {
            int n = clock7.cfg.ppm + (k == '4' ? -10 : k == '6' ? 10 : k == '7' ? -100 : 100);
            if (n >= -2000 && n <= 2000)
                clock7.cfg.ppm = n;
        }
        else if (k == '0')
            clock7.cfg.ppm = 0;
        else if (k == '#')
        {
            save();
            page = RUN;
            p = lock();
            (void)c7_start(&clock7, clock7.seconds);
            unlock(p);
        }
        break;
    }
}
static void display(void)
{
    C7 c;
    char a[40], b[40], d[40], e[40];
    uint32_t p = lock();
    c = clock7;
    unlock(p);
    switch (page)
    {
    case CAL:
        snprintf(a, sizeof(a), "CAL %s ZERO %X", axis_name[selected], c.calibrated);
        snprintf(b, sizeof(b), "JOG:%u DIR:%c", (unsigned)jog_amount[jog_index],
                 c.cfg.direction[selected] > 0 ? '+' : '-');
        snprintf(d, sizeof(d), "7:- 9:+ #:ZERO");
        snprintf(e, sizeof(e), "1-4 AX A:J B:DIR");
        break;
    case STEPS:
        snprintf(a, sizeof(a), "%s STEPS/REV", axis_name[selected]);
        snprintf(b, sizeof(b), "%lu HALF STEPS", (unsigned long)c.cfg.steps[selected]);
        snprintf(d, sizeof(d), "4/6:1 7/9:10");
        snprintf(e, sizeof(e), "0:8192 #:SAVE");
        break;
    case TIMESET:
        snprintf(a, sizeof(a), "SET TIME HHMM");
        if (entry_len)
            snprintf(b, sizeof(b), "INPUT %-4s", entry);
        else
            snprintf(b, sizeof(b), "TIME %02lu:%02lu", (unsigned long)c.seconds / 3600,
                     (unsigned long)c.seconds / 60 % 60);
        snprintf(d, sizeof(d), "#:RUN A:CLEAR");
        snprintf(e, sizeof(e), "B:CAL  RTC:%s", rtc_present ? (rtc_valid ? "OK" : "BAD") : "NONE");
        break;
    case RUN:
        snprintf(a, sizeof(a), "CLOCK7 %s", rtc_valid ? "RTC" : "XTAL");
        snprintf(b, sizeof(b), "%02lu:%02lu:%02lu", (unsigned long)c.seconds / 3600,
                 (unsigned long)c.seconds / 60 % 60, (unsigned long)c.seconds % 60);
        snprintf(d, sizeof(d), "%s", c7_busy(&c) ? "MOVING" : "READY");
        snprintf(e, sizeof(e), "A:SET B:CAL D:PPM");
        break;
    default:
        snprintf(a, sizeof(a), "XTAL RATE PPM");
        snprintf(b, sizeof(b), "%+ld", (long)c.cfg.ppm);
        snprintf(d, sizeof(d), "4/6:10 7/9:100");
        snprintf(e, sizeof(e), "0:RESET #:SAVE");
        break;
    }
    if ((int32_t)(message_until - board_ms) > 0)
        snprintf(e, sizeof(e), "%s", message);
    else if (save_failed)
        snprintf(e, sizeof(e), "FLASH SAVE FAIL");
    board_line(0, a);
    board_line(1, b);
    board_line(2, d);
    board_line(3, e);
}
int main(void)
{
    C7Config cfg;
    uint32_t next_display = 0, next_rtc = 0;
    bool oled_failed = false;
    SYSCFG_DL_init();
    board_init();
    (void)storage_load(&cfg);
    c7_init(&clock7, &cfg);
    OLED_Init();
    OLED_Clear();
    rtc_init();
    rtc_present = rtc_probe();
    if (rtc_present)
        rtc_valid = rtc_read(&clock7.seconds);
    if (SysTick_Config(CPUCLK_FREQ / 1000u))
    {
        for (;;)
        {
        }
    }
    for (;;)
    {
        char k;
        if (emergency_event)
        {
            uint32_t p = lock();
            emergency_event = false;
            unlock(p);
            calibrate();
            while (board_key())
            {
            }
            tell("USER STOP REZERO");
        }
        if (board_spi_fault && !oled_failed)
        {
            oled_failed = true;
            calibrate(); /* fail stopped if UI transport fails */
        }
        while ((k = board_key()) != 0)
            if (!oled_failed)
                key(k);
        if ((int32_t)(board_ms - next_rtc) >= 0)
        {
            next_rtc = board_ms + 1000;
            if (rtc_present)
            {
                uint32_t sec;
                bool valid = rtc_read(&sec);
                rtc_valid = valid;
                if (valid && page == RUN)
                {
                    uint32_t p = lock();
                    clock7.seconds = sec;
                    clock7.subsecond = 0;
                    unlock(p);
                }
            }
        }
        if ((int32_t)(board_ms - next_display) >= 0)
        {
            next_display = board_ms + 100;
            if (!oled_failed)
                display();
        }
        __WFI();
    }
}
