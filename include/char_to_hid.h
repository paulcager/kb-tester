#ifndef CHAR_TO_HID_H
#define CHAR_TO_HID_H

#include <stdint.h>

// HID keyboard mapping structure
// mod = modifier byte (0x00 = none, 0x02 = left shift)
// key = HID keycode
typedef struct {
    uint8_t mod;
    uint8_t key;
} hid_mapping_t;

// UK QWERTY keyboard layout mapping table
// Maps ASCII characters to HID keycodes with modifiers
extern const hid_mapping_t ascii_to_hid[164];

#endif // CHAR_TO_HID_H
