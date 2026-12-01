/**
* Frame format for the Waveshare USB-TO-LoRa dongle in stream mode. 
* Over the air: 00 00 00 11 <data>. This format is defined for ADDR=0, NETID=0,
* and no encryption key; the header may differ with other dongle settings. 
* The fourth byte is always 0x11, regardless of the data length. 
* This is only required for communicating with the dongle. Nodes can use
* raw lora_send() / lora_receive() for peer-to-peer communication. 
*/

#ifndef LORA_WAVESHARE_H
#define LORA_WAVESHARE_H

#include "LoRa.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LORA_WAVESHARE_HEADER_LEN  4
#define LORA_WAVESHARE_MAX_PAYLOAD 240


// sends data in such a way that the dongle outputs it to the serial port
lora_status_t lora_waveshare_send(lora_t *lora, const void *data, size_t len);

// wxtracts data from a received dongle frame, returns false if it is not the expected type of frame
// & data points into packet
bool lora_waveshare_parse(const lora_packet_t *packet, const uint8_t **data, size_t *len);

#ifdef __cplusplus
}
#endif


#endif // LORA_WAVESHARE_H
