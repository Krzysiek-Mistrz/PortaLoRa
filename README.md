# PortaLoRa: hardware-agnostic LoRa (SX1276/77/78/79, e.g., Ra-02) 4 STM32 & ESP32

![Version](https://img.shields.io/github/v/tag/Krzysiek-Mistrz/PortaLoRa) [![CI](https://github.com/Krzysiek-Mistrz/PortaLoRa/actions/workflows/ci.yml/badge.svg)](https://github.com/Krzysiek-Mistrz/PortaLoRa/actions/workflows/ci.yml) ![License](https://img.shields.io/badge/license-Modified%20MIT-blue) ![C11](https://img.shields.io/badge/C-11-informational)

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

## Features

- SX1276/77/78/79 driver: init, blocking send, receive w/ timeout, sleep, channel activity detection
- RSSI and SNR per packet, CRC error counter, time on air calculator
- frame format of the Waveshare USB-TO-LoRa dongle
- platform independent core, hardware comes in through `lora_port_t`

## Architecture

![architecture](docs/img/architecture.png)

Source in [docs/architecture.puml](docs/architecture.puml).

## Supported platforms and requirements

| Platform | Port | Status |
|---|---|---|
| STM32, any family | `LoRa/LoRa_port_stm32.c`, HAL SPI + GPIO | STM32L412 + SX1278 verified on hardware |
| ESP32 | `LoRa/LoRa_port_esp32.c`, ESP-IDF SPI master | builds as an ESP-IDF component, not verified on hardware |
| anything else | your own `lora_port_t` | host tests run the core against a simulated radio |

Requirements: a C11 compiler, an SX127x module on SPI, an antenna. CMake 3.16+ if u use the provided
`CMakeLists.txt`, ESP-IDF 5.x for the ESP32 port, the vendor HAL for the STM32 port.

## Installation

```bash
git submodule add https://github.com/Krzysiek-Mistrz/PortaLoRa.git
```

```cmake
# STM32 or any CMake firmware, -DLORA_PORT=STM32 is the default, NONE = core only
add_subdirectory(PortaLoRa)
target_link_libraries(firmware PRIVATE portalora)
```

ESP-IDF and the manual way r described right below.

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

## Testing

```bash
tests/run.sh                                                    # ASan + UBSan, only a C compiler
cmake -S . -B build -DLORA_PORT=NONE -DLORA_BUILD_TESTS=ON      # same tests through CTest
cmake --build build && ctest --test-dir build --output-on-failure
```

The tests run the core against a simulated SX127x register file: init & register values, send, receive w/ RSSI and SNR,
CRC errors, channel activity detection, timeouts, SPI failures and the Waveshare frames. The radio itself is not part
of the tests, so RF behaviour is verified only on the hardware above.

## Examples

Copy-paste code 4 STM32, ESP32 and the Waveshare dongle is in the sections above. The glue 4 MeshLib
is in [MeshLib/examples/portalora](https://github.com/Krzysiek-Mistrz/MeshLib/tree/main/examples/portalora).

## Radio and regulations

Always connect an antenna before transmitting. The ISM band in the EU spans 433.05–434.79 MHz

## Contributing

Issues & PRs welcome, see [CONTRIBUTING.md](CONTRIBUTING.md).

Built with ❤️ using C | Modified MIT License © Krzychu_Mistrz 2026