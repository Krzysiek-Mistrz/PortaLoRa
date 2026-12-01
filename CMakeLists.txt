# Komponent ESP-IDF. Projekty STM32 dodają pliki bezpośrednio:
# LoRa/LoRa.c + LoRa/LoRa_waveshare.c + LoRa/LoRa_port_stm32.c
idf_component_register(
    SRCS "LoRa/LoRa.c" "LoRa/LoRa_waveshare.c" "LoRa/LoRa_port_esp32.c"
    INCLUDE_DIRS "LoRa"
    REQUIRES esp_driver_spi
    PRIV_REQUIRES esp_driver_gpio esp_timer freertos)
