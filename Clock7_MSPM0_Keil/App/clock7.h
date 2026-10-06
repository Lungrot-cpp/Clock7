#ifndef CLOCK7_H
#define CLOCK7_H
#include <stdint.h>
#include <stdbool.h>
#define C7_AXES 4
#define C7_DEFAULT_STEPS 8192u /* half-steps: nominal 4096 motor x 2 bevel ratio */
#define C7_MIN_STEPS 7000u
#define C7_MAX_STEPS 9000u
#define C7_START_INTERVAL_MS 8u
#define C7_CRUISE_INTERVAL_MS 6u
#define C7_RAMP_STEPS 12u
#define C7_RELEASE_DELAY_MS 150u
typedef struct
{
    uint32_t steps[4];
    int32_t direction[4];
    int32_t ppm;
} C7Config;
typedef struct
{
    int32_t pos, target;
    uint16_t countdown, age, hold;
    uint8_t phase;
} C7Motor;
typedef struct
{
    C7Config cfg;
    C7Motor motor[4];
    uint32_t seconds, subsecond;
    uint8_t calibrated;
    bool running;
} C7;
void c7_defaults(C7Config *c);
bool c7_config_valid(const C7Config *c);
void c7_init(C7 *c, const C7Config *cfg);
void c7_tick(C7 *c);                        /* 1 kHz; no delay or I/O except four coil outputs */
void c7_coils(unsigned axis, uint8_t mask); /* provided by hardware adapter */
bool c7_busy(const C7 *c);
bool c7_axis_busy(const C7 *c, unsigned a);
void c7_stop(C7 *c); /* destroys all position confidence */
bool c7_zero(C7 *c, unsigned a);
bool c7_jog(C7 *c, unsigned a, int32_t steps);
bool c7_next(C7 *c, unsigned a);
void c7_align(C7 *c);
bool c7_start(C7 *c, uint32_t seconds);
uint32_t c7_phase_position(const C7 *c, unsigned a, unsigned phase);
void c7_digits(uint32_t seconds, uint8_t digits[4]);
#endif
