// ESP32 port of the LoRa lib, fills lora_port_t

#ifndef LORA_PORT_ESP32_H
#define LORA_PORT_ESP32_H

#include "LoRa.h"
#include "driver/spi_master.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif


/** @brief ESP32 SPI + GPIO config 4 the LoRa lib. */
typedef struct {
    spi_host_device_t host; // SPI host, eg. SPI2_HOST
    int sck_pin;   // e.g. 12
    int miso_pin;
    int mosi_pin;
    int nss_pin;   // CS
    int reset_pin;
    spi_device_handle_t spi; // filled in by lora_esp32_open()
} lora_esp32_t;

/**
 * @brief Init the SPI bus & pins and fill the port 4 lora_init().
 * @param hw   pins & SPI host, hw->spi gets filled
 * @param port out: port 4 lora_init()
 * @return ESP_OK or an esp_err_t from gpio/spi drivers
 */
esp_err_t lora_esp32_open(lora_esp32_t *hw, lora_port_t *port);

#ifdef __cplusplus
}
#endif


#endif // LORA_PORT_ESP32_H
