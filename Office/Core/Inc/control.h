#ifndef CONTROL_H
#define CONTROL_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

enum { ZONES = 6, OUTDOOR = 6, CHANNELS = 7 };
enum { CONFIG_BYTES = 8, RECORD_BYTES = 32, SLOTS = 1022 };

typedef struct {
    uint8_t h, m, s;
} Clock;

typedef struct {
    Clock now;
    uint16_t adc[CHANNELS];
    uint16_t reference;
    uint8_t motion;
    uint8_t manual;
    uint8_t level[ZONES];
    uint8_t preset[ZONES];
    uint8_t selected;
    uint8_t interval;
    uint8_t fault;
    bool time_ok;
    bool adc_ok;
} Office;

bool working(Clock t);
bool is_dark(const Office *s);
uint8_t band(uint16_t code);
uint8_t relay_byte(uint8_t level);
void regulate(Office *s);
bool key_action(Office *s, char key);
bool digits(const char *p, size_t n, unsigned *out);
bool parse_clock(const char *p, Clock *time);
bool due(uint32_t now, uint32_t last, uint8_t seconds);
uint16_t checksum(const uint8_t *p, size_t len);
void pack_record(uint8_t *p, const Office *s, uint32_t seq);
bool record_valid(const uint8_t *p, uint32_t *seq);
void app_start(void);
void app_poll(void);
#endif
