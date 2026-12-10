#include "LoRa.h"
#include <string.h>

// registers
#define REG_FIFO                 0x00
#define REG_OP_MODE              0x01
#define REG_FRF_MSB              0x06
#define REG_PA_CONFIG            0x09
#define REG_OCP                  0x0B
#define REG_LNA                  0x0C
#define REG_FIFO_ADDR_PTR        0x0D
#define REG_FIFO_TX_BASE_ADDR    0x0E
#define REG_FIFO_RX_BASE_ADDR    0x0F
#define REG_FIFO_RX_CURRENT_ADDR 0x10
#define REG_IRQ_FLAGS            0x12
#define REG_RX_NB_BYTES          0x13
#define REG_PKT_SNR_VALUE        0x19
#define REG_PKT_RSSI_VALUE       0x1A
#define REG_MODEM_CONFIG_1       0x1D
#define REG_MODEM_CONFIG_2       0x1E
#define REG_PREAMBLE_MSB         0x20
#define REG_PAYLOAD_LENGTH       0x22
#define REG_MODEM_CONFIG_3       0x26
#define REG_IF_FREQ_2            0x2F
#define REG_IF_FREQ_1            0x30
#define REG_DETECT_OPTIMIZE      0x31
#define REG_SYNC_WORD            0x39
#define REG_VERSION              0x42
#define REG_PA_DAC               0x4D
// op modes
#define OP_LONG_RANGE   0x80
#define OP_LOW_FREQ     0x08
#define MODE_SLEEP      0x00
#define MODE_STANDBY    0x01
#define MODE_TX         0x03
#define MODE_RX_CONT    0x05
#define MODE_CAD        0x07
// irq flags
#define IRQ_CAD_DETECTED 0x01
#define IRQ_CAD_DONE     0x04
#define IRQ_TX_DONE      0x08
#define IRQ_CRC_ERROR    0x20
#define IRQ_RX_DONE      0x40
#define IRQ_ALL          0xFF
// chip version
#define CHIP_VERSION     0x12

// bandwidths in Hz, indexed by lora_bw_t
static const uint32_t bw_hz[] = {
    7800, 10400, 15600, 20800, 31250, 41700, 62500, 125000, 250000, 500000
};

/**
 * @brief Write a burst 2 the radio, sets l->spi_failed on error.
 * @param l    radio state
 * @param reg  start register
 * @param data bytes 2 write
 * @param len  byte count
 */
static void write_burst(lora_t *l, uint8_t reg, const uint8_t *data, size_t len)
{
    // bit 7 set = write
    if (l->port.transfer(l->port.ctx, reg | 0x80, data, NULL, len) != 0) {
        l->spi_failed = true;
    }
}

/**
 * @brief Read a burst 4m the radio, sets l->spi_failed on error.
 * @param l    radio state
 * @param reg  start register
 * @param data out buffer
 * @param len  byte count
 */
static void read_burst(lora_t *l, uint8_t reg, uint8_t *data, size_t len)
{
    // bit 7 clear = read
    if (l->port.transfer(l->port.ctx, reg & 0x7F, NULL, data, len) != 0) {
        l->spi_failed = true;
    }
}

/**
 * @brief Write one register.
 * @param l     radio state
 * @param reg   register
 * @param value value
 */
static void write_reg(lora_t *l, uint8_t reg, uint8_t value)
{
    write_burst(l, reg, &value, 1);
}

/**
 * @brief Read one register.
 * @param l   radio state
 * @param reg register
 * @return value
 */
static uint8_t read_reg(lora_t *l, uint8_t reg)
{
    uint8_t value = 0;
    read_burst(l, reg, &value, 1);
    return value;
}

/**
 * @brief Set the radio mode (sleep, standby, tx, rx, cad).
 * @param l    radio state
 * @param mode MODE_*
 */
static void set_mode(lora_t *l, uint8_t mode)
{
    uint8_t lf = (l->cfg.frequency_hz < 525000000UL) ? OP_LOW_FREQ : 0;
    write_reg(l, REG_OP_MODE, OP_LONG_RANGE | lf | mode);
}

/**
 * @brief Status of the last SPI ops.
 * @param l radio state
 * @return LORA_ERR_SPI if any transfer failed, else LORA_OK
 */
static lora_status_t spi_result(lora_t *l)
{
    return l->spi_failed ? LORA_ERR_SPI : LORA_OK;
}

/**
 * @brief Low data rate optimization check.
 * @param cfg config
 * @return true if symbol time > 16 ms
 */
static bool low_data_rate(const lora_config_t *cfg)
{
    // Tsym = 2^SF / BW
    return (1UL << cfg->spreading_factor) * 1000UL > 16UL * bw_hz[cfg->bandwidth];
}

/**
 * @brief Config range check.
 * @param c config
 * @return true if all params r in range
 */
static bool config_valid(const lora_config_t *c)
{
    return c->frequency_hz >= 137000000UL && c->frequency_hz <= 1020000000UL
        && (unsigned)c->bandwidth <= LORA_BW_500_KHZ
        && c->spreading_factor >= 7 && c->spreading_factor <= 12
        && c->coding_rate >= 5 && c->coding_rate <= 8
        && c->preamble_len >= 6
        && ((c->tx_power_dbm >= 2 && c->tx_power_dbm <= 17) || c->tx_power_dbm == 20);
}

/**
 * @brief Set tx power, configures PA_BOOST, PA_DAC & OCP.
 * @param l   radio state
 * @param dbm 2..17 or 20
 */
static void set_tx_power(lora_t *l, int8_t dbm)
{
    // per SX1278 datasheet, PA_DAC only 4 20 dBm, OCP protects the PA
    bool boost20 = (dbm == 20);
    uint8_t out = boost20 ? 15 : (uint8_t)(dbm - 2);
    uint8_t ocp_ma = boost20 ? 140 : 100;
    uint8_t trim = (ocp_ma <= 120) ? (ocp_ma - 45) / 5 : (ocp_ma + 30) / 10;

    write_reg(l, REG_PA_CONFIG, 0x80 | 0x70 | out);
    write_reg(l, REG_PA_DAC, boost20 ? 0x87 : 0x84);
    write_reg(l, REG_OCP, 0x20 | trim);
}

uint32_t lora_time_on_air_ms(const lora_config_t *cfg, size_t len)
{
    if (cfg == NULL || !config_valid(cfg)) {
        return 0;
    }

    int sf = cfg->spreading_factor;
    int de = low_data_rate(cfg) ? 2 : 0;
    int num = 8 * (int)len - 4 * sf + 28 + (cfg->crc ? 16 : 0);
    int den = 4 * (sf - de);
    int symbols = 8;

    if (num > 0) {
        // payload symbols per SX1278 datasheet
        symbols += ((num + den - 1) / den) * cfg->coding_rate;
    }

    // (preamble + symbols) * 2^SF / BW
    uint64_t quarters = (uint64_t)(cfg->preamble_len + symbols) * 4 + 17;
    uint64_t us = quarters * (1ULL << sf) * 1000000ULL / (4ULL * bw_hz[cfg->bandwidth]);
    return (uint32_t)((us + 999) / 1000);
}

lora_config_t lora_default_config(void)
{
    lora_config_t cfg = {
        .frequency_hz     = 433000000UL,
        .bandwidth        = LORA_BW_125_KHZ,
        .spreading_factor = 7,
        .coding_rate      = 5,
        .sync_word        = 0x12,
        .preamble_len     = 8,
        .tx_power_dbm     = 10,
        .crc              = true,
    };

    return cfg;
}

lora_status_t lora_init(lora_t *lora, const lora_port_t *port, const lora_config_t *cfg)
{
    if (lora == NULL || port == NULL || port->transfer == NULL || port->set_reset == NULL
        || port->delay_ms == NULL || port->millis == NULL) {
        return LORA_ERR_ARG;
    }

    memset(lora, 0, sizeof(*lora));
    lora->port = *port;
    lora->cfg = (cfg != NULL) ? *cfg : lora_default_config();

    if (!config_valid(&lora->cfg)) {
        return LORA_ERR_ARG;
    }

    const lora_config_t *c = &lora->cfg;
    // hw reset
    port->set_reset(port->ctx, false);
    port->delay_ms(port->ctx, 2);
    port->set_reset(port->ctx, true);
    port->delay_ms(port->ctx, 10);

    // radio present?
    if (read_reg(lora, REG_VERSION) != CHIP_VERSION) {
        return lora->spi_failed ? LORA_ERR_SPI : LORA_ERR_NOT_FOUND;
    }

    // sleep b4 changing LoRa params
    set_mode(lora, MODE_SLEEP);
    port->delay_ms(port->ctx, 10);
    set_mode(lora, MODE_SLEEP);
    // FRF = f * 2^19 / 32 MHz
    uint64_t frf = ((uint64_t)c->frequency_hz << 19) / 32000000ULL;
    uint8_t frf_bytes[3] = { (uint8_t)(frf >> 16), (uint8_t)(frf >> 8), (uint8_t)frf };
    write_burst(lora, REG_FRF_MSB, frf_bytes, sizeof(frf_bytes));
    set_tx_power(lora, c->tx_power_dbm);
    // whole FIFO 4 both tx & rx
    write_reg(lora, REG_FIFO_TX_BASE_ADDR, 0);
    write_reg(lora, REG_FIFO_RX_BASE_ADDR, 0);
    // max LNA gain
    write_reg(lora, REG_LNA, 0x23);
    // modem: bw, cr, sf, crc, LDRO + AGC auto
    write_reg(lora, REG_MODEM_CONFIG_1,
              (uint8_t)((c->bandwidth << 4) | ((c->coding_rate - 4) << 1)));
    write_reg(lora, REG_MODEM_CONFIG_2,
              (uint8_t)((c->spreading_factor << 4) | (c->crc ? 0x04 : 0)));
    write_reg(lora, REG_MODEM_CONFIG_3,
              (uint8_t)((low_data_rate(c) ? 0x08 : 0) | 0x04));
    uint8_t preamble[2] = { (uint8_t)(c->preamble_len >> 8), (uint8_t)c->preamble_len };
    write_burst(lora, REG_PREAMBLE_MSB, preamble, sizeof(preamble));
    write_reg(lora, REG_SYNC_WORD, c->sync_word);

    // IF freq workaround 4 BW >= 62.5 kHz
    if (c->bandwidth >= LORA_BW_62_5_KHZ && c->bandwidth < LORA_BW_500_KHZ) {
        write_reg(lora, REG_DETECT_OPTIMIZE, read_reg(lora, REG_DETECT_OPTIMIZE) & 0x7F);
        write_reg(lora, REG_IF_FREQ_2, 0x40);
        write_reg(lora, REG_IF_FREQ_1, 0x00);
    }

    return lora_start_receive(lora);
}

lora_status_t lora_start_receive(lora_t *lora)
{
    if (lora == NULL) {
        return LORA_ERR_ARG;
    }

    // clear IRQs, FIFO ptr 2 0, continuous rx
    lora->spi_failed = false;
    set_mode(lora, MODE_STANDBY);
    write_reg(lora, REG_IRQ_FLAGS, IRQ_ALL);
    write_reg(lora, REG_FIFO_ADDR_PTR, 0);
    set_mode(lora, MODE_RX_CONT);

    return spi_result(lora);
}

lora_status_t lora_sleep(lora_t *lora)
{
    if (lora == NULL) {
        return LORA_ERR_ARG;
    }

    lora->spi_failed = false;
    set_mode(lora, MODE_SLEEP);

    return spi_result(lora);
}

lora_status_t lora_send(lora_t *lora, const void *data, size_t len)
{
    if (lora == NULL || data == NULL || len == 0 || len > LORA_MAX_PAYLOAD) {
        return LORA_ERR_ARG;
    }

    // clear IRQs, load FIFO, start tx
    lora->spi_failed = false;
    set_mode(lora, MODE_STANDBY);
    write_reg(lora, REG_IRQ_FLAGS, IRQ_ALL);
    write_reg(lora, REG_FIFO_ADDR_PTR, 0);
    write_burst(lora, REG_FIFO, data, len);
    write_reg(lora, REG_PAYLOAD_LENGTH, (uint8_t)len);
    set_mode(lora, MODE_TX);
    // 1.5x airtime + margin
    uint32_t timeout = lora_time_on_air_ms(&lora->cfg, len) * 3 / 2 + 100;
    uint32_t start = lora->port.millis(lora->port.ctx);
    lora_status_t status = LORA_ERR_TIMEOUT;

    do {
        if (read_reg(lora, REG_IRQ_FLAGS) & IRQ_TX_DONE) {
            status = LORA_OK;
            break;
        }

        lora->port.delay_ms(lora->port.ctx, 1);
    } while (!lora->spi_failed && lora->port.millis(lora->port.ctx) - start < timeout);

    // back 2 rx
    bool failed = lora->spi_failed;
    lora_status_t rx = lora_start_receive(lora);

    if (failed || rx != LORA_OK) {
        return LORA_ERR_SPI;
    }

    return status;
}

lora_status_t lora_receive(lora_t *lora, lora_packet_t *packet, uint32_t timeout_ms)
{
    if (lora == NULL || packet == NULL) {
        return LORA_ERR_ARG;
    }

    lora->spi_failed = false;
    uint32_t start = lora->port.millis(lora->port.ctx);

    for (;;) {
        uint8_t irq = read_reg(lora, REG_IRQ_FLAGS);

        if (lora->spi_failed) {
            return LORA_ERR_SPI;
        }
        if (irq & IRQ_RX_DONE) {
            write_reg(lora, REG_IRQ_FLAGS, IRQ_ALL);

            if (irq & IRQ_CRC_ERROR) {
                lora->crc_errors++;

                return LORA_ERR_CRC;
            }

            packet->len = read_reg(lora, REG_RX_NB_BYTES);
            write_reg(lora, REG_FIFO_ADDR_PTR, read_reg(lora, REG_FIFO_RX_CURRENT_ADDR));

            if (packet->len > 0) {
                read_burst(lora, REG_FIFO, packet->data, packet->len);
            }

            int8_t snr_raw = (int8_t)read_reg(lora, REG_PKT_SNR_VALUE);
            int rssi_offset = (lora->cfg.frequency_hz < 525000000UL) ? -164 : -157;
            int rssi = rssi_offset + read_reg(lora, REG_PKT_RSSI_VALUE);

            // negative SNR lowers the real RSSI (SX1278 datasheet)
            if (snr_raw < 0) {
                rssi += snr_raw / 4;
            }

            packet->rssi_dbm = (int16_t)rssi;
            packet->snr_db = (int8_t)(snr_raw / 4);

            return spi_result(lora);
        }
        if (lora->port.millis(lora->port.ctx) - start >= timeout_ms) {
            return LORA_ERR_TIMEOUT;
        }

        lora->port.delay_ms(lora->port.ctx, 1);
    }
}

lora_status_t lora_channel_busy(lora_t *lora, bool *busy)
{
    if (lora == NULL || busy == NULL) {
        return LORA_ERR_ARG;
    }

    // CAD = listen b4 talk
    lora->spi_failed = false;
    *busy = false;
    set_mode(lora, MODE_STANDBY);
    write_reg(lora, REG_IRQ_FLAGS, IRQ_ALL);
    set_mode(lora, MODE_CAD);
    uint32_t timeout = ((4UL << lora->cfg.spreading_factor) * 1000UL)
                       / bw_hz[lora->cfg.bandwidth] + 20;
    uint32_t start = lora->port.millis(lora->port.ctx);
    lora_status_t status = LORA_ERR_TIMEOUT;

    do {
        uint8_t irq = read_reg(lora, REG_IRQ_FLAGS);

        if (irq & IRQ_CAD_DONE) {
            *busy = (irq & IRQ_CAD_DETECTED) != 0;
            status = LORA_OK;
            break;
        }

        lora->port.delay_ms(lora->port.ctx, 1);
    } while (!lora->spi_failed && lora->port.millis(lora->port.ctx) - start < timeout);

    // back 2 rx
    bool failed = lora->spi_failed;
    lora_status_t rx = lora_start_receive(lora);

    if (failed || rx != LORA_OK) {
        return LORA_ERR_SPI;
    }

    return status;
}
