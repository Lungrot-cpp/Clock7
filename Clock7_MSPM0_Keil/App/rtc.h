#ifndef C7_RTC_H
#define C7_RTC_H
#include <stdint.h>
#include <stdbool.h>
void rtc_init(void);
bool rtc_probe(void);
bool rtc_read(uint32_t *seconds);
bool rtc_write(uint32_t seconds);
#endif
