#include "control.h"
#include <stdio.h>
#include <assert.h>
#include <string.h>

/* Replay the Proteus example with distinct light readings for each zone. */
static void test_office_demo(void)
{
    Office office = {
        .now = {10, 30, 10}, .time_ok = true, .adc_ok = true,
        .reference = 3000, .motion = 0x0C,
        .adc = {3603, 2948, 410, 2006, 3112, 3808, 2416}
    };
    const uint8_t automatic[ZONES] = {0, 0, 4, 2, 0, 0};
    const uint8_t standby[ZONES] = {1, 1, 4, 2, 1, 1};

    regulate(&office);
    assert(memcmp(office.level, automatic, sizeof automatic) == 0);

    office.motion = 0x08;  /* P3 off, P4 still on */
    regulate(&office);
    assert(office.level[2] == 1 && office.level[3] == 2);

    office.motion = 0x0C;
    office.adc[OUTDOOR] = 983;
    regulate(&office);
    assert(memcmp(office.level, standby, sizeof standby) == 0);

    assert(key_action(&office, '4'));
    assert(key_action(&office, '*'));
    regulate(&office);
    assert(office.level[2] == 4 && office.level[3] == 1);
    assert(key_action(&office, '7'));
    regulate(&office);
    assert(memcmp(office.level, standby, sizeof standby) == 0);
    puts("Office demo: mixed light levels, motion, standby and override OK");
}

int main(void)
{
    test_office_demo();
    Office v = {.time_ok=true,.adc_ok=true,.reference=3000};
    for (unsigned m=0;m<1440;m++) {
        Clock t={m/60,m%60,59};
        assert(working(t)==(m>=480 && m<1090));
    }
    puts("Schedule: 1440 minutes OK");
    assert(parse_clock("080000",&v.now));
    assert(!parse_clock("240000",&v.now));
    assert(!parse_clock("116002",&v.now));
    assert(!parse_clock("0a0000",&v.now));
    assert(!parse_clock("08100",&v.now));
    v.adc[OUTDOOR]=1499;
    assert(is_dark(&v));
    v.adc[OUTDOOR]=1500;
    assert(!is_dark(&v));
    v.reference=0;
    assert(!is_dark(&v));
    v.reference=3000;
    const unsigned step[]={0,820,1639,2458,3277};
    const uint8_t mask[]={255,254,252,248,240};
    for (int i=0;i<5;i++) assert(relay_byte(i)==mask[i]);
    for (unsigned x=0;x<4096;x++) {
        unsigned b=0;
        while (b<4 && x>=step[b+1]) b++;
        assert(band(x)==b);
        for (int i=0;i<6;i++) v.adc[i]=x;
        for(int dark=0;dark<2;dark++) {
            v.adc[OUTDOOR]=dark?1000:2000;
            for(int j=0;j<64;j++) {
                v.motion=j;
                regulate(&v);
                for(int i=0;i<6;i++)
                    assert(v.level[i]==((j&(1<<i)) ? 4-b :
                                        (dark||b<=2)));
            }
        }
    }
    puts("ADC: 4096 codes x 2 street conditions x 64 PIR masks OK");
    assert(key_action(&v,'4'));
    for(int i=0;i<3;i++) assert(key_action(&v,'#'));
    regulate(&v);
    assert(v.level[3]==3 && v.manual==8 && v.level[2]==0);
    assert(key_action(&v,'7'));
    regulate(&v);
    assert(v.level[3]==0 && v.manual==0);
    for(int i=0;i<8;i++)key_action(&v,'+');
    regulate(&v);
    assert(v.level[3]==4);
    v.now=(Clock){18,10,0};
    regulate(&v);
    assert(!v.level[3] && !key_action(&v,'+'));
    key_action(&v,'0');
    assert(!v.manual);
    puts("Manual zone 4, limit, automatic return and cut-off OK");
    assert(!due(98999,0,99) && due(99000,0,99));
    assert(due(500,UINT32_MAX-499,1));
    assert(checksum((const uint8_t *)"123456789",9)==0x29B1);
    uint8_t p[32];uint32_t seq;
    pack_record(p,&v,987);
    assert(record_valid(p,&seq)&&seq==987);
    for(int bit=0;bit<256;bit++){
        p[bit/8]^=1<<(bit%8);
        assert(!record_valid(p,&seq));
        p[bit/8]^=1<<(bit%8);
    }
    for(int k=0;k<SLOTS;k++){
        unsigned a=64+32*k;
        assert(a>=64 && a+32<=32768 && (a%64)+32<=64);
    }
    puts("Timer rollover, CRC, 256 single-bit errors, 1022 slots OK");
    return 0;
}
