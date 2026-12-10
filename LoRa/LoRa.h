// hw-agnostic SX127x core, hw is interfaced via lora_port_t:
//   STM32 -> LoRa_port_stm32.h
//   ESP32 -> LoRa_port_esp32.h
// usage:
//   lora_init()    -> radio starts listening immediately
//   lora_receive() -> non-blocking if timeout_ms == 0
//   lora_send()    -> blocking, radio goes back 2 listening afterwards
// half-duplex & single FIFO: receive pending data b4 lora_send(), it overwrites the FIFO
// not thread-safe: use one lora_t from one task or guard it w/ a mutex

#ifndef LORA_H
#define LORA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LORA_MAX_PAYLOAD 255


// status codes 4 lora ops
typedef enum {
    LORA_OK = 0,
    LORA_ERR_ARG,       // wrong arg || config
    LORA_ERR_SPI,       // SPI transfer failed
    LORA_ERR_NOT_FOUND, // radio not found
    LORA_ERR_TIMEOUT,   // no packet received
    LORA_ERR_CRC        // CRC error in received packet
} lora_status_t;

// LoRa bandwidths, 125 kHz is the most common (US, EU, Asia)
typedef enum {
    LORA_BW_7_8_KHZ = 0,
    LORA_BW_10_4_KHZ,
    LORA_BW_15_6_KHZ,
    LORA_BW_20_8_KHZ,
    LORA_BW_31_25_KHZ,
    LORA_BW_41_7_KHZ,
    LORA_BW_62_5_KHZ,
    LORA_BW_125_KHZ,
    LORA_BW_250_KHZ,
    LORA_BW_500_KHZ
} lora_bw_t;

/** @brief HW port abstraction, filled by LoRa_port_*.h. */
typedef struct {
    void *ctx; // context pointer passed 2 all callbacks
    int (*transfer)(void *ctx, uint8_t addr, const uint8_t *tx, uint8_t *rx, size_t len); // transfer func 4 read/write regs
    void (*set_reset)(void *ctx, bool level); // func 2 reset pin lvl
    void (*delay_ms)(void *ctx, uint32_t ms); // func 2 delay in ms
    uint32_t (*millis)(void *ctx); // current time in ms
} lora_port_t;

/** @brief Radio configuration. */
typedef struct {
    uint32_t  frequency_hz; // frequency in Hz, e.g. 433000000UL
    lora_bw_t bandwidth; // bandwidth enum
    uint8_t   spreading_factor; // how many chips per symbol, 7..12
    uint8_t   coding_rate;  // how many additional bits per symbol, 4/5..4/8
    uint8_t   sync_word;    // receiver will only accept packets w/ this sync word
    uint16_t  preamble_len;     // preamble symbols, 6..65535
    int8_t    tx_power_dbm;     // 2..17 or 20 dBm
    bool      crc;  // payload CRC on/off
} lora_config_t;

/** @brief Received packet. */
typedef struct {
    uint8_t data[LORA_MAX_PAYLOAD]; // buffer 4 received data
    uint8_t len; // length of received data
    int16_t rssi_dbm; // received signal strength in dBm
    int8_t  snr_db; // SNR in dB, worse if negative
} lora_packet_t;

/** @brief Radio state, one per radio. */
typedef struct {
    lora_port_t   port; // port which is used 2 interface w/ the radio
    lora_config_t cfg; // config of the radio
    uint32_t      crc_errors; // CRC errors seen so far
    bool          spi_failed; // true if last SPI transfer failed
} lora_t;

/**
 * @brief Default config: 433 MHz, BW125, SF7, CR4/5, sync 0x12, preamble 8, CRC, 10 dBm.
 * @return config struct
 */
lora_config_t lora_default_config(void);

/**
 * @brief Reset & configure the radio, then start listening.
 * @param lora radio state
 * @param port hw port
 * @param cfg  config, NULL = lora_default_config()
 * @return LORA_OK, LORA_ERR_ARG, LORA_ERR_SPI or LORA_ERR_NOT_FOUND
 */
lora_status_t lora_init(lora_t *lora, const lora_port_t *port, const lora_config_t *cfg);

/**
 * @brief Blocking send, radio goes back 2 listening afterwards.
 * @param lora radio state
 * @param data payload
 * @param len  1..LORA_MAX_PAYLOAD
 * @return LORA_OK, LORA_ERR_ARG, LORA_ERR_SPI or LORA_ERR_TIMEOUT
 */
lora_status_t lora_send(lora_t *lora, const void *data, size_t len);

/**
 * @brief Wait 4 a packet.
 * @param lora       radio state
 * @param packet     out: received packet
 * @param timeout_ms 0 = check once & return
 * @return LORA_OK, LORA_ERR_TIMEOUT, LORA_ERR_CRC, LORA_ERR_SPI or LORA_ERR_ARG
 */
lora_status_t lora_receive(lora_t *lora, lora_packet_t *packet, uint32_t timeout_ms);

/**
 * @brief Start listening again, e.g. after lora_sleep().
 * @param lora radio state
 * @return LORA_OK, LORA_ERR_ARG or LORA_ERR_SPI
 */
lora_status_t lora_start_receive(lora_t *lora);

/**
 * @brief Put the radio 2 sleep, call lora_start_receive() 2 wake it up.
 * @param lora radio state
 * @return LORA_OK, LORA_ERR_ARG or LORA_ERR_SPI
 */
lora_status_t lora_sleep(lora_t *lora);

/**
 * @brief Channel activity detection (listen b4 talk).
 * @param lora radio state
 * @param busy out: true if the channel is busy
 * @return LORA_OK, LORA_ERR_ARG, LORA_ERR_SPI or LORA_ERR_TIMEOUT
 */
lora_status_t lora_channel_busy(lora_t *lora, bool *busy);

/**
 * @brief Time on air (preamble + payload).
 * @param cfg config
 * @param len payload length
 * @return time in ms, 0 if cfg is invalid
 */
uint32_t lora_time_on_air_ms(const lora_config_t *cfg, size_t len);

#ifdef __cplusplus
}
#endif


#endif /* LORA_H */
