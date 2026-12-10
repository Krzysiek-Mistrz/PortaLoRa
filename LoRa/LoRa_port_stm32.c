#include "LoRa_port_stm32.h"

#define SPI_TIMEOUT_MS 100U

/** @brief SPI transfer, addr byte then len data bytes. @return 0 ok, -1 fail */
static int stm32_transfer(void *ctx, uint8_t addr, const uint8_t *tx, uint8_t *rx, size_t len)
{
    lora_stm32_t *hw = ctx;
    HAL_StatusTypeDef st;
    HAL_GPIO_WritePin(hw->cs_port, hw->cs_pin, GPIO_PIN_RESET);
    st = HAL_SPI_Transmit(hw->hspi, &addr, 1, SPI_TIMEOUT_MS);

    if (st == HAL_OK && len > 0) {
        if (tx != NULL) {
            // write
            st = HAL_SPI_Transmit(hw->hspi, (uint8_t *)tx, (uint16_t)len, SPI_TIMEOUT_MS);
        } else {
            // read
            st = HAL_SPI_Receive(hw->hspi, rx, (uint16_t)len, SPI_TIMEOUT_MS);
        }
    }

    HAL_GPIO_WritePin(hw->cs_port, hw->cs_pin, GPIO_PIN_SET);

    return (st == HAL_OK) ? 0 : -1;
}

/** @brief Set the reset pin, true = high. */
static void stm32_set_reset(void *ctx, bool level)
{
    lora_stm32_t *hw = ctx;
    HAL_GPIO_WritePin(hw->reset_port, hw->reset_pin, level ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

__weak void lora_stm32_delay_ms(uint32_t ms)
{
    HAL_Delay(ms);
}

/** @brief Delay in ms via lora_stm32_delay_ms(). */
static void stm32_delay(void *ctx, uint32_t ms)
{
    (void)ctx;
    lora_stm32_delay_ms(ms);
}

/** @brief Time since boot in ms. */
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
