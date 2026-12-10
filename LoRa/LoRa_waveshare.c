#include "LoRa_waveshare.h"
#include <string.h>


lora_status_t lora_waveshare_send(lora_t *lora, const void *data, size_t len)
{
    uint8_t frame[LORA_WAVESHARE_HEADER_LEN + LORA_WAVESHARE_MAX_PAYLOAD];

    if (data == NULL || len == 0 || len > LORA_WAVESHARE_MAX_PAYLOAD) {
        return LORA_ERR_ARG;
    }

    frame[0] = 0;
    frame[1] = 0;
    frame[2] = 0;
    frame[3] = 0x11;
    memcpy(&frame[LORA_WAVESHARE_HEADER_LEN], data, len);

    // dongle needs the header in front of the data
    return lora_send(lora, frame, LORA_WAVESHARE_HEADER_LEN + len);
}

bool lora_waveshare_parse(const lora_packet_t *packet, const uint8_t **data, size_t *len)
{
    // not a dongle frame or too short
    if (packet == NULL || data == NULL || len == NULL
        || packet->len <= LORA_WAVESHARE_HEADER_LEN
        || packet->data[0] != 0 || packet->data[1] != 0 || packet->data[2] != 0) {
        return false;
    }

    // no copy, point into the packet
    *data = &packet->data[LORA_WAVESHARE_HEADER_LEN];
    *len = packet->len - LORA_WAVESHARE_HEADER_LEN;

    return true;
}
