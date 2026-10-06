/* Optional DS3231 on PA1=SCL, PA0=SDA. Both lines require pull-ups to 3.3 V.
 * GPIO direction implements open drain. Every clock-stretch wait is bounded.
 * No RTC is required: failed detection leaves the software clock usable. */
#include "rtc.h"
#include "ti_msp_dl_config.h"
static void waitbit(void)
{
    delay_cycles(CPUCLK_FREQ / 200000u);
}
static void low(uint32_t p)
{
    DL_GPIO_clearPins(GPIOA, p);
    DL_GPIO_enableOutput(GPIOA, p);
}
static void release(uint32_t p)
{
    DL_GPIO_disableOutput(GPIOA, p);
}
static bool high_clock(void)
{
    unsigned n;
    release(RTC_SCL_PIN);
    for (n = 0; n < 200; n++)
    {
        if (DL_GPIO_readPins(GPIOA, RTC_SCL_PIN))
        {
            waitbit();
            return true;
        }
        waitbit();
    }
    return false;
}
static void stop(void)
{
    low(RTC_SDA_PIN);
    waitbit();
    (void)high_clock();
    release(RTC_SDA_PIN);
    waitbit();
}
static bool start(void)
{
    release(RTC_SDA_PIN);
    if (!high_clock() || !DL_GPIO_readPins(GPIOA, RTC_SDA_PIN))
        return false;
    low(RTC_SDA_PIN);
    waitbit();
    low(RTC_SCL_PIN);
    return true;
}
static bool send(uint8_t v)
{
    unsigned i;
    bool ack;
    for (i = 0; i < 8; i++)
    {
        if (v & 128)
            release(RTC_SDA_PIN);
        else
            low(RTC_SDA_PIN);
        waitbit();
        if (!high_clock())
            return false;
        low(RTC_SCL_PIN);
        v <<= 1;
    }
    release(RTC_SDA_PIN);
    waitbit();
    if (!high_clock())
        return false;
    ack = !DL_GPIO_readPins(GPIOA, RTC_SDA_PIN);
    low(RTC_SCL_PIN);
    return ack;
}
static bool recv(uint8_t *v, bool ack)
{
    unsigned i;
    *v = 0;
    release(RTC_SDA_PIN);
    for (i = 0; i < 8; i++)
    {
        waitbit();
        if (!high_clock())
            return false;
        *v = (uint8_t)((*v << 1) | (DL_GPIO_readPins(GPIOA, RTC_SDA_PIN) ? 1 : 0));
        low(RTC_SCL_PIN);
    }
    if (ack)
        low(RTC_SDA_PIN);
    else
        release(RTC_SDA_PIN);
    waitbit();
    if (!high_clock())
        return false;
    low(RTC_SCL_PIN);
    release(RTC_SDA_PIN);
    return true;
}
static bool readreg(uint8_t reg, uint8_t *data, unsigned n)
{
    unsigned i;
    bool ok = start() && send(0xD0) && send(reg) && start() && send(0xD1);
    for (i = 0; ok && i < n; i++)
        ok = recv(&data[i], i + 1 < n);
    stop();
    return ok;
}
static bool writereg(uint8_t reg, const uint8_t *data, unsigned n)
{
    unsigned i;
    bool ok = start() && send(0xD0) && send(reg);
    for (i = 0; ok && i < n; i++)
        ok = send(data[i]);
    stop();
    return ok;
}
static uint8_t bcd(unsigned v)
{
    return (uint8_t)(((v / 10) << 4) | (v % 10));
}
static bool unbcd(uint8_t v, unsigned max, unsigned *out)
{
    if ((v & 15) > 9 || (v >> 4) > 9)
        return false;
    *out = (v >> 4) * 10 + (v & 15);
    return *out <= max;
}
void rtc_init(void)
{
    unsigned i;
    release(RTC_SDA_PIN);
    release(RTC_SCL_PIN);
    if (!DL_GPIO_readPins(GPIOA, RTC_SDA_PIN))
    {
        for (i = 0; i < 9; i++)
        {
            low(RTC_SCL_PIN);
            waitbit();
            if (!high_clock())
                break;
        }
        stop();
    }
}
bool rtc_probe(void)
{
    bool ok = start() && send(0xD0);
    stop();
    return ok;
}
bool rtc_read(uint32_t *seconds)
{
    uint8_t d[3], status;
    unsigned h, m, s;
    if (!readreg(0x0F, &status, 1) || (status & 0x80) || !readreg(0, d, 3))
        return false;
    if (!unbcd(d[0], 59, &s) || !unbcd(d[1], 59, &m))
        return false;
    if (d[2] & 0x40)
    {
        if (!unbcd(d[2] & 0x1F, 12, &h) || h == 0)
            return false;
        h = (h % 12) + ((d[2] & 0x20) ? 12 : 0);
    }
    else if (!unbcd(d[2] & 0x3F, 23, &h))
        return false;
    *seconds = h * 3600 + m * 60 + s;
    return true;
}
bool rtc_write(uint32_t sec)
{
    uint8_t d[3], status, control;
    if (sec >= 86400)
        return false;
    d[0] = bcd(sec % 60);
    d[1] = bcd(sec / 60 % 60);
    d[2] = bcd(sec / 3600);
    if (!writereg(0, d, 3) || !readreg(0x0E, &control, 1))
        return false;
    control &= 0x7F;
    if (!writereg(0x0E, &control, 1) || !readreg(0x0F, &status, 1))
        return false;
    status &= 0x7F;
    return writereg(0x0F, &status, 1);
}
