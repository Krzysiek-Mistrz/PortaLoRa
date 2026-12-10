// frame format 4 the Waveshare USB-TO-LoRa dongle (stream mode): 00 00 00 11 <data>
// valid 4 ADDR=0, NETID=0 & no key, other dongle settings change the header
// 4th byte is always 0x11 regardless of the length
// needed only 2 talk w/ the dongle, nodes can use raw lora_send() / lora_receive()

#ifndef LORA_WAVESHARE_H
#define LORA_WAVESHARE_H

#include "LoRa.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LORA_WAVESHARE_HEADER_LEN  4
#define LORA_WAVESHARE_MAX_PAYLOAD 240


/**
 * @brief Send data so that the dongle prints it on its serial port.
 * @param lora radio state
 * @param data payload
 * @param len  1..LORA_WAVESHARE_MAX_PAYLOAD
 * @return status of lora_send(), LORA_ERR_ARG on bad args
 */
lora_status_t lora_waveshare_send(lora_t *lora, const void *data, size_t len);

/**
 * @brief Extract data from a received dongle frame.
 * @param packet received packet
 * @param data   out: points into packet
 * @param len    out: data length
 * @return false if its not a dongle frame
 */
bool lora_waveshare_parse(const lora_packet_t *packet, const uint8_t **data, size_t *len);

#ifdef __cplusplus
}
#endif


#endif // LORA_WAVESHARE_H
