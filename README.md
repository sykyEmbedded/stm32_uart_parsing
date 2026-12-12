# STM32 UART Parser

Explores various ways of parsing UART data.

The 3 most common ways are
- Blocking
- Interrupt
- DMA based

## Method
CPU sends a message in the form of
- Header: `$%`
- Payload Length in hex - maximum payload length = `FFF` bytes (4095)
- Comma
- Payload

For example: - `$%A,abcdefg89q`

The MCU should echo the payload back correctly: `abcdefg89q` in one shot, onyl after the full payload is received.


In the meantime, we should add another task running as well, and see how efficient the task is. Perhaps a high frequency blinking LED and see if the LED continues to blink or not
