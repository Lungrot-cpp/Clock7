#include "clock7.h"
#include <stdio.h>
#include <assert.h>
static unsigned masks[4], writes[4], checks;
void c7_coils(unsigned a, uint8_t mask)
{
    assert(a < 4 && mask < 16);
    masks[a] = mask;
    writes[a]++;
}
static void zero_all(C7 *c)
{
    unsigned a;
    for (a = 0; a < 4; a++)
        assert(c7_zero(c, a));
}
static void settle(C7 *c)
{
    unsigned t = 0;
    do
    {
        c7_tick(c);
        assert(++t < 40000);
    } while (c7_busy(c));
}
static void digits_match(C7 *c, unsigned minute)
{
    uint8_t d[4];
    unsigned a;
    c7_digits(minute * 60, d);
    for (a = 0; a < 4; a++)
    {
        unsigned p = (unsigned)c->motor[a].pos % c->cfg.steps[a];
        assert(p == c7_phase_position(c, a, d[a]) ||
               (a == 0 && p == c7_phase_position(c, 0, d[0] + 3)));
        checks++;
    }
}
int main(void)
{
    C7 c;
    C7Config cfg;
    unsigned a, m, t, variant;
    c7_defaults(&cfg);
    assert(c7_config_valid(&cfg));
    c7_init(&c, &cfg);
    assert(!c7_start(&c, 0));
    assert(!c7_jog(&c, 4, 1));
    assert(!c7_zero(&c, 4));
    assert(c7_jog(&c, 0, 64));
    assert(!c7_zero(&c, 0));
    for (t = 0; t < 20; t++)
        c7_tick(&c);
    assert(c7_busy(&c));
    c7_stop(&c);
    for (a = 0; a < 4; a++)
        assert(!masks[a]);
    assert(!c.calibrated && !c.running && !c7_busy(&c));
    for (variant = 0; variant < 2; variant++)
    {
        c7_defaults(&cfg);
        for (a = 0; a < 4; a++)
            cfg.steps[a] = variant ? 8152 : 8192;
        c7_init(&c, &cfg);
        zero_all(&c);
        assert(c7_start(&c, 0));
        /* Exhaustive 24h transition sequence, repeated to cover wrapping coordinates. */
        for (m = 0; m < 2880; m++)
        {
            c.seconds = (m % 1440) * 60;
            c.subsecond = 0;
            settle(&c);
            digits_match(&c, m % 1440);
        }
    }
    c7_init(&c, 0);
    zero_all(&c);
    assert(c7_start(&c, 86399));
    for (t = 0; t < 1000; t++)
        c7_tick(&c);
    assert(c.seconds == 0);
    settle(&c);
    digits_match(&c, 0);
    c7_init(&c, 0);
    zero_all(&c);
    assert(c7_start(&c, 12 * 3600 + 34 * 60));
    settle(&c);
    digits_match(&c, 754);
    c7_stop(&c);
    assert(!c7_start(&c, 0));
    c7_init(&c, 0);
    assert(c7_jog(&c, 0, -8));
    settle(&c);
    assert(c.motor[0].pos == -8);
    assert(c7_zero(&c, 0));
    c.cfg.direction[0] = -1;
    assert(c7_jog(&c, 0, 8));
    settle(&c);
    assert(c.motor[0].pos == 8);
    for (t = 0; t < 151; t++)
        c7_tick(&c);
    assert(masks[0] == 0);
    c7_init(&c, 0);
    zero_all(&c);
    c.cfg.ppm = 1000;
    assert(c7_start(&c, 0));
    for (t = 0; t < 1000000; t++)
        c7_tick(&c);
    assert(c.seconds == 1001);
    c7_init(&c, 0);
    assert(!c7_next(&c, 0));
    zero_all(&c);
    for (a = 0; a < 4; a++)
    {
        unsigned n = (a == 0 || a == 2) ? 6 : 10;
        for (t = 0; t < n; t++)
        {
            assert(c7_next(&c, a));
            settle(&c);
        }
        assert(c.motor[a].pos == (int32_t)c.cfg.steps[a]);
    }
    c7_defaults(&cfg);
    cfg.steps[0] = 0;
    assert(!c7_config_valid(&cfg));
    c7_defaults(&cfg);
    cfg.direction[1] = 0;
    assert(!c7_config_valid(&cfg));
    c7_defaults(&cfg);
    cfg.ppm = 2001;
    assert(!c7_config_valid(&cfg));
    printf("PASS: %u digit-position assertions; 2 x 48h sequences, midnight, startup lock, stop, "
           "jog, direction, idle release, ppm, config bounds.\n",
           checks);
    return 0;
}
