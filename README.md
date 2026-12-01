# PortaLoRa: hardware-agnostic LoRa (SX1276/77/78/79, e.g., Ra-02) 4 STM32 & ESP32

Shared C core with hardware-specific ports. Adapted from the
[SMotlaq/LoRa](https://github.com/SMotlaq/LoRa) library (MIT, Salman Ami Motlaq).
**The API is not backward compatible** with older versions.

| File | Function |
|---|---|
| `LoRa/LoRa.{h,c}` | Radio driver, MCU-independent |
| `LoRa/LoRa_port_stm32.{h,c}` | STM32 HAL |
| `LoRa/LoRa_port_esp32.{h,c}` | ESP-IDF |
| `LoRa/LoRa_waveshare.{h,c}` | Frame format for the Waveshare USB-TO-LoRa dongle |

Test status: STM32L412 + SX1278 verified on hardware using the
USB-TO-LoRa-LF dongle w/ bidirectional communication

## Adding 2 project

**STM32 (CMake with CubeMX):** Add `LoRa.c`, `LoRa_waveshare.c`,
`LoRa_port_stm32.c` to your project and include the `PortaLoRa/LoRa` directory
(see `stm32_node/CMakeLists.txt`). SPI settings: Mode 0, 8-bit, MSB first,
**max 10 MHz**, software-controlled NSS; NSS and RESET pins configured as GPIO outputs. **ESP32 (ESP-IDF):** in the project's `CMakeLists.txt`, before `include(...)`:

```cmake
list(APPEND EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../PortaLoRa")
```

Must be `list(APPEND ...)`; a simple `set` breaks the build in PlatformIO.

## API

```c
lora_status_t lora_init(lora_t *, const lora_port_t *, const lora_config_t *cfg /* NULL = default */);
lora_status_t lora_send(lora_t *, const void *data, size_t len); // 1..255, blocking
lora_status_t lora_receive(lora_t *, lora_packet_t *, uint32_t timeout_ms); // 0 = don't wait
lora_status_t lora_channel_busy(lora_t *, bool *busy); // listen-before-talk
lora_status_t lora_start_receive(lora_t *);
lora_status_t lora_sleep(lora_t *);
uint32_t lora_time_on_air_ms(const lora_config_t *, size_t len);
```

`lora_packet_t` contains `data`, `len`, `rssi_dbm`, `snr_db`.

### Creation of a radio station

```c
// STM32
static lora_stm32_t hw = { &hspi1, GPIOA, GPIO_PIN_4 /*NSS*/, GPIOA, GPIO_PIN_5 /*RST*/ };
lora_port_t port = lora_stm32_port(&hw);

// ESP32
static lora_esp32_t hw = { .host = SPI2_HOST, .sck_pin = 12, .miso_pin = 13,
.mosi_pin = 11, .nss_pin = 10, .reset_pin = 9 };
lora_port_t port;
ESP_ERROR_CHECK(lora_esp32_open(&hw, &port));
```

### The rest is identical for both

```c
static lora_t radio;
static lora_packet_t pkt; // ~260 B; better not to allocate on the stack

if (lora_init(&radio, &port, NULL) != LORA_OK) { /* check connections */ }

for (;;) {
if (lora_receive(&radio, &pkt, 20) == LORA_OK) {
// pkt.data, pkt.len, pkt.rssi_dbm, pkt.snr_db
}
lora_send(&radio, "hej", 3); // after transmission, the radio returns to listening mode
}
```

When using an RTOS on STM32, override the delay function so that waiting does not block the CPU:

```c
void lora_stm32_delay_ms(uint32_t ms) { osDelay(ms); }
```

## Communicating with a Waveshare dongle (computer)

The dongle features an SX1262 chip and its own firmware. In stream mode, it only recognizes frames with the header `00 00 00 11`:

```c
lora_waveshare_send(&radio, msg, len); // max. 240 B

const uint8_t *data; size_t n;
if (lora_waveshare_parse(&pkt, &data, &n)) { /* received from the dongle */ }
```

The header is 4 the following settings: SF7, BW125, CR4/5, channel 23,
NETID 0, ADDR 0, no key, firmware Ver1.2. If you change the dongle's settings,
verify these parameters again.

**Default library configuration**: 433 MHz, SF7, BW125, CR4/5, sync `0x12`,
preamble 8, CRC enabled, 10 dBm.

## Important considerations for building a mesh network

- **Half-duplex:** You cannot listen while transmitting. Simultaneous transmission results in a
lost packet. Recommended: use `lora_channel_busy()` followed by a random backoff before calling `lora_send()`.
- **No ACK, retransmission, or addressing:** These are handled at a higher layer.
- **Single RX buffer:** Receive frequently, and always check for incoming data before transmitting.
- `lora_channel_busy()` and `lora_send()` will interrupt any ongoing reception.
- **Not thread-safe:** Use one task per radio instance, or implement a mutex.
- Reception is handled via SPI polling; the DIO0 pin is not required. On an ESP32
with a 100 Hz system tick, the wait granularity is 10 ms.
- Raw frames beginning with three zeros will be interpreted as Waveshare-format frames.
- Nodes can communicate with each other using raw `lora_send()` calls; the Waveshare format
is only required for the final hop to the computer.

## Radio and regulations

Always connect an antenna before transmitting. The ISM band in the EU spans 433.05–434.79 MHz

Built with ❤️ using C | CC License © Krzychu_Mistrz 2026