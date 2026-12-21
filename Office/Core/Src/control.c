#include "control.h"
#include <string.h>

/* Конец рабочего дня совпадает с началом минуты 18:10. */
bool working(Clock t)
{
    unsigned m = 60u * t.h + t.m;
    return m >= 480 && m < 1090;
}

bool is_dark(const Office *s)
{
    return s->adc_ok && s->reference != 0 &&
           2u * s->adc[OUTDOOR] < s->reference;
}

/* Класс освещённости по коду делителя, без перевода в люксы. */
uint8_t band(uint16_t code)
{
    if (code > 4095) code = 4095;
    return (5u * code) / 4096u;
}

uint8_t relay_byte(uint8_t level)
{
    if (level > 4) return 0xFF;
    return (uint8_t)(0xFFu << level);
}

void regulate(Office *s)
{
    bool active = s->time_ok && working(s->now);
    bool dark = is_dark(s);
    for (unsigned i = 0; i < ZONES; ++i) {
        uint8_t mask = 1u << i;
        uint8_t light = band(s->adc[i]);
        uint8_t target = 0;
        if (active) {
            if (s->manual & mask)
                target = s->preset[i];
            else if (s->adc_ok && (s->motion & mask))
                target = 4 - light;
            else if (s->adc_ok && (dark || light <= 2))
                target = 1;
        }
        s->level[i] = target;
    }
}

bool key_action(Office *s, char key)
{
    unsigned i = s->selected;
    uint8_t mask = 1u << i;
    if (key >= '1' && key <= '6') {
        s->selected = (uint8_t)(key - '1');
        return true;
    }
    if (key == '0') {
        s->manual = 0;
        return true;
    }
    if (key == '7') {
        s->manual &= (uint8_t)~mask;
        return true;
    }
    bool up = key == '+' || key == '#';
    bool down = key == '-' || key == '*';
    if (!up && !down) return false;
    if (!s->time_ok || !working(s->now)) return false;
    uint8_t value = (s->manual & mask) ?
                    s->preset[i] : s->level[i];
    if (up && value < 4) ++value;
    if (down && value > 0) --value;
    s->preset[i] = value;
    s->manual |= mask;
    return true;
}

bool digits(const char *p, size_t n, unsigned *out)
{
    unsigned v = 0;
    if (n == 0 || n > 6) return false;
    for (size_t i = 0; i < n; ++i) {
        if (p[i] < '0' || p[i] > '9') return false;
        v = 10u * v + (unsigned)(p[i] - '0');
    }
    *out = v;
    return true;
}

bool parse_clock(const char *p, Clock *time)
{
    unsigned h, m, s;
    if (strlen(p) != 6 || !digits(p, 2, &h) ||
        !digits(p + 2, 2, &m) || !digits(p + 4, 2, &s))
        return false;
    if (h > 23 || m > 59 || s > 59) return false;
    *time = (Clock){h, m, s};
    return true;
}

bool due(uint32_t now, uint32_t last, uint8_t seconds)
{
    return (uint32_t)(now - last) >= 1000u * seconds;
}

uint16_t checksum(const uint8_t *p, size_t len)
{
    uint16_t crc = 0xFFFF;
    while (len--) {
        crc ^= (uint16_t)*p++ << 8;
        for (int bit = 0; bit < 8; ++bit) {
            if (crc & 0x8000)
                crc = (uint16_t)((crc << 1) ^ 0x1021);
            else
                crc <<= 1;
        }
    }
    return crc;
}

/* Поля с несколькими байтами хранятся младшим байтом вперёд. */
void pack_record(uint8_t *p, const Office *s, uint32_t seq)
{
    for (unsigned i = 0; i < 4; ++i)
        p[i] = (uint8_t)(seq >> (8u * i));
    p[4] = s->now.h;
    p[5] = s->now.m;
    p[6] = s->now.s;
    p[7] = s->motion;
    p[8] = s->manual;
    p[9] = s->fault;
    for (unsigned i = 0; i < ZONES; ++i)
        p[10 + i] = 25 * s->level[i];
    for (unsigned i = 0; i < CHANNELS; ++i) {
        p[16 + i * 2] = s->adc[i] & 255;
        p[17 + i * 2] = s->adc[i] >> 8;
    }
    uint16_t crc = checksum(p, 30);
    p[30] = crc & 255;
    p[31] = crc >> 8;
}

bool record_valid(const uint8_t *p, uint32_t *seq)
{
    if (p[4] > 23 || p[5] > 59 || p[6] > 59)
        return false;
    if (checksum(p, 30) != (p[30] | (p[31] << 8)))
        return false;
    uint32_t n = 0;
    for (unsigned i = 0; i < 4; ++i)
        n |= (uint32_t)p[i] << (8u * i);
    *seq = n;
    return true;
}
