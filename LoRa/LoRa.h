/**
* The core is designed to be hardware-agnostic. Hardware is interfaced via lora_port_t:
*   STM32 -> LoRa_port_stm32.h
*   ESP32 -> LoRa_port_esp32.h
* Usage model:
*   lora_init()    -> the radio begins listening immediately
*   lora_receive() -> reception => non-blocking if timeout_ms = 0
*   lora_send()    -> blocking transmission; after completion, the radio returns to listening mode
* The radio operates in half-duplex and has a single buffer: ensure any pending data is received
* before calling lora_send(), as transmission will overwrite the FIFO. The library is not
* thread-safe—access a single lora_t object from only one task, or use a mutex.
*/

#ifndef LORA_H
#define LORA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LORA_MAX_PAYLOAD 255


// @brief status codes 4 lora ops
typedef enum {
    LORA_OK = 0,
    LORA_ERR_ARG,       // wrong arg || config
    LORA_ERR_SPI,       // SPI transfer failed
    LORA_ERR_NOT_FOUND, // radio not found
    LORA_ERR_TIMEOUT,   // no packet received 
    LORA_ERR_CRC        // CRC error in received packet ie. fucked up packet...
} lora_status_t;

// @brief LoRa bandwidths -> region specific.
// 125kHz is the most common and is used in the US, EU, and Asia
// 4 EU: 7.8kHz, 10.4kHz, 15.6kHz, 20.8kHz, 31.25kHz, 41.7kHz, 62.5kHz, 125kHz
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

// @brief lora port abstraction 4 hw agnostic ops
typedef struct {
    void *ctx; // context pointer passed 2 all callbacks
    int (*transfer)(void *ctx, uint8_t addr, const uint8_t *tx, uint8_t *rx, size_t len); // transfer func 4 read/write regs
    void (*set_reset)(void *ctx, bool level); // func 2 reset pin lvl
    void (*delay_ms)(void *ctx, uint32_t ms); // func 2 delay in ms
    uint32_t (*millis)(void *ctx); // gettin cuurrent time in ms
} lora_port_t;

// @brief lora config struct ie. used 2 config the radio
typedef struct {
    uint32_t  frequency_hz; // frequency in Hz, e.g. 433000000UL
    lora_bw_t bandwidth; // bandwidth enum
    uint8_t   spreading_factor; // how many chips per symbol, 7..12
    uint8_t   coding_rate;  // how many additional bits per symbol, 4/5..4/8
    uint8_t   sync_word;    // receiver will only accept packets w/ this sync word
    uint16_t  preamble_len;     // seq at the beginning of each packet, 6..65535
    int8_t    tx_power_dbm;     // power 2 transmit in dBm, 2..20
    bool      crc;  // crc
} lora_config_t;

// @brief lora packet struct ie. used 2 hold received data
typedef struct {
    uint8_t data[LORA_MAX_PAYLOAD]; // buffer 4 received data
    uint8_t len; // length of received data
    int16_t rssi_dbm; // received signal strength in dBm
    int8_t  snr_db; // signal to noise ratio in dB worse if its negative type shi...
} lora_packet_t;

// @brief lora object struct ie. used 2 hold state of the radio
typedef struct {
    lora_port_t   port; // port which is used 2 interface w/ the radio
    lora_config_t cfg; // config of the radio
    uint32_t      crc_errors; // counetr of crc errors in received packets
    bool          spi_failed; // true if last SPI transfer failed
} lora_t;

// @brief defualt config 4 lora -> 433 MHz, BW125, SF7, CR4/5, sync 0x12, preambuła 8, CRC, 10 dBm
lora_config_t lora_default_config(void);

// @brief reset & config 4 radio & start listening. cfg == NULL means lora_default_config()
lora_status_t lora_init(lora_t *lora, const lora_port_t *port, const lora_config_t *cfg);

// @brief blocking send of 1..255B, after send radio returns 2 listening mode
lora_status_t lora_send(lora_t *lora, const void *data, size_t len);

// @brief waits 4 packet w/ timeout_ms if timeout_ms == 0 then check w/ immediate ret
lora_status_t lora_receive(lora_t *lora, lora_packet_t *packet, uint32_t timeout_ms);

// @brief agin start listening after lora_send() or lora_receive() type shi...
lora_status_t lora_start_receive(lora_t *lora);

// @brief put the radio to sleep, saves power, must call lora_start_receive() 2 wake it up
lora_status_t lora_sleep(lora_t *lora);

// @brief listens before sending & returns true if channel is busy 
lora_status_t lora_channel_busy(lora_t *lora, bool *busy);

// @brief returns time on air in ms 4 given cfg & paylaoad len, returns 0 if cfg is invalid, where time on air = preamble + payload 
uint32_t lora_time_on_air_ms(const lora_config_t *cfg, size_t len);

#ifdef __cplusplus
}
#endif


#endif /* LORA_H */
