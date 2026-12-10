// STM32 HAL port of the LoRa lib, fills lora_port_t

#ifndef LORA_PORT_STM32_H
#define LORA_PORT_STM32_H

#include "LoRa.h"
#include "main.h" // hal 4m cubemx prj


#ifdef __cplusplus
extern "C" {
#endif

/** @brief STM32 HAL SPI + GPIO config 4 the LoRa lib. */
typedef struct {
    SPI_HandleTypeDef *hspi; // handle 4m  SPI peripheral, e.g. &hspi1
    GPIO_TypeDef      *cs_port; // e.g. GPIOA
    uint16_t           cs_pin; // e.g. GPIO_PIN_4
    GPIO_TypeDef      *reset_port;
    uint16_t           reset_pin;
} lora_stm32_t;

/**
 * @brief Create the port 4 lora_init(), CS & RESET pins must already be configured.
 * @param hw SPI handle & pins, must outlive the port
 * @return port
 */
lora_port_t lora_stm32_port(lora_stm32_t *hw);

/**
 * @brief Delay used by the port, weak (HAL_Delay), override it in RTOS env.
 * @param ms delay in ms
 */
void lora_stm32_delay_ms(uint32_t ms);

#ifdef __cplusplus
}
#endif


#endif // LORA_PORT_STM32_H
