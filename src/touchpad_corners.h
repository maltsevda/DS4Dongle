//
// Optional DS4 touchpad corner buttons.
//
// When enabled (config: touchpad_corners), a physical touchpad click is
// replaced by one of four extra HID buttons (15-18) depending on where the
// finger was when the click started:
//   bit2 / Button15 = top-left,   bit3 / Button16 = top-right,
//   bit4 / Button17 = bottom-left, bit5 / Button18 = bottom-right.
//
// The bits live in payload[6] bits 2..5, the DS4 vendor/counter field that the
// standard drivers ignore. The HID report descriptor is switched to declare
// those bits as Button usages when the option is on (see usb_descriptors.cpp).
//

#ifndef DS4_BRIDGE_TOUCHPAD_CORNERS_H
#define DS4_BRIDGE_TOUCHPAD_CORNERS_H

#include <cstdint>

// Apply corner-button substitution to a DS4 USB report payload (63 bytes,
// report ID already stripped). Safe to call for every BT input report; does
// nothing when the option is disabled.
void touchpad_corners_apply(uint8_t *payload, uint16_t len);

#endif // DS4_BRIDGE_TOUCHPAD_CORNERS_H
