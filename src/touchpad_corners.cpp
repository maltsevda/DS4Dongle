//
// Optional DS4 touchpad corner buttons. See touchpad_corners.h.
//

#include "touchpad_corners.h"

#include "config.h"

namespace {

constexpr uint8_t CLICK_BIT = 0x02;      // payload[6], DS4 ButtonPad
constexpr uint8_t CORNER_MASK = 0x3C;    // payload[6] bits 2..5 = Buttons 15..18

constexpr uint16_t TOUCHPAD_WIDTH = 1920;
constexpr uint16_t TOUCHPAD_HEIGHT = 942;

// DS4 report layout (USB 0x01 payload, same as BT 0x11 after its 4-byte header):
//   payload[32]     num_touch_reports
//   payload[33+i*9] touch report i: timestamp, then two 4-byte points
constexpr uint8_t TOUCH_COUNT_OFFSET = 32;
constexpr uint8_t TOUCH_REPORTS_OFFSET = 33;
constexpr uint8_t TOUCH_REPORT_SIZE = 9;
constexpr uint8_t TOUCH_REPORTS_MAX = 3; // the USB report only carries three

bool     prev_click         = false;
uint8_t  latched_corner     = 0;
bool     have_last_position = false;
uint16_t last_x             = 0;
uint16_t last_y             = 0;

// First active touch point in the report. The DS4 sends two points per touch
// report; prefer the first active one across all reports.
bool first_active_touch(const uint8_t *payload, uint16_t len, uint16_t &x, uint16_t &y) {
    if (len <= TOUCH_COUNT_OFFSET) return false;

    uint8_t reports = payload[TOUCH_COUNT_OFFSET];
    if (reports > TOUCH_REPORTS_MAX) reports = TOUCH_REPORTS_MAX;

    for (uint8_t i = 0; i < reports; i++) {
        const uint16_t report_off = TOUCH_REPORTS_OFFSET + i * TOUCH_REPORT_SIZE;
        if (report_off + TOUCH_REPORT_SIZE > len) break;
        for (uint8_t point = 0; point < 2; point++) {
            const uint16_t off = report_off + 1 + point * 4;
            if (off + 4 > len) break;
            const uint8_t *p = payload + off;
            if (p[0] & 0x80) continue; // contact bit7 = not touching
            x = p[1] | ((p[2] & 0x0F) << 8);
            y = (p[2] >> 4) | (p[3] << 4);
            return true;
        }
    }
    return false;
}

uint8_t corner_bits(uint16_t x, uint16_t y) {
    const bool left = x < TOUCHPAD_WIDTH / 2;
    const bool top = y < TOUCHPAD_HEIGHT / 2;
    if (top) return left ? 0x04 : 0x08; // Button 15 / 16
    return left ? 0x10 : 0x20;          // Button 17 / 18
}

}  // namespace

void touchpad_corners_apply(uint8_t *payload, uint16_t len) {
    if (!get_config().touchpad_corners) {
        // Keep the untouched report (including the DS4 counter) while disabled.
        prev_click = false;
        latched_corner = 0;
        return;
    }
    if (len < 8) return;

    const bool click = (payload[6] & CLICK_BIT) != 0;

    if (click && !prev_click) {
        uint16_t x = 0, y = 0;
        if (first_active_touch(payload, len, x, y)) {
            last_x = x;
            last_y = y;
            have_last_position = true;
        }
        // A click without a fresh coordinate falls back to the last known
        // finger position; with no position at all we keep the normal
        // touchpad click below instead of dropping the press.
        latched_corner = have_last_position ? corner_bits(last_x, last_y) : 0;
    } else if (!click) {
        latched_corner = 0;
    }

    payload[6] &= ~CORNER_MASK;

    if (click && latched_corner) {
        // Replace the standard touchpad click with the corner button.
        payload[6] = (payload[6] & ~CLICK_BIT) | latched_corner;
    }

    prev_click = click;
}
