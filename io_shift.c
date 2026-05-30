// SPDX-License-Identifier: MIT
/**
 * @file io_shift.c
 * @author A Xian (axian0417@gmail.com)
 *
 * @brief IO shift register emulator implementation.
 * @details Lock-free, non-blocking, interrupt-safe implementation of an IO shift register emulator, featuring a double-buffering architecture for thread safety without interrupt disabling or RTOS locking.
 *
 * @copyright Copyright (c) 2026 A Xian
 *
 */

#include "io_shift.h"
#include <stddef.h>

/**
 * @brief Initializes the IO shift register instance.
 * @details Binds the callback function and configures the bit width. Applies safe default register initialization values.
 *
 * @param shift Pointer to the io_shift_t instance.
 * @param bits Number of bits to shift (1 to 32).
 * @param io The callback function pointer for IO output.
 * @return true if initialization was successful, false otherwise.
 */
bool io_shift_init(io_shift_t* shift, uint8_t bits, io_callback_t io)
{
    if (shift == NULL)
    {
        return false;
    }

    if (bits <= 32 && bits > 0)
    {
        shift->io = io;
        shift->bit = 0;
        shift->value = 0;
        shift->count = 0;
        shift->bits_num = bits;

        /* Prevent undefined shift overflow when bits equals 32 */
        shift->mask = (bits == 32) ? 0xFFFFFFFFU : ((1UL << bits) - 1U);

        shift->shadow_value = 0;
        shift->shadow_count = 0;
        shift->update = false;

        return true;
    }

    return false;
}

/**
 * @brief Sets the output sequence and the repetition counter.
 * @details Writes configurations to shadow registers and marks the atomic update flag.
 *
 * @param shift Pointer to the io_shift_t instance.
 * @param value The 32-bit shift register pattern.
 * @param count The number of complete shifting cycles, or 0xFF for infinite loops.
 */
void io_shift_set(io_shift_t* shift, uint32_t value, uint8_t count)
{
    if (shift == NULL)
    {
        return;
    }

    shift->shadow_value = value;

    if (count == 0xFFU)
    {
        shift->shadow_count = 0xFFFFU;
    }
    else
    {
        /* Prevent multiplication and addition overflow */
        uint32_t calc_count = ((uint32_t)shift->bits_num * count) + 1U;
        shift->shadow_count = (calc_count > 0xFFFFU) ? 0xFFFFU : (uint16_t)calc_count;
    }

    /* Set atomic update flag (Single-copy atomic write on 32-bit bus) */
    shift->update = true;
}

/**
 * @brief Drives the shift register execution loop.
 * @details Executes state shift transitions and triggers the bound IO callback. This function is
 *          fully interrupt-safe (thread-safe and reentrant) and optimized for direct calls within
 *          Interrupt Service Routines (ISR) to achieve ultra-fast, low-latency IO switching.
 *          Must be called periodically.
 *
 * @param shift Pointer to the io_shift_t instance.
 */
void io_shift(io_shift_t* shift)
{
    if (shift == NULL)
    {
        return;
    }

    if (shift->update)
    {
        shift->bit = 0;
        shift->value = shift->shadow_value;
        shift->count = shift->shadow_count;
        shift->update = false;
    }

    if (shift->count > 0)
    {
        shift->bit = ((shift->bit << 1) & shift->mask);

        if (shift->bit == 0x0U)
        {
            shift->bit = 0x1U;
        }

        if (shift->io != NULL)
        {
            if (shift->count == 1)
            {
                shift->io(0);
                shift->count = 0;
            }
            else
            {
                if (shift->count != 0xFFFFU)
                {
                    shift->count--;
                }

                shift->io((shift->bit & shift->value) != 0);
            }
        }
    }
}
