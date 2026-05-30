#ifndef _io_shift_h_
#define _io_shift_h_

#include <stdint.h>
#include <stdbool.h>

typedef void (*io_callback_t)(uint8_t logic);

typedef struct io_shift
{
    uint32_t value;
    uint32_t bit;
    uint32_t mask;
    uint32_t shadow_value;
    io_callback_t io;
    uint16_t count;
    uint16_t shadow_count;
    uint8_t bits_num;
    volatile bool update;
    uint8_t reserved[2];
} io_shift_t;

bool io_shift_init(io_shift_t* shift, uint8_t bits, io_callback_t io);
void io_shift_set(io_shift_t* shift, uint32_t value, uint8_t count);
void io_shift(io_shift_t* shift);

#endif

