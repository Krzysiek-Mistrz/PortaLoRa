/**
* port of the LoRa library 4 ESP32. we just fill in the abstraction 4 defined in lora lib
*/

#ifndef LORA_PORT_ESP32_H
#define LORA_PORT_ESP32_H

#include "LoRa.h"
#include "driver/spi_master.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif


// @brief ESP32 SPI + GPIO config for LoRa lib
typedef struct {
    spi_host_device_t host; // SPI host, eg. SPI2_HOST
    int sck_pin;  // SCK pin number, e.g. 12
    int miso_pin; // ...
    int mosi_pin;
    int nss_pin;
    int reset_pin;
    spi_device_handle_t spi; // handle 4m SPI device, filled in by lora_esp32_open()
} lora_esp32_t;

// @brief initializes the SPI bus and pins; returns a port for lora_init()
esp_err_t lora_esp32_open(lora_esp32_t *hw, lora_port_t *port);

#ifdef __cplusplus
}
#endif


#endif // LORA_PORT_ESP32_H
