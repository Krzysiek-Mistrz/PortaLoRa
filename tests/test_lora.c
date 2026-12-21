// host tests of the lora core: a simulated sx127x register file behind lora_port_t, no hardware needed
// build & run: tests/run.sh

#include <stdio.h>
#include <string.h>
#include "LoRa.h"
#include "LoRa_waveshare.h"

#define CHECK(cond) do { if (!(cond)) { printf("  FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static int failures;

// regs we poke at from the tests, same values as in LoRa.c
#define R_FIFO      0x00
#define R_OP_MODE   0x01
#define R_FRF_MSB   0x06
#define R_PA_CONFIG 0x09
#define R_PTR       0x0D
#define R_IRQ       0x12
#define R_RX_NB     0x13
#define R_SNR       0x19
#define R_RSSI      0x1A
#define R_MODEM_1   0x1D
#define R_MODEM_2   0x1E
#define R_PAYLOAD   0x22
#define R_SYNC      0x39
#define R_VERSION   0x42

typedef struct {
    uint8_t regs[128];
    uint8_t fifo[256];
    uint8_t ptr;                // fifo pointer, moves w/ every fifo byte
    uint8_t sent[256]; int sent_len;
    uint32_t now;               // fake clock, only delay_ms moves it
    int resets;                 // number of reset pulses
    bool absent;                // no radio on the bus, version reads 0
    bool spi_fails;             // every transfer fails
    bool tx_stalls;             // tx_done never comes
    bool cad_stalls;            // cad_done never comes
    bool cad_busy;              // cad finds a signal
} sim_t;

static void sim_reset(sim_t *s)
{
    memset(s, 0, sizeof(*s));
}

// a fifo byte moves the pointer, everything else is a plain register, bursts walk through the regs
static int sim_transfer(void *c, uint8_t addr, const uint8_t *tx, uint8_t *rx, size_t len)
{
    sim_t *s = c;
    uint8_t reg = addr & 0x7F;

    if (s->spi_fails) {
        return -1;
    }

    for (size_t i = 0; i < len; i++) {
        uint8_t r = (reg == R_FIFO) ? R_FIFO : (uint8_t)(reg + i);

        if (addr & 0x80) {
            uint8_t v = tx[i];

            if (r == R_FIFO) {
                s->fifo[s->ptr++] = v;
            } else if (r == R_IRQ) {
                s->regs[R_IRQ] &= (uint8_t)~v;          // write 1 clears
            } else if (r == R_PTR) {
                s->regs[r] = v;
                s->ptr = v;
            } else {
                s->regs[r] = v;
            }

            if (r == R_OP_MODE) {
                uint8_t mode = v & 0x07;

                if (mode == 0x03 && !s->tx_stalls) {
                    memcpy(s->sent, s->fifo, s->regs[R_PAYLOAD]);
                    s->sent_len = s->regs[R_PAYLOAD];
                    s->regs[R_IRQ] |= 0x08;
                } else if (mode == 0x07 && !s->cad_stalls) {
                    s->regs[R_IRQ] |= 0x04 | (s->cad_busy ? 0x01 : 0);
                }
            }
        } else if (r == R_FIFO) {
            rx[i] = s->fifo[s->ptr++];
        } else if (r == R_VERSION) {
            rx[i] = s->absent ? 0x00 : 0x12;
        } else {
            rx[i] = s->regs[r];
        }
    }

    return 0;
}

static void sim_reset_pin(void *c, bool level) { sim_t *s = c; if (!level) s->resets++; }
static void sim_delay(void *c, uint32_t ms) { ((sim_t *)c)->now += ms; }
static uint32_t sim_millis(void *c) { return ((sim_t *)c)->now; }

static lora_port_t sim_port(sim_t *s)
{
    lora_port_t p = { .ctx = s, .transfer = sim_transfer, .set_reset = sim_reset_pin,
                      .delay_ms = sim_delay, .millis = sim_millis };
    return p;
}

// a packet the "radio" heard, rssi_raw and snr_raw are the register values
static void sim_inject(sim_t *s, const uint8_t *data, uint8_t len, uint8_t rssi_raw, int8_t snr_raw, bool crc_err)
{
    memcpy(s->fifo, data, len);
    s->regs[R_RX_NB] = len;
    s->regs[R_RSSI] = rssi_raw;
    s->regs[R_SNR] = (uint8_t)snr_raw;
    s->regs[R_IRQ] |= 0x40 | (crc_err ? 0x20 : 0);
}

static void test_airtime(void)
{
    printf("time on air & default config\n");
    lora_config_t c = lora_default_config();

    CHECK(c.frequency_hz == 433000000UL && c.bandwidth == LORA_BW_125_KHZ && c.spreading_factor == 7);
    CHECK(c.coding_rate == 5 && c.sync_word == 0x12 && c.preamble_len == 8 && c.tx_power_dbm == 10 && c.crc);

    // semtech calculator says 41.2 ms 4 10 bytes at sf7 bw125, we round up
    CHECK(lora_time_on_air_ms(&c, 10) == 42);
    CHECK(lora_time_on_air_ms(&c, 100) > lora_time_on_air_ms(&c, 10));

    lora_config_t sf12 = c;
    sf12.spreading_factor = 12;
    CHECK(lora_time_on_air_ms(&sf12, 10) > 10 * lora_time_on_air_ms(&c, 10));

    lora_config_t bad = c;
    bad.spreading_factor = 6;
    CHECK(lora_time_on_air_ms(&bad, 10) == 0);
    CHECK(lora_time_on_air_ms(NULL, 10) == 0);
}

static void test_init(void)
{
    printf("init\n");
    sim_t s; lora_t l; lora_port_t p;

    sim_reset(&s); p = sim_port(&s);
    CHECK(lora_init(NULL, &p, NULL) == LORA_ERR_ARG);
    CHECK(lora_init(&l, NULL, NULL) == LORA_ERR_ARG);

    lora_port_t incomplete = p;
    incomplete.millis = NULL;
    CHECK(lora_init(&l, &incomplete, NULL) == LORA_ERR_ARG);

    lora_config_t bad = lora_default_config();
    bad.coding_rate = 9;
    CHECK(lora_init(&l, &p, &bad) == LORA_ERR_ARG);

    s.absent = true;
    CHECK(lora_init(&l, &p, NULL) == LORA_ERR_NOT_FOUND);

    sim_reset(&s); s.spi_fails = true;
    CHECK(lora_init(&l, &p, NULL) == LORA_ERR_SPI);

    // default config -> frf 433 MHz = 0x6C4000, bw125 cr4/5, sf7 + crc, sync 0x12, pa_boost 8 dBm over min
    sim_reset(&s);
    CHECK(lora_init(&l, &p, NULL) == LORA_OK);
    CHECK(s.resets == 1);
    CHECK(s.regs[R_FRF_MSB] == 0x6C && s.regs[R_FRF_MSB + 1] == 0x40 && s.regs[R_FRF_MSB + 2] == 0x00);
    CHECK(s.regs[R_MODEM_1] == 0x72);
    CHECK(s.regs[R_MODEM_2] == 0x74);
    CHECK(s.regs[R_SYNC] == 0x12);
    CHECK(s.regs[R_PA_CONFIG] == 0xF8);
    CHECK(s.regs[R_OP_MODE] == 0x8D);       // lora + low freq + rx continuous, listening right away

    // custom config lands in the regs, 868 MHz is high freq so no low freq bit
    lora_config_t c = lora_default_config();
    c.frequency_hz = 868000000UL; c.spreading_factor = 10; c.sync_word = 0x34; c.crc = false;
    sim_reset(&s);
    CHECK(lora_init(&l, &p, &c) == LORA_OK);
    CHECK(s.regs[R_SYNC] == 0x34);
    CHECK(s.regs[R_MODEM_2] == 0xA0);
    CHECK(s.regs[R_OP_MODE] == 0x85);
}

static void test_send(void)
{
    printf("send\n");
    sim_t s; lora_t l; lora_port_t p;
    uint8_t buf[LORA_MAX_PAYLOAD + 1] = { 0 };

    sim_reset(&s); p = sim_port(&s);
    CHECK(lora_init(&l, &p, NULL) == LORA_OK);

    CHECK(lora_send(&l, "hej", 3) == LORA_OK);
    CHECK(s.sent_len == 3 && memcmp(s.sent, "hej", 3) == 0);
    CHECK(s.regs[R_OP_MODE] == 0x8D);       // back to listening

    CHECK(lora_send(&l, buf, LORA_MAX_PAYLOAD) == LORA_OK && s.sent_len == LORA_MAX_PAYLOAD);

    CHECK(lora_send(NULL, "a", 1) == LORA_ERR_ARG);
    CHECK(lora_send(&l, NULL, 1) == LORA_ERR_ARG);
    CHECK(lora_send(&l, "a", 0) == LORA_ERR_ARG);
    CHECK(lora_send(&l, buf, LORA_MAX_PAYLOAD + 1) == LORA_ERR_ARG);

    // tx_done never comes -> we give up after 1.5x airtime + 100 ms & go back 2 rx
    uint32_t t0 = s.now;
    s.tx_stalls = true;
    CHECK(lora_send(&l, "hej", 3) == LORA_ERR_TIMEOUT);
    CHECK(s.now - t0 >= 100 && s.now - t0 < 300);
    CHECK(s.regs[R_OP_MODE] == 0x8D);

    s.spi_fails = true;
    CHECK(lora_send(&l, "hej", 3) == LORA_ERR_SPI);
}

static void test_receive(void)
{
    printf("receive\n");
    sim_t s; lora_t l; lora_port_t p;
    static lora_packet_t pkt;
    const uint8_t msg[5] = { 1, 2, 3, 4, 5 };

    sim_reset(&s); p = sim_port(&s);
    CHECK(lora_init(&l, &p, NULL) == LORA_OK);

    CHECK(lora_receive(&l, &pkt, 0) == LORA_ERR_TIMEOUT);

    uint32_t t0 = s.now;
    CHECK(lora_receive(&l, &pkt, 20) == LORA_ERR_TIMEOUT);
    CHECK(s.now - t0 >= 20);

    // 433 MHz: rssi = -164 + raw, positive snr leaves it alone
    sim_inject(&s, msg, 5, 100, 40, false);
    CHECK(lora_receive(&l, &pkt, 0) == LORA_OK);
    CHECK(pkt.len == 5 && memcmp(pkt.data, msg, 5) == 0);
    CHECK(pkt.rssi_dbm == -64 && pkt.snr_db == 10);
    CHECK(s.regs[R_IRQ] == 0);                              // flags cleared, next call times out
    CHECK(lora_receive(&l, &pkt, 0) == LORA_ERR_TIMEOUT);

    // negative snr drags the real rssi down by snr / 4
    sim_inject(&s, msg, 5, 100, -20, false);
    CHECK(lora_receive(&l, &pkt, 0) == LORA_OK);
    CHECK(pkt.rssi_dbm == -69 && pkt.snr_db == -5);

    // crc error is counted & reported
    sim_inject(&s, msg, 5, 100, 0, true);
    CHECK(lora_receive(&l, &pkt, 0) == LORA_ERR_CRC);
    CHECK(l.crc_errors == 1);

    CHECK(lora_receive(NULL, &pkt, 0) == LORA_ERR_ARG);
    CHECK(lora_receive(&l, NULL, 0) == LORA_ERR_ARG);

    s.spi_fails = true;
    CHECK(lora_receive(&l, &pkt, 10) == LORA_ERR_SPI);
}

static void test_modes(void)
{
    printf("sleep, cad & start_receive\n");
    sim_t s; lora_t l; lora_port_t p;
    bool busy = true;

    sim_reset(&s); p = sim_port(&s);
    CHECK(lora_init(&l, &p, NULL) == LORA_OK);

    CHECK(lora_sleep(&l) == LORA_OK && (s.regs[R_OP_MODE] & 0x07) == 0x00);
    CHECK(lora_start_receive(&l) == LORA_OK && (s.regs[R_OP_MODE] & 0x07) == 0x05);
    CHECK(lora_sleep(NULL) == LORA_ERR_ARG && lora_start_receive(NULL) == LORA_ERR_ARG);

    CHECK(lora_channel_busy(&l, &busy) == LORA_OK && busy == false);
    CHECK((s.regs[R_OP_MODE] & 0x07) == 0x05);              // back in rx after the cad

    s.cad_busy = true;
    CHECK(lora_channel_busy(&l, &busy) == LORA_OK && busy == true);

    s.cad_stalls = true;
    CHECK(lora_channel_busy(&l, &busy) == LORA_ERR_TIMEOUT && busy == false);

    CHECK(lora_channel_busy(NULL, &busy) == LORA_ERR_ARG);
    CHECK(lora_channel_busy(&l, NULL) == LORA_ERR_ARG);

    s.spi_fails = true;
    CHECK(lora_channel_busy(&l, &busy) == LORA_ERR_SPI);
}

static void test_waveshare(void)
{
    printf("waveshare frames\n");
    sim_t s; lora_t l; lora_port_t p;
    static lora_packet_t pkt;
    uint8_t big[LORA_WAVESHARE_MAX_PAYLOAD + 1] = { 0 };
    const uint8_t *data; size_t n;

    sim_reset(&s); p = sim_port(&s);
    CHECK(lora_init(&l, &p, NULL) == LORA_OK);

    // dongle wants 00 00 00 11 in front of the data
    CHECK(lora_waveshare_send(&l, "hello", 5) == LORA_OK);
    CHECK(s.sent_len == 9);
    CHECK(s.sent[0] == 0 && s.sent[1] == 0 && s.sent[2] == 0 && s.sent[3] == 0x11);
    CHECK(memcmp(&s.sent[4], "hello", 5) == 0);

    CHECK(lora_waveshare_send(&l, big, LORA_WAVESHARE_MAX_PAYLOAD) == LORA_OK);
    CHECK(lora_waveshare_send(&l, big, LORA_WAVESHARE_MAX_PAYLOAD + 1) == LORA_ERR_ARG);
    CHECK(lora_waveshare_send(&l, NULL, 1) == LORA_ERR_ARG);
    CHECK(lora_waveshare_send(&l, "a", 0) == LORA_ERR_ARG);

    // parse points into the packet, no copy
    pkt.len = 7; memcpy(pkt.data, "\0\0\0\x11" "abc", 7);
    CHECK(lora_waveshare_parse(&pkt, &data, &n) && n == 3 && data == &pkt.data[4] && memcmp(data, "abc", 3) == 0);

    pkt.len = 4;                                            // header only, no data
    CHECK(!lora_waveshare_parse(&pkt, &data, &n));
    pkt.len = 7; pkt.data[1] = 5;                           // not a dongle frame
    CHECK(!lora_waveshare_parse(&pkt, &data, &n));
    CHECK(!lora_waveshare_parse(NULL, &data, &n) && !lora_waveshare_parse(&pkt, NULL, &n) && !lora_waveshare_parse(&pkt, &data, NULL));
}

int main(void)
{
    test_airtime();
    test_init();
    test_send();
    test_receive();
    test_modes();
    test_waveshare();

    if (failures) { printf("%d FAILED\n", failures); return 1; }
    printf("all ok\n");
    return 0;
}
