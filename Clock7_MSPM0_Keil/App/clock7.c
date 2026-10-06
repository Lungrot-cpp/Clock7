#include "clock7.h"
#include <string.h>
static const uint8_t phase_masks[8] = {1, 3, 2, 6, 4, 12, 8, 9};
static const uint8_t positions[4] = {6, 10, 6, 10};
void c7_defaults(C7Config *c)
{
    unsigned a;
    for (a = 0; a < 4; a++)
    {
        c->steps[a] = C7_DEFAULT_STEPS;
        c->direction[a] = 1;
    }
    c->ppm = 0;
}
bool c7_config_valid(const C7Config *c)
{
    unsigned a;
    for (a = 0; a < 4; a++)
        if (c->steps[a] < C7_MIN_STEPS || c->steps[a] > C7_MAX_STEPS ||
            (c->direction[a] != 1 && c->direction[a] != -1))
            return false;
    return c->ppm >= -2000 && c->ppm <= 2000;
}
void c7_init(C7 *c, const C7Config *cfg)
{
    memset(c, 0, sizeof(*c));
    if (cfg && c7_config_valid(cfg))
        c->cfg = *cfg;
    else
        c7_defaults(&c->cfg);
}
bool c7_axis_busy(const C7 *c, unsigned a)
{
    return a < 4 && c->motor[a].pos != c->motor[a].target;
}
bool c7_busy(const C7 *c)
{
    unsigned a;
    for (a = 0; a < 4; a++)
        if (c7_axis_busy(c, a))
            return true;
    return false;
}
void c7_stop(C7 *c)
{
    unsigned a;
    c->running = false;
    c->calibrated = 0;
    for (a = 0; a < 4; a++)
    {
        c->motor[a].target = c->motor[a].pos;
        c->motor[a].hold = 0;
        c7_coils(a, 0);
    }
}
bool c7_zero(C7 *c, unsigned a)
{
    if (a >= 4 || c7_busy(c))
        return false;
    c->motor[a].pos = 0;
    c->motor[a].target = 0;
    c->calibrated |= (uint8_t)(1u << a);
    return true;
}
bool c7_jog(C7 *c, unsigned a, int32_t steps)
{
    C7Motor *m;
    if (a >= 4 || c->running || c7_busy(c) || steps > 18000 || steps < -18000)
        return false;
    m = &c->motor[a];
    m->target = m->pos + steps;
    m->age = 0;
    m->countdown = 1;
    return true;
}
void c7_digits(uint32_t seconds, uint8_t d[4])
{
    unsigned h = (seconds / 3600) % 24, m = (seconds / 60) % 60;
    d[0] = (uint8_t)(h / 10);
    d[1] = (uint8_t)(h % 10);
    d[2] = (uint8_t)(m / 10);
    d[3] = (uint8_t)(m % 10);
}
uint32_t c7_phase_position(const C7 *c, unsigned a, unsigned p)
{
    return (c->cfg.steps[a] * p + positions[a] / 2) / positions[a];
}
bool c7_next(C7 *c, unsigned a)
{
    unsigned p;
    int32_t now, next;
    if (a >= 4 || !(c->calibrated & (1u << a)) || c->running || c7_busy(c))
        return false;
    now = c->motor[a].pos % (int32_t)c->cfg.steps[a];
    if (now < 0)
        now += (int32_t)c->cfg.steps[a];
    for (p = 1; p <= positions[a]; p++)
    {
        next = (int32_t)c7_phase_position(c, a, p);
        if (next > now)
            return c7_jog(c, a, next - now);
    }
    return false;
}
void c7_align(C7 *c)
{
    unsigned a;
    uint8_t d[4];
    c7_digits(c->seconds, d);
    if (c->calibrated != 15 || c7_busy(c))
        return;
    for (a = 0; a < 4; a++)
    {
        C7Motor *m = &c->motor[a];
        int32_t n = (int32_t)c->cfg.steps[a];
        int32_t p = m->pos % n;
        int32_t t = (int32_t)c7_phase_position(c, a, d[a]);
        if (p < 0)
            p += n;
        m->pos = p;
        m->target = p;
        if (a == 0)
        {
            int32_t t2 = (int32_t)c7_phase_position(c, a, d[a] + 3);
            if (t < p)
                t += n;
            if (t2 < p)
                t2 += n;
            if (t2 < t)
                t = t2;
        }
        else if (t < p)
            t += n;
        m->target = t;
        m->age = 0;
        m->countdown = 1;
    }
}
bool c7_start(C7 *c, uint32_t seconds)
{
    if (c->calibrated != 15 || c7_busy(c) || seconds >= 86400)
        return false;
    c->seconds = seconds;
    c->subsecond = 0;
    c->running = true;
    c7_align(c);
    return true;
}
void c7_tick(C7 *c)
{
    unsigned a;
    if (c->running)
    {
        c->subsecond += (uint32_t)(1000000 + c->cfg.ppm);
        if (c->subsecond >= 1000000000u)
        {
            c->subsecond -= 1000000000u;
            c->seconds = (c->seconds + 1) % 86400;
        }
    }
    for (a = 0; a < 4; a++)
    {
        C7Motor *m = &c->motor[a];
        if (m->pos == m->target)
        {
            if (m->hold && --m->hold == 0)
                c7_coils(a, 0);
            continue;
        }
        if (m->countdown && --m->countdown)
            continue;
        {
            int dir = m->target > m->pos ? 1 : -1;
            uint32_t remaining = (uint32_t)(dir * (m->target - m->pos));
            unsigned ramp = m->age / C7_RAMP_STEPS, brake = (remaining - 1) / C7_RAMP_STEPS;
            unsigned level = ramp < brake ? ramp : brake;
            if (level > C7_START_INTERVAL_MS - C7_CRUISE_INTERVAL_MS)
                level = C7_START_INTERVAL_MS - C7_CRUISE_INTERVAL_MS;
            m->phase = (uint8_t)((m->phase + dir * c->cfg.direction[a] + 8) & 7);
            c7_coils(a, phase_masks[m->phase]);
            m->pos += dir;
            m->countdown = (uint16_t)(C7_START_INTERVAL_MS - level);
            if (m->age < C7_START_INTERVAL_MS * C7_RAMP_STEPS)
                m->age++;
            m->hold = C7_RELEASE_DELAY_MS;
        }
    }
    if (c->running && !c7_busy(c))
        c7_align(c);
}
