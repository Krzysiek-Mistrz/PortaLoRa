/**
* port of the LoRa library 4 STM32 HAL. we just fill in the abstraction 4 defined in lora lib
*/

#ifndef LORA_PORT_STM32_H
#define LORA_PORT_STM32_H

#include "LoRa.h"
#include "main.h" // hal 4m cubemx prj


#ifdef __cplusplus
extern "C" {
#endif

// @brief STM32 HAL SPI + GPIO config for LoRa lib
typedef struct {
    SPI_HandleTypeDef *hspi; // handle 4m  SPI peripheral, e.g. &hspi1
    GPIO_TypeDef      *cs_port; // port of the CS pin, e.g. GPIOA
    uint16_t           cs_pin; // pin number of the CS pin, eg. GPIO_PIN_4
    GPIO_TypeDef      *reset_port; // port of  RESET pin, eg. GPIOA
    uint16_t           reset_pin; // pin number of the RESET pin, eg. GPIO_PIN_5
} lora_stm32_t;

// @brief creates a port for lora_init() & CS and RESET pins must already be configured
lora_port_t lora_stm32_port(lora_stm32_t *hw);

// @brief delay used by port, defaults to HAL_Delay in RTOS env
void lora_stm32_delay_ms(uint32_t ms);

#ifdef __cplusplus
}
#endif


#endif // LORA_PORT_STM32_H
