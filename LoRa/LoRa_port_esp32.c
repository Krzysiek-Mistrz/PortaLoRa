#include "LoRa_port_esp32.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define SPI_CLOCK_HZ (8 * 1000 * 1000)

// @brief SPI transfer 4 esp32 -> returns 0 on success, -1 on failure
static int esp32_transfer(void *ctx, uint8_t addr, const uint8_t *tx, uint8_t *rx, size_t len)
{
    lora_esp32_t *hw = ctx;
    spi_transaction_t t = {
        .addr      = addr,
        .length    = len * 8,
        .tx_buffer = tx,
        .rx_buffer = rx,
    };

    return (spi_device_transmit(hw->spi, &t) == ESP_OK) ? 0 : -1; // we just transmit data type shi...
}

// @brief set the reset pin level, true = high, false = low
static void esp32_set_reset(void *ctx, bool level)
{
    lora_esp32_t *hw = ctx;
    gpio_set_level(hw->reset_pin, level);
}

// @brief delay in ms type shit...
static void esp32_delay(void *ctx, uint32_t ms)
{
    (void)ctx;
    TickType_t ticks = pdMS_TO_TICKS(ms);
    vTaskDelay(ticks > 0 ? ticks : 1);
}

// @brief returns current time in ms since boot
static uint32_t esp32_millis(void *ctx)
{
    (void)ctx;
    return (uint32_t)(esp_timer_get_time() / 1000);
}

esp_err_t lora_esp32_open(lora_esp32_t *hw, lora_port_t *port)
{
    if (hw == NULL || port == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    gpio_config_t reset_cfg = {
        .pin_bit_mask = 1ULL << hw->reset_pin, // we select rst pi by shift
        .mode         = GPIO_MODE_OUTPUT,
    };
    esp_err_t err = gpio_config(&reset_cfg);
    
    if (err != ESP_OK) {
        return err;
    }
    
    gpio_set_level(hw->reset_pin, 1);

    // configure the SPI bus and add the LoRa device
    spi_bus_config_t bus = {
        .sclk_io_num   = hw->sck_pin,
        .miso_io_num   = hw->miso_pin,
        .mosi_io_num   = hw->mosi_pin,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
    };
    err = spi_bus_initialize(hw->host, &bus, SPI_DMA_CH_AUTO);

    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) { /* magistrala już jest */
        return err;
    }

    spi_device_interface_config_t dev = {
        .address_bits   = 8,
        .mode           = 0,
        .clock_speed_hz = SPI_CLOCK_HZ,
        .spics_io_num   = hw->nss_pin,
        .queue_size     = 1,
    };
    err = spi_bus_add_device(hw->host, &dev, &hw->spi); // we add lora dev as slave

    if (err != ESP_OK) {
        return err;
    }

    // we basically fill the port w/ our impl 4 esp32
    *port = (lora_port_t){
        .ctx       = hw,
        .transfer  = esp32_transfer,
        .set_reset = esp32_set_reset,
        .delay_ms  = esp32_delay,
        .millis    = esp32_millis,
    };

    return ESP_OK;
}
