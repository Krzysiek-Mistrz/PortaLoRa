#include "LoRa_port_stm32.h"

#define SPI_TIMEOUT_MS 100U

// @brief SPI transfer 4 STM32 HAL returns 0 on success, -1 on failure
static int stm32_transfer(void *ctx, uint8_t addr, const uint8_t *tx, uint8_t *rx, size_t len)
{
    // ctx is a pointer to lora_stm32_t struct, which contains the SPI handle and the CS pin info
    lora_stm32_t *hw = ctx;
    HAL_StatusTypeDef st;
    HAL_GPIO_WritePin(hw->cs_port, hw->cs_pin, GPIO_PIN_RESET);
    st = HAL_SPI_Transmit(hw->hspi, &addr, 1, SPI_TIMEOUT_MS); // send the address byte first

    if (st == HAL_OK && len > 0) {
        if (tx != NULL) {
            // if tx is not NULL, we are writing data to the radio, so we transmit the data
            st = HAL_SPI_Transmit(hw->hspi, (uint8_t *)tx, (uint16_t)len, SPI_TIMEOUT_MS);
        } else {
            // if tx is NULL, we are reading data 4m the radio, so we receive the data
            st = HAL_SPI_Receive(hw->hspi, rx, (uint16_t)len, SPI_TIMEOUT_MS);
        }
    }

    HAL_GPIO_WritePin(hw->cs_port, hw->cs_pin, GPIO_PIN_SET);

    return (st == HAL_OK) ? 0 : -1;
}

// @brief set the reset pin level, true = high, false = low
static void stm32_set_reset(void *ctx, bool level)
{
    lora_stm32_t *hw = ctx;
    HAL_GPIO_WritePin(hw->reset_port, hw->reset_pin, level ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

__weak void lora_stm32_delay_ms(uint32_t ms)
{
    HAL_Delay(ms);
}

// @brief delay in ms type shit...
static void stm32_delay(void *ctx, uint32_t ms)
{
    (void)ctx;
    lora_stm32_delay_ms(ms);
}

// @brief returns current time in ms since boot
static uint32_t stm32_millis(void *ctx)
{
    (void)ctx;
    return HAL_GetTick();
}

lora_port_t lora_stm32_port(lora_stm32_t *hw)
{
    HAL_GPIO_WritePin(hw->cs_port, hw->cs_pin, GPIO_PIN_SET);

    lora_port_t port = {
        .ctx       = hw,
        .transfer  = stm32_transfer,
        .set_reset = stm32_set_reset,
        .delay_ms  = stm32_delay,
        .millis    = stm32_millis,
    };
    
    return port;
}
