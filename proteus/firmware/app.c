#include "main.h"
#include "control.h"
#include <stdio.h>
#include <string.h>

extern ADC_HandleTypeDef hadc1;
extern I2C_HandleTypeDef hi2c1;
extern TIM_HandleTypeDef htim2;
extern UART_HandleTypeDef huart1;

enum { RTC_ADDR = 0x50, MEMORY = 0x52, EXPANDER = 0x20 };
enum { IODIRA = 0, IODIRB = 1, GPPUB = 13,
       PORT_B = 19, LATCH_A = 20, LATCH_B = 21 };
enum { LCD_RS = 1, LCD_E = 2, RX_SIZE = 128 };

static Office sys = {.interval = 10};
static uint32_t sequence;
static uint16_t slot;
static bool memory_ok, panel_ok, adc_ready;
static uint32_t last_sample, last_panel, last_log, last_keys;
static uint8_t applied[ZONES];
static uint8_t saved[ZONES];
static uint8_t rx_data;
static volatile uint8_t rx[RX_SIZE];
static volatile uint8_t head, tail;
static volatile bool overflow;

static const uint16_t ow[ZONES] = {
    OW1_Pin, OW2_Pin, OW3_Pin, OW4_Pin, OW5_Pin, OW6_Pin
};
static const uint16_t pir[ZONES] = {
    PIR1_Pin, PIR2_Pin, PIR3_Pin, PIR4_Pin, PIR5_Pin, PIR6_Pin
};
static GPIO_TypeDef *const input[ZONES] = {
    PIR1_GPIO_Port, PIR2_GPIO_Port, PIR3_GPIO_Port,
    PIR4_GPIO_Port, PIR5_GPIO_Port, PIR6_GPIO_Port
};
static const uint32_t channels[CHANNELS] = {
    ADC_CHANNEL_0, ADC_CHANNEL_1, ADC_CHANNEL_2,
    ADC_CHANNEL_3, ADC_CHANNEL_4, ADC_CHANNEL_5, ADC_CHANNEL_6
};

/* Счётчик TIM2 работает с шагом в одну микросекунду. */
static inline uint16_t timer(void)
{
    return (uint16_t)TIM2->CNT;
}

static void wait_us(uint16_t us)
{
    uint16_t start = timer();
    while ((uint16_t)(timer() - start) < us) { }
}


static bool sample_light(void)
{
    ADC1->CR1=0;
    for (unsigned i=0;i<CHANNELS;i++){
        __HAL_RCC_ADC1_FORCE_RESET(); __HAL_RCC_ADC1_RELEASE_RESET(); ADC1->SQR1=0; ADC1->SQR3=channels[i];
        ADC1->SR=0;
        ADC1->CR2=ADC_CR2_ADON;
        wait_us(80);
        ADC1->CR2 |= ADC_CR2_ADON;
        wait_us(200);
        uint32_t ads=ADC1->SR, adr=ADC1->DR;
        if (!(ads & ADC_SR_EOC) || adr > 4095u) return false;
        sys.adc[i]=adr & 4095u;
    }
    return true;
}

static uint8_t read_motion(void)
{
    uint8_t mask = 0;
    for (unsigned i = 0; i < ZONES; ++i) {
        if (HAL_GPIO_ReadPin(input[i], pir[i]) == GPIO_PIN_SET)
            mask |= 1u << i;
    }
    return mask;
}

/* Адреса в таблице семибитные. HAL принимает адрес со сдвигом. */
/* Simulation only: release each open-drain pin by switching to input. */
static inline void drive(uint16_t pin, unsigned release)
{
    volatile uint32_t *reg = pin < 256 ? &GPIOB->CRL : &GPIOB->CRH;
    unsigned shift = (__builtin_ctz(pin) & 7) * 4;
    if (!release) GPIOB->BRR = pin;
    *reg = (*reg & ~(15u << shift)) | ((release ? 4u : 6u) << shift);
}
static void scl(unsigned h){ drive(64,h);wait_us(5); }
static void sda(unsigned h){ drive(128,h);wait_us(4); }
static void start_i2c(void){ sda(1);scl(1);sda(0);scl(0); }
static void end_i2c(void){ sda(0);scl(1);sda(1); }
static bool put(uint8_t v)
{
    for(int i=7;i>=0;i--){sda((v>>i)&1);scl(1);scl(0);}
    sda(1);scl(1);bool ack=!(GPIOB->IDR & 128);scl(0);return ack;
}
static uint8_t get(bool last)
{
    uint8_t v=0;sda(1);
    for(int i=0;i<8;i++){scl(1);v=(v<<1)|!!(GPIOB->IDR & 128);scl(0);}
    sda(last);scl(1);scl(0);sda(1);return v;
}
static bool bus(uint8_t addr,uint16_t reg,uint8_t *p,uint16_t size,bool write)
{
    start_i2c();
    bool ok=put(addr<<1);
    if (ok && addr==MEMORY) ok=put(reg>>8);
    if(ok) ok=put(reg);
    if(ok && !write){start_i2c();ok=put((addr<<1)|1);}
    for(unsigned i=0;ok && i<size;i++){
        if(write) ok=put(p[i]);else p[i]=get(i+1==size);
    }
    end_i2c();return ok;
}

static uint8_t bcd(unsigned x)
{
    return ((x / 10u) << 4) | (x % 10u);
}

static bool decode(uint8_t x, unsigned limit, uint8_t *out)
{
    unsigned v = (x >> 4) * 10u + (x & 15u);
    if ((x & 15) > 9 || v > limit) return false;
    *out = v;
    return true;
}

static bool rtc_read(Clock *dst)
{
    uint8_t data[5];
    if (!bus(RTC_ADDR, 0, data, sizeof data, false)) return false;
    /* Остановленный счётчик или неверный режим. */
    if ((data[0] & 0xF0) || (data[4] & 0xC0)) return false;
    Clock t;
    if (!decode(data[2], 59, &t.s) ||
        !decode(data[3], 59, &t.m) ||
        !decode(data[4], 23, &t.h)) return false;
    *dst = t;
    return true;
}

static bool rtc_set(Clock t)
{
    uint8_t a[] = {0x80, 0, bcd(t.s), bcd(t.m), bcd(t.h)};
    if (!bus(RTC_ADDR, 0, a, sizeof a, true)) return false;
    a[0] = 0;
    return bus(RTC_ADDR, 0, a, 1, true);
}

/* Для модели проверяем каждую запись чтением после завершения цикла. */
static bool store(uint16_t addr, uint8_t *p, uint16_t size)
{
    uint8_t check[RECORD_BYTES];
    if (size > sizeof check || (addr % 64u) + size > 64u ||
        (uint32_t)addr + size > 32768u) return false;
    for (unsigned attempt = 0; attempt < 3; ++attempt) {
        HAL_Delay(2);
        if (!bus(MEMORY, addr, p, size, true)) continue;
        HAL_Delay(18);
        if (!bus(MEMORY, addr, check, size, false)) continue;
        unsigned i = 0;
        while (i < size && check[i] == p[i]) ++i;
        if (i == size) return true;
    }
    return false;
}

static bool save_config(uint16_t reference, uint8_t seconds)
{
    uint8_t p[CONFIG_BYTES] = {
        'L', 'T', 1, seconds, reference & 255, reference >> 8
    };
    uint16_t crc = checksum(p, 6);
    p[6] = crc & 255;
    p[7] = crc >> 8;
    if (!store(0, p, sizeof p)) return false;
    sys.interval = seconds;
    sys.reference = reference;
    return true;
}

static uint16_t address(uint16_t k)
{
    return 64u + RECORD_BYTES * k;
}

static bool restore(void)
{
    uint8_t p[RECORD_BYTES];
    if (!bus(MEMORY, 0, p, CONFIG_BYTES, false)) return false;
    uint16_t ref = p[4] | (p[5] << 8);
    if (p[0] == 'L' && p[1] == 'T' && p[2] == 1 &&
        p[3] && p[3] <= 99 && ref <= 4095 &&
        checksum(p, 6) == (p[6] | (p[7] << 8))) {
        sys.reference = ref;
        sys.interval = p[3];
    }
    bool found = false;
    uint32_t newest = 0;
    for (uint16_t k = 0; k < SLOTS; ++k) {
        uint32_t n;
        if (!bus(MEMORY, address(k), p, sizeof p, false))
            return false;
        /* Только для симуляции с чистой EEPROM. */
        bool blank = true;
        for (size_t j = 0; j < sizeof p; ++j) if (p[j] != 0xff) blank = false;
        if (blank) break;
        bool zero = true;
        for (size_t j = 0; j < sizeof p; ++j) if (p[j]) zero = false;
        if (zero) break;
        if (!record_valid(p, &n)) continue;
        if (!found || (int32_t)(n - newest) > 0) {
            found = true;
            newest = n;
            slot = (k + 1u) % SLOTS;
        }
    }
    sequence = found ? newest + 1u : 0u;
    return true;
}

static void journal(uint32_t now)
{
    if (!memory_ok || !sys.time_ok || !sys.adc_ok) return;
    if (!due(now, last_log, sys.interval) &&
        !memcmp(saved, sys.level, ZONES)) return;
    uint8_t p[RECORD_BYTES];
    pack_record(p, &sys, sequence);
    if (!store(address(slot), p, sizeof p)) {
        memory_ok = false;
        return;
    }
    ++sequence;
    slot = (slot + 1u) % SLOTS;
    memcpy(saved, sys.level, ZONES);
    last_log = now;
}

/* Proteus: PB5, PB3, PB4, PB13, PB14, PB15. */
static bool presence(uint16_t pin)
{
    drive(pin,0);
    wait_us(680);
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    drive(pin,1);
    wait_us(70);
    bool ok = (GPIOB->IDR & pin) == 0;
    __set_PRIMASK(mask);
    wait_us(420);
    return ok && (GPIOB->IDR & pin);
}

static uint8_t exchange(uint16_t pin, uint8_t byte, bool read)
{
    uint8_t result = 0;
    for (unsigned i = 0; i < 8; ++i) {
        uint32_t mask = __get_PRIMASK();
        __disable_irq();
        drive(pin,0);
        if (read || (byte & (1u << i))) {
            wait_us(6);
            drive(pin,1);
            wait_us(7);
            if (read && (GPIOB->IDR & pin))
                result |= 1u << i;
            __set_PRIMASK(mask);
            wait_us(60);
        } else {
            wait_us(65);
            drive(pin,1);
            __set_PRIMASK(mask);
            wait_us(10);
        }
    }
    return result;
}

static bool switch_zone(unsigned i, uint8_t level)
{
    uint16_t pin = ow[i];
    uint8_t cmd = relay_byte(level);
    if (!presence(pin)) return false;
    /* На каждой линии находится единственный DS2408. */
    exchange(pin, 0xCC, false);
    exchange(pin, 0x5A, false);
    exchange(pin, cmd, false);
    exchange(pin, (uint8_t)~cmd, false);
    uint8_t ack = exchange(pin, 0, true);
    uint8_t state = exchange(pin, 0, true);
    return ack == 0xAA && ((state ^ cmd) & 15u) == 0;
}

static void outputs(bool refresh)
{
    for (unsigned i = 0; i < ZONES; ++i) {
        if (!refresh && sys.level[i] == applied[i]) continue;
        if (switch_zone(i, sys.level[i])) {
            sys.fault &= ~(1u << i);
            applied[i] = sys.level[i];
        } else {
            sys.fault |= 1u << i;
            applied[i] = 255;
        }
    }
}

/* Порт A расширителя обслуживает индикатор, порт B — клавиши. */
static bool exp_write(uint8_t reg, uint8_t value)
{
    return bus(EXPANDER, reg, &value, 1, true);
}

static bool nibble(uint8_t value, uint8_t mode)
{
    uint8_t out = (value & 0xF0) | mode;
    return exp_write(LATCH_A, out) &&
           exp_write(LATCH_A, out | LCD_E) &&
           exp_write(LATCH_A, out);
}

static bool lcd_byte(uint8_t b, uint8_t mode)
{
    return nibble(b, mode) && nibble(b << 4, mode);
}

static bool init_panel(void)
{
    if (!exp_write(LATCH_A, 0) || !exp_write(IODIRA, 0x0C))
        return false;
    /* GPB0..3 — строки, GPB4..6 — входы с подтяжкой. */
    if (!exp_write(LATCH_B, 0) || !exp_write(IODIRB, 0xFF)
        || !exp_write(GPPUB, 0x70)) return false;
    HAL_Delay(50);
    for (unsigned n = 0; n < 3; ++n) {
        if (!nibble(0x30, 0)) return false;
        HAL_Delay(5);
    }
    if (!nibble(0x20, 0) || !lcd_byte(0x28, 0) ||
        !lcd_byte(0x0C, 0) || !lcd_byte(0x06, 0) ||
        !lcd_byte(1, 0)) return false;
    HAL_Delay(3);
    return true;
}

static bool line(uint8_t row, const char *text)
{
    if (!lcd_byte(row ? 0xC0 : 0x80, 0)) return false;
    for (unsigned i = 0; i < 16; ++i) {
        char c = *text ? *text++ : ' ';
        if (!lcd_byte((uint8_t)c, LCD_RS)) return false;
    }
    return true;
}

static bool display(void)
{
    char top[24], bottom[24];
    unsigned i = sys.selected;
    const char *mode = (sys.manual & (1u << i)) ? "MAN" : "AUTO";
    snprintf(top, sizeof top, "Z%u %3u%% %s %c", i + 1,
             25u * sys.level[i], mode, sys.fault ? '!' : ' ');
    const char *flag = !sys.adc_ok ? "ADC!" :
                       !sys.reference ? "CAL?" :
                       is_dark(&sys) ? "DARK" : "";
    snprintf(bottom, sizeof bottom, "Out:%4u %s",
             (unsigned)sys.adc[OUTDOOR], flag);
    return line(0, sys.time_ok ? top : "RTC ERROR") &&
           line(1, memory_ok ? bottom : "EEPROM ERROR");
}

static char read_key(void)
{
    const char keys[] = "123456789*0#";
    char pressed = 0;
    for (unsigned row = 0; row < 4; ++row) {
        uint8_t data;
        /* Только одна строка в каждый момент тянется к нулю. */
        if (!exp_write(IODIRB, (uint8_t)~(1u << row)) ||
            !bus(EXPANDER, PORT_B, &data, 1, false)) {
            panel_ok = false;
            return 0;
        }
        for (unsigned col = 0; col < 3; ++col) {
            if (!(data & (16u << col)))
                pressed = pressed ? '?' : keys[row * 3 + col];
        }
    }
    if (!exp_write(IODIRB, 0xFF)) panel_ok = false;
    return pressed;
}

static void local_input(void)
{
    static char last, stable;
    static uint8_t input_mode, tens;
    char c = panel_ok ? read_key() : 0;
    if (!HAL_GPIO_ReadPin(SELECT_GPIO_Port, SELECT_Pin)) c = '>';
    if (last == c && stable != c) {
        stable = c;
        if (!c) return;
        if (c == '>') {
            sys.selected = (sys.selected + 1u) % ZONES;
            input_mode = 0;
        } else if (input_mode) {
            if (c < '0' || c > '9') input_mode = 0;
            else if (input_mode == 1) {
                tens = 10 * (c - '0');
                input_mode = 2;
            } else {
                uint8_t t = tens + c - '0';
                if (t && memory_ok && !save_config(sys.reference, t))
                    memory_ok = false;
                input_mode = 0;
            }
        } else if (c == '8') input_mode = 1;
        else if (c == '9' && sys.adc_ok && sys.adc[OUTDOOR]) {
            if (memory_ok && !save_config(sys.adc[OUTDOOR],
                                          sys.interval))
                memory_ok = false;
        } else key_action(&sys, c);
    }
    last = c;
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *h)
{
    if (h != &huart1) return;
    uint8_t next = (head + 1u) % RX_SIZE;
    if (next != tail) {
        rx[head] = rx_data;
        head = next;
    } else overflow = true;
    HAL_UART_Receive_IT(h, &rx_data, 1);
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *h)
{
    if (h != &huart1) return;
    overflow = true;
    if (h->RxState == HAL_UART_STATE_READY)
        HAL_UART_Receive_IT(h, &rx_data, 1);
}

static void reply(const char *text)
{
    HAL_GPIO_WritePin(RS_DIR_GPIO_Port, RS_DIR_Pin, GPIO_PIN_SET);
    wait_us(5);
    HAL_UART_Transmit(&huart1, (uint8_t *)text, strlen(text), 400);
    HAL_GPIO_WritePin(RS_DIR_GPIO_Port, RS_DIR_Pin, GPIO_PIN_RESET);
}

static void status(void)
{
    char buf[256];
    snprintf(buf, sizeof buf,
             "%02u:%02u:%02u RTC=%u ADC=%u EE=%u LCD=%u\r\n"
             "PIR=%02X MAN=%02X ERR=%02X I=%u\r\n"
             "OUT=%u REF=%u\r\n",
             sys.now.h, sys.now.m, sys.now.s, sys.time_ok,
             sys.adc_ok, memory_ok, panel_ok, sys.motion,
             sys.manual, sys.fault, sys.interval, sys.adc[OUTDOOR], sys.reference);
    size_t pos = strlen(buf);
    for (unsigned i = 0; i < ZONES; ++i) {
        pos += snprintf(buf + pos, sizeof buf - pos, "Z%u=%3u%%/%4u%s",
                        i + 1, 25u * sys.level[i], sys.adc[i], i%2 ? "\r\n" : "   ");
    }
    reply(buf);
}

static bool execute(const char *line_in)
{
    size_t n = strlen(line_in);
    char c = line_in[0];
    if (n == 1 && c == 'c' && sys.adc_ok && sys.adc[OUTDOOR])
        return memory_ok && save_config(sys.adc[OUTDOOR], sys.interval);
    if (n == 1) return key_action(&sys, c);
    if (c == 'i' && n <= 3) {
        unsigned seconds;
        if (!digits(line_in + 1, n - 1, &seconds) || !seconds)
            return false;
        return memory_ok && save_config(sys.reference, seconds);
    }
    if (c == 't') {
        Clock t;
        if (!parse_clock(line_in + 1, &t) || !rtc_set(t))
            return false;
        sys.time_ok = rtc_read(&sys.now);
        return sys.time_ok;
    }
    return false;
}

static void terminal(void)
{
    static char cmd[12];
    static unsigned used;
    static bool invalid;
    while (head != tail) {
        uint8_t c = rx[tail];
        tail = (tail + 1u) % RX_SIZE;
        if (overflow) {
            overflow = false;
            invalid = true;
        }
        if (c != '\r' && c != '\n') {
            if (c < 32 || c > 126 || used >= sizeof cmd - 1)
                invalid = true;
            else cmd[used++] = (char)c;
            continue;
        }
        if (!used && !invalid) continue;
        cmd[used] = 0;
        if (invalid) reply("ERR\r\n");
        else if (!strcmp(cmd, "s")) status();
        else if (!strcmp(cmd, "h") || !strcmp(cmd, "?"))
            reply("1-6  +/-  *#  0  7  s  i01..i99  c  tHHMMSS\r\n");
        else {
            bool ok = execute(cmd);
            regulate(&sys);
            reply(ok ? "OK\r\n" : "ERR\r\n");
        }
        invalid = false;
        used = 0;
        break;
    }
}

void app_start(void)
{
    if (HAL_TIM_Base_Start(&htim2) != HAL_OK) Error_Handler();
    memset(applied, 255, sizeof applied);
    memset(saved, 255, sizeof saved);
    I2C1->CR1 = 0;
    __HAL_RCC_I2C1_FORCE_RESET(); __HAL_RCC_I2C1_RELEASE_RESET(); __HAL_RCC_I2C1_CLK_DISABLE();
    __HAL_AFIO_REMAP_I2C1_DISABLE();
    sda(1);scl(1);
    for (unsigned i=0;i<ZONES;i++) drive(ow[i],1);
    GPIOB->CRL = (GPIOB->CRL & ~0xFFu) | 0x44;
    GPIOB->CRH = (GPIOB->CRH & ~0xFFF00u) | 0x44400;
    HAL_Delay(1);
    reply("Office / Blue Pill 16 MHz\r\n");
    outputs(true);
    adc_ready = true;
    HAL_Delay(10);
    for(unsigned i=0;i<3 && !memory_ok;i++){
        memory_ok = restore();
        if (!memory_ok) HAL_Delay(20);
    }
    reply(memory_ok ? "EEPROM read OK\r\n" : "EEPROM read error\r\n");
    /* Начальные условия демонстрации в Proteus. */
    rtc_set((Clock){.h=10, .m=30, .s=10});
    rtc_read(&sys.now);
    sys.selected=2;
    if (!sys.reference) sys.reference=3000;
    panel_ok = init_panel();
    reply(panel_ok ? "PANEL OK\r\n" : "PANEL ERR\r\n");
    HAL_NVIC_EnableIRQ(USART1_IRQn);
    if (HAL_UART_Receive_IT(&huart1, &rx_data, 1) != HAL_OK)
        Error_Handler();
    last_sample = HAL_GetTick() - 100u;
    last_log = HAL_GetTick();
}

void app_poll(void)
{
    static uint32_t last_refresh;
    uint32_t now = HAL_GetTick();
    bool sample = (uint32_t)(now - last_sample) >= 100u;
    if (sample) {
        last_sample = now;
        sys.motion = read_motion();
        sys.adc_ok = adc_ready && sample_light();
        sys.time_ok = rtc_read(&sys.now);
        if (!sys.time_ok || !working(sys.now)) sys.manual = 0;
        regulate(&sys);
    }
    if ((uint32_t)(now - last_keys) >= 25u) {
        last_keys = now;
        local_input();
        regulate(&sys);
    }
    terminal();
    if (sample) {
        bool refresh = due(now, last_refresh, 5);
        if (refresh) last_refresh = now;
        outputs(refresh);
        journal(now);
        static uint32_t next;
        if ((int32_t)(now - next) >= 0) { status(); next = now + 1500; }
    }
    if ((uint32_t)(now - last_panel) >= 200u) {
        last_panel = now;
        if (!panel_ok) panel_ok = init_panel();
        if (panel_ok) panel_ok = display();
    }
}
