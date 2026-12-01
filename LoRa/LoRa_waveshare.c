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

    // sendingh data over 2 waveshare dongle requires a special header, so we prepend it to the data & send the whole frame
    return lora_send(lora, frame, LORA_WAVESHARE_HEADER_LEN + len);
}

bool lora_waveshare_parse(const lora_packet_t *packet, const uint8_t **data, size_t *len)
{
    // if we got packet not 4 the dongle, or if its simply fucked up then we return false
    if (packet == NULL || data == NULL || len == NULL
        || packet->len <= LORA_WAVESHARE_HEADER_LEN
        || packet->data[0] != 0 || packet->data[1] != 0 || packet->data[2] != 0) {
        return false;
    }

    // if we got a valid dongle frame, we set the data pointer to point 2 the data in the packet & set the length accordingly
    *data = &packet->data[LORA_WAVESHARE_HEADER_LEN]; // we get packet->data first then we get addres of the data & assign it 2 data pointer, so we can access the data in the packet without copying it
    *len = packet->len - LORA_WAVESHARE_HEADER_LEN;

    return true;
}
