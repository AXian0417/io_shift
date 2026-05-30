# io_shift

A high-performance, lock-free, and non-blocking shift register emulator implemented in standard C. It allows microcontrollers to generate custom sequential logic patterns (such as LED blinking codes or buzzer beep sequences) without hardware-specific shift registers.

---

## Features

* **Lock-Free Thread Safety**: Uses a double-buffered shadow register design to safely exchange configuration states between different execution contexts (e.g., Main Thread and Interrupt Service Routine) without disabling interrupts or utilizing RTOS locks.
* **Hardware Decoupling**: Written entirely in standard C99 without depending on proprietary SDKs or compiler-specific pragmas, making it highly portable across various microcontroller architectures (e.g., ARM Cortex-M, RISC-V, ESP32).
* **Non-Blocking Execution**: Implements a tick-based periodic state machine that performs all calculations and callbacks in $O(1)$ constant time, preventing high CPU load or system stalls.

---

## Configuration

This module does not require static compile-time macros. All properties are configured dynamically at runtime through structure initialization and setting APIs.

---

## API Reference

To use the module, include the header file:
```c
#include "io_shift.h"
```

### Initialization & Lifecycle

#### `bool io_shift_init(io_shift_t* shift, uint8_t bits, io_callback_t io)`
Initializes the instance, binds the user callback, and formats the bit-width configurations.
* **Parameters**:
  * `shift`: Pointer to the `io_shift_t` structure.
  * `bits`: The width of the shift register (1 to 32 bits).
  * `io`: Function pointer to the GPIO controller callback: `void (*io_callback_t)(uint8_t logic)`.
* **Return**: `true` if parameter validation passes and initialization succeeds; otherwise `false`.

### Core Controller

#### `void io_shift_set(io_shift_t* shift, uint32_t value, uint8_t count)`
Sets the shifting pattern and the execution duration scale. This function writes to the shadow registers to ensure lock-free synchronization.
* **Parameters**:
  * `shift`: Pointer to the `io_shift_t` structure.
  * `value`: 32-bit data pattern containing the sequential high/low states.
  * `count`: The repeat multiplier scale. Instead of a simple iteration count, this value acts in tandem with the call frequency of `io_shift` to control the exact duration of the active state.
    * **Duration Control Formula**: The internal state machine runs for $N = (\text{bits} \times \text{count}) + 1$ ticks before shutting down. If `io_shift` is called at a fixed interval of $T_{\text{tick}}$ (e.g., 10 ms), the total active execution time is:
      $$\text{Total Duration} = \left[(\text{bits\_num} \times \text{count}) + 1\right] \times T_{\text{tick}}$$
      This allows you to dynamically scale the operating time of buzzers or LEDs by calculating the required `count` value relative to the tick interval.
    * **Infinite Loop**: Pass `0xFF` to repeat the sequence indefinitely.

#### `void io_shift(io_shift_t* shift)`
Drives the shift register state machine. It is designed to be called periodically from timer interrupts or periodic OS tasks.
* **Details**: At the beginning of each tick, it atomically checks and updates runtime registers from the shadow buffers. If active, it shifts the registers and invokes the user-bound callback with the current bit state. Fully interrupt-safe and reentrant.
* **Parameters**:
  * `shift`: Pointer to the `io_shift_t` structure.

---

## Advanced Application Scenarios

While originally named `io_shift`, this module functions as a **generic, lightweight temporal task scheduler**. Instead of merely toggling physical GPIO pins, the logical states can drive abstract execution sequences, enabling complex behaviors with minimal code overhead.

### 1. Temporal Task Scheduling (Active vs. Idle Duty Cycles)
By mapping the shift pattern to operational windows, it is possible to control when a background task (e.g., intensive data processing or serial bus polling) runs.
* **Pattern `0x03` (`0b00000011`)**: Configures a 25% active duty cycle in an 8-bit window. The system processes data for the first two ticks and idles for the remaining six ticks to reduce power consumption.

### 2. Sensor Sampling and Low-Power Control
In real-time logging, high-energy operations like ADC sampling, analog front-end settling, and flash writing can be staggered.
* **Pattern `0x09` (`0b00001001`)**: Drives the ADC to sample at tick 0 and tick 3, while entering ultra-low-power mode during off-ticks.

### 3. Communication Retry and Keep-Alive Schemes
Network protocols often require periodic diagnostic keeps-alives or staged packet transmission.
* **Pattern `0x11` (`0b00010001`)**: Directs a CAN interface to transmit keep-alive frames strictly at every 4th tick of a diagnostic session window.

---

## Usage Examples

The following examples demonstrate how to utilize this module for both hardware driving and software temporal logic dispatching.

### Example 1: Hardware Indicator (LED Blinking Codes)
Toggles a physical GPIO line based on the shifting bit sequence.

```c
#include "io_shift.h"
#include <stdio.h>

/* Mock GPIO callback to toggle physical pin */
static void on_gpio_toggle(uint8_t logic)
{
    if (logic != 0)
    {
        printf("[GPIO] PIN: HIGH (LED ON)\n");
    }
    else
    {
        printf("[GPIO] PIN: LOW  (LED OFF)\n");
    }
}

void run_gpio_example(void)
{
    io_shift_t led_shifter;
    io_shift_init(&led_shifter, 8, on_gpio_toggle);

    /* Pattern: 0b10101010 (0xAA) -> High/Low alternating blink, repeat twice */
    io_shift_set(&led_shifter, 0xAAU, 2);

    for (int i = 0; i < 18; ++i)
    {
        io_shift(&led_shifter);
    }
}
```

### Example 2: Temporal Task Dispatcher (Periodic ADC & Serial Tx)
Executes a heavy software task (e.g., triggering an ADC conversion and transmitting diagnostics) only at specific tick slots in a 16-bit timing frame, while skipping other slots to optimize CPU cycles.

```c
#include "io_shift.h"
#include <stdio.h>

static void perform_adc_and_tx(void)
{
    printf("--> Executing ADC Conversion and UART Transmission...\n");
}

/* Callback triggered on active tick slots */
static void on_task_schedule(uint8_t logic)
{
    if (logic != 0)
    {
        /* Active slot: Trigger the heavy routine */
        perform_adc_and_tx();
    }
    else
    {
        /* Idle slot: Log inactivity or enter low-power sleep */
        printf("[Scheduler] Idle slot - CPU Sleeping...\n");
    }
}

void run_scheduler_example(void)
{
    io_shift_t task_scheduler;
    
    /* Initialize as a 16-bit timing window */
    io_shift_init(&task_scheduler, 16, on_task_schedule);

    /* 
     * Pattern: 0x8001 -> 0b1000 0000 0000 0001
     * Active only at the 0th tick and the 15th tick of the 16-tick execution frame.
     * Repeats indefinitely (count = 0xFF).
     */
    io_shift_set(&task_scheduler, 0x8001U, 0xFF);

    printf("--- Start Task Scheduler Simulation ---\n");
    for (int tick = 0; tick < 20; ++tick)
    {
        printf("Tick %02d: ", tick);
        io_shift(&task_scheduler);
    }
}

int main(void)
{
    printf("=== RUNNING HARDWARE INDICATOR EXAMPLE ===\n");
    run_gpio_example();
    
    printf("\n=== RUNNING TEMPORAL TASK DISPATCHER EXAMPLE ===\n");
    run_scheduler_example();
    
    return 0;
}
```
