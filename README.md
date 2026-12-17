# STM32 UART Parsing
The goal of this repo is to explores various ways of parsing UART data on a STM32 Nucleo Board.

The 3 most common ways are
- Blocking
- Interrupt
- DMA based

- [STM32 UART Parsing](#stm32-uart-parsing)
  - [Method](#method)
  - [Results](#results)
    - [Blocking](#blocking)
    - [Interrupt](#interrupt)
    - [Arduino Like Implementation](#arduino-like-implementation)
    - [DMA Implementation](#dma-implementation)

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
The various methods are on different branches. Note that documentation is only updated on this branch (`main`) but the implementation of blocking/interrupt / DMA are on separate branches. 

### Blocking
- All tests fail with slow task enabled, but pass with the slow task disabled. So if a task takes too long of the CPU, the main loop is unable to service the UART buffer

### Interrupt
- All tests pass, even with the slow task enabled, but its not one shot - i.e replying takes a while as it takes time for long UART messages to be send - this is also observed by the LED blinking frequency decreasing as CPU is needed to send UART bytes
- Interesting learning point is that you can continuiously configure the number of bytes until the callback is generated which saves alot of CPU time(?). 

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

### Arduino Like Implementation
In the Arduino implementation, the interrupt implementation is fixed - we always add a single character to a circular buffer.

The problem is that if the rx buffer is not large enough, the main loop can't service it fast enough leading to buffer overflow.This can be observed by the results of the uart test, note rx buffer size is 64.

```
PASS spec example                 len=  10  first=    5.88 ms  last=    5.88 ms
PASS random 0B                    len=   0  first=     nan ms  last=     nan ms
PASS random 1B                    len=   1  first=    1.93 ms  last=    1.93 ms
PASS random 15B                   len=  15  first=    8.27 ms  last=    8.27 ms
PASS random 16B                   len=  16  first=    9.01 ms  last=    9.01 ms
FAIL random 255B                  len= 255  first=     nan ms  last=     nan ms
     expected 255 B, got 0 B, extra 0 B
FAIL random 256B                  len= 256  first=     nan ms  last=     nan ms
     expected 256 B, got 0 B, extra 0 B
FAIL random 1024B                 len=1024  first=   53.19 ms  last=   53.19 ms
     expected 1024 B, got 255 B, extra 0 B
     got:      b'S0~q\\C*N9>qwv:(A1a60T;w<zGbC%WKXF`kX],H~7ZLpL9OBA2S7Y0H(mJp['
     expected: b'*7XUb<<hvEnCKbd6vT:`i}r*LERG@Z</Zl{i#g<mF`G3__MY9$$cJN[%pq4q'
FAIL random 4094B                 len=4094  first=     nan ms  last=     nan ms
     expected 4094 B, got 0 B, extra 0 B
FAIL random 4095B                 len=4095  first=     nan ms  last=     nan ms
     expected 4095 B, got 0 B, extra 0 B
FAIL embedded header/commas       len=  16  first=     nan ms  last=     nan ms
     expected 16 B, got 0 B, extra 0 B
FAIL all byte values              len= 256  first=     nan ms  last=     nan ms
     expected 256 B, got 0 B, extra 0 B
```

Intersting lesson here, that we definitely need to ensure there is no long running task that could fill up the buffer.


### DMA Implementation
Normal, with idle interrupt, works but not much improvement over interrupts. This makes sense since the only bandwith being saved is interrupts from SOF/EOF/length etc. Its possibly not very fair since im using idle interrupt, which is a different method from the original parsing.

```
PASS spec example                 len=  10  first=    2.47 ms  last=    2.47 ms
PASS random 0B                    len=   0  first=     nan ms  last=     nan ms
PASS random 1B                    len=   1  first=    0.84 ms  last=    0.84 ms
PASS random 15B                   len=  15  first=    3.32 ms  last=    3.32 ms
PASS random 16B                   len=  16  first=    3.65 ms  last=    3.65 ms
PASS random 255B                  len= 255  first=   45.05 ms  last=   45.05 ms
PASS random 256B                  len= 256  first=   45.16 ms  last=   45.16 ms
PASS random 1024B                 len=1024  first=   49.62 ms  last=   89.89 ms  [echo gap 40.3 ms: not one shot]
PASS random 4094B                 len=4094  first=   59.40 ms  last=  355.10 ms  [echo gap 62.8 ms: not one shot]
PASS random 4095B                 len=4095  first=   62.40 ms  last=  356.21 ms  [echo gap 63.9 ms: not one shot]
```

However, `HAL_UART_Transmit_DMA` is actually quite insane - like the LED did not stop blinking at all. 


## Conclusions
Frankly, Interrupt and DMA based don't seem to be very different, but from what I've read online
- Interrupt: An interrupt is generated for every byte. This is needed to clear the RX data register
- DMA: there's no CPU involvement, any byte received goes directly to memory. 

So DMA would be more useful if I have tasks to complete as I dont need to spend any CPU time on receiving data, only on parsing. I don't have a very clean way to receive DMA data currently (without using idle event), perhaps a ping-pong buffer, where on the half-complete / complete callback, process the stream of data in the state machine and save the state, *while* DMA is happening? Quite complex. I guess that is the drawback of using DMA, its abit more complex, because its kinda running in parallel so you need to handle that case.