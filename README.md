# STM32 UART Parsing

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

Baud Rate = 115200, which is around 87us between bytes (8N1 -> 10 / 115200). So the mcu needs to read each UART byte from the buffer at that frequency.

There is a slow task here: `for(volatile int i = 0; i < 5000; i++); `

## Results
The various methods are on different branches. Note that documentation is only updated on this branch (`main`) but the implementation of blocking/interrupt / DMA (WIP) are on separate branches. 

### Blocking
- All tests fail with slow task enabled, but pass with the slow task disabled. So if a task takes too long of the CPU, the main loop is unable to service the UART buffer

### Interrupt
- All tests pass, even with the slow task enabled, but its not one shot - i.e replying takes a while as it takes time for long UART messages to be send - this is also observed by the LED blinking frequency decreasing as CPU is needed to send UART bytes
- Interesting learning point is that you can continuiously configure the number of bytes until an interrupt is generated which saves alot of CPU time. 

```
PASS spec example                 len=  10  first=    2.46 ms  last=    2.46 ms
PASS random 0B                    len=   0  first=     nan ms  last=     nan ms
PASS random 1B                    len=   1  first=    0.83 ms  last=    0.83 ms
PASS random 15B                   len=  15  first=    3.03 ms  last=    3.03 ms
PASS random 16B                   len=  16  first=    3.49 ms  last=    3.49 ms
PASS random 255B                  len= 255  first=   44.91 ms  last=   44.91 ms
PASS random 256B                  len= 256  first=   45.10 ms  last=   45.10 ms
PASS random 1024B                 len=1024  first=   63.98 ms  last=   89.56 ms  [echo gap 25.6 ms: not one shot]
PASS random 4094B                 len=4094  first=   59.31 ms  last=  355.80 ms  [echo gap 64.7 ms: not one shot]
PASS random 4095B                 len=4095  first=   50.54 ms  last=  355.51 ms  [echo gap 65.6 ms: not one shot]
```
