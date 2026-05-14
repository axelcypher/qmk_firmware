#include QMK_KEYBOARD_H
#include "via.h"

/* ---------- Basic Keymap config ---------- */
// pre-defined Layers
#define _BL 0
#define _FL 1

const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
    [_BL] = LAYOUT(
        QK_GESC, KC_F1,   KC_F2,   KC_F3,   KC_F4,   KC_F5,   KC_F6,   KC_F7,   KC_F8,   KC_F9,   KC_F10,  KC_F11,  KC_F12,  KC_PSCR, KC_DEL,  KC_INS,  KC_PGUP, KC_PGDN,
        KC_GRV,  KC_1,    KC_2,    KC_3,    KC_4,    KC_5,    KC_6,    KC_7,    KC_8,    KC_9,    KC_0,    KC_MINS, KC_EQL,  KC_BSPC, KC_NUM,  KC_PSLS, KC_PAST, KC_PMNS,
        KC_TAB,  KC_Q,    KC_W,    KC_E,    KC_R,    KC_T,    KC_Y,    KC_U,    KC_I,    KC_O,    KC_P,    KC_LBRC, KC_RBRC, KC_ENT,  KC_P7,   KC_P8,   KC_P9,   KC_PPLS,
        KC_CAPS, KC_A,    KC_S,    KC_D,    KC_F,    KC_G,    KC_H,    KC_J,    KC_K,    KC_L,    KC_SCLN, KC_QUOT, KC_NUHS,          KC_P4,   KC_P5,   KC_P6,
        KC_LSFT, KC_NUBS, KC_Z,    KC_X,    KC_C,    KC_V,    KC_B,    KC_N,    KC_M,    KC_COMM, KC_DOT,  KC_SLSH, KC_RSFT, KC_UP,   KC_P1,   KC_P2,   KC_P3,   KC_PENT,
        KC_LCTL, KC_LGUI, KC_LALT,                            KC_SPC,                              KC_RALT, MO(_FL), KC_RCTL, KC_LEFT, KC_DOWN, KC_RGHT, KC_P0,   KC_PDOT
    ),

    [_FL] = LAYOUT(
        QK_BOOT, KC_MYCM, KC_WHOM, KC_CALC, KC_MSEL, KC_MPRV, KC_MRWD, KC_MPLY, KC_MSTP, KC_MUTE, KC_VOLU, KC_VOLD, _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______,          _______, _______, _______,
        _______, _______, RM_SATU, RM_SATD, RM_SPDD, RM_SPDU, _______, _______, _______, _______, _______, _______, _______, RM_VALU, _______, _______, _______, _______,
        _______, UC_WIN,  _______,                            _______,                              _______, _______, _______, RM_PREV, RM_VALD, RM_NEXT, _______, _______
    )
};


/* ---------- Custom RGB Matrix effects ----------  
   RGB Modes: 
        SignalRGB
        SignalRGB Press Halo 
        Wave
        Wave Press Halo 
*/

enum {
    VIA_RGBFX_CHANNEL = 0,
};

enum {
    VIA_PRESS_HALO_R = 1,
    VIA_PRESS_HALO_G,
    VIA_PRESS_HALO_B,
    VIA_PRESS_HALO_FADE,
    VIA_PRESS_HALO_RADIUS,
    VIA_WAVE_C1_R,
    VIA_WAVE_C1_G,
    VIA_WAVE_C1_B,
    VIA_WAVE_C2_R,
    VIA_WAVE_C2_G,
    VIA_WAVE_C2_B,
    VIA_WAVE_C3_R,
    VIA_WAVE_C3_G,
    VIA_WAVE_C3_B,
    VIA_WAVE_SPEED,
    VIA_WAVE_DIRECTION
};

enum {
    WAVE_DIR_H_RIGHT = 0,
    WAVE_DIR_H_LEFT,
    WAVE_DIR_V_DOWN,
    WAVE_DIR_V_UP,
    WAVE_DIR_DIAG_UL,
    WAVE_DIR_DIAG_DL,
    WAVE_DIR_DIAG_UR,
    WAVE_DIR_DIAG_DR
};

/* Shared press-halo settings (used by SIGNALRGB_PRESS_HALO and WAVE_PRESS_HALO) */
uint8_t g_press_halo_r      = 255;
uint8_t g_press_halo_g      = 255;
uint8_t g_press_halo_b      = 255;
uint8_t g_press_halo_fade   = 18; /* 1..40 */
uint8_t g_press_halo_radius = 2;  /* 0..8 */

/* Wave-only settings (used by WAVE and WAVE_PRESS_HALO) */
uint8_t g_wave_c1_r = 0,   g_wave_c1_g = 170, g_wave_c1_b = 255;
uint8_t g_wave_c2_r = 0,   g_wave_c2_g = 255, g_wave_c2_b = 140;
uint8_t g_wave_c3_r = 180, g_wave_c3_g = 80,  g_wave_c3_b = 255;
uint8_t g_wave_speed     = 96; /* 1..255 */
uint8_t g_wave_direction = WAVE_DIR_H_RIGHT; /* 0..7 */

#define PRESS_HALO_EVENT_SLOTS 12
uint8_t  g_press_halo_event_led[PRESS_HALO_EVENT_SLOTS] = { NO_LED };
uint16_t g_press_halo_event_t0[PRESS_HALO_EVENT_SLOTS]  = { 0 };
uint8_t  g_press_halo_event_head                         = 0;

static uint8_t clamp_u8(uint8_t v, uint8_t lo, uint8_t hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static uint8_t lerp_u8(uint8_t a, uint8_t b, uint8_t t) {
    return (uint8_t)(((uint16_t)a * (255 - t) + (uint16_t)b * t) / 255);
}

static uint8_t sat_add_u8(uint8_t a, uint8_t b) {
    uint16_t s = (uint16_t)a + (uint16_t)b;
    return s > 255 ? 255 : (uint8_t)s;
}

static void push_press_halo_event(uint8_t led) {
    g_press_halo_event_led[g_press_halo_event_head] = led;
    g_press_halo_event_t0[g_press_halo_event_head]  = timer_read();
    g_press_halo_event_head = (g_press_halo_event_head + 1) % PRESS_HALO_EVENT_SLOTS;
}

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    (void)keycode;
    if (record->event.pressed) {
        uint8_t row = record->event.key.row;
        uint8_t col = record->event.key.col;
        uint8_t led = g_led_config.matrix_co[row][col];
        if (led != NO_LED) {
            push_press_halo_event(led);
        }
    }
    return true;
}

/* ---- Helpers for rgb_matrix_kb.inc ---- */

static int16_t wave_axis_for_led(uint8_t led) {
    int16_t x = g_led_config.point[led].x;
    int16_t y = g_led_config.point[led].y;

    switch (g_wave_direction) {
        case WAVE_DIR_H_RIGHT: return  x;
        case WAVE_DIR_H_LEFT:  return -x;
        case WAVE_DIR_V_DOWN:  return  y;
        case WAVE_DIR_V_UP:    return -y;
        case WAVE_DIR_DIAG_UL: return -x - y;
        case WAVE_DIR_DIAG_DL: return -x + y;
        case WAVE_DIR_DIAG_UR: return  x - y;
        case WAVE_DIR_DIAG_DR: return  x + y;
        default:               return  x;
    }
}

static void wave_color_from_phase(uint8_t phase, uint8_t *r, uint8_t *g, uint8_t *b) {
    if (phase < 85) {
        uint8_t t = phase * 3;
        *r = lerp_u8(g_wave_c1_r, g_wave_c2_r, t);
        *g = lerp_u8(g_wave_c1_g, g_wave_c2_g, t);
        *b = lerp_u8(g_wave_c1_b, g_wave_c2_b, t);
    } else if (phase < 170) {
        uint8_t t = (uint8_t)((phase - 85) * 3);
        *r = lerp_u8(g_wave_c2_r, g_wave_c3_r, t);
        *g = lerp_u8(g_wave_c2_g, g_wave_c3_g, t);
        *b = lerp_u8(g_wave_c2_b, g_wave_c3_b, t);
    } else {
        uint8_t t = (uint8_t)((phase - 170) * 3);
        *r = lerp_u8(g_wave_c3_r, g_wave_c1_r, t);
        *g = lerp_u8(g_wave_c3_g, g_wave_c1_g, t);
        *b = lerp_u8(g_wave_c3_b, g_wave_c1_b, t);
    }
}

/* Call from WAVE / WAVE_PRESS_HALO custom effects */
void get_wave_base_rgb_for_led(uint8_t led, uint8_t *r, uint8_t *g, uint8_t *b) {
    uint8_t  speed = clamp_u8(g_wave_speed, 1, 255);
    uint32_t t     = timer_read32();
    int16_t  axis  = wave_axis_for_led(led);

    uint16_t time_term = (uint16_t)((t * speed) / 128);
    uint8_t  phase     = (uint8_t)(time_term + (axis * 4));

    wave_color_from_phase(phase, r, g, b);
}

/* Shared halo overlay: call from WAVE_PRESS_HALO and SignalRGB hook */
void apply_press_halo_overlay_rgb(uint8_t led, uint8_t *r, uint8_t *g, uint8_t *b) {
    uint16_t fade_ms = (uint16_t)clamp_u8(g_press_halo_fade, 1, 40) * 35;
    uint16_t r_px    = (uint16_t)clamp_u8(g_press_halo_radius, 0, 8) * 12;
    uint32_t r2      = (uint32_t)r_px * r_px;
    uint8_t amp_max  = 0;

    for (uint8_t s = 0; s < PRESS_HALO_EVENT_SLOTS; s++) {
        uint8_t src = g_press_halo_event_led[s];
        if (src == NO_LED) continue;

        uint16_t age = timer_elapsed(g_press_halo_event_t0[s]);
        if (age >= fade_ms) continue;

        int16_t dx = (int16_t)g_led_config.point[led].x - (int16_t)g_led_config.point[src].x;
        int16_t dy = (int16_t)g_led_config.point[led].y - (int16_t)g_led_config.point[src].y;
        uint32_t d2 = (uint32_t)(dx * dx + dy * dy);

        if (r2 == 0) {
            if (d2 != 0) continue;
        } else if (d2 > r2) {
            continue;
        }

        uint16_t spatial  = (r2 == 0) ? 255 : (uint16_t)((r2 - d2) * 255 / r2);
        uint16_t temporal = (uint16_t)((fade_ms - age) * 255 / fade_ms);
        uint8_t amp       = (uint8_t)((spatial * temporal) / 255);

        if (amp > amp_max) amp_max = amp;
    }

    uint8_t add_r = (uint8_t)((uint16_t)g_press_halo_r * amp_max / 255);
    uint8_t add_g = (uint8_t)((uint16_t)g_press_halo_g * amp_max / 255);
    uint8_t add_b = (uint8_t)((uint16_t)g_press_halo_b * amp_max / 255);

    *r = sat_add_u8(*r, add_r);
    *g = sat_add_u8(*g, add_g);
    *b = sat_add_u8(*b, add_b);
}

/* Hook called by patched modules/signalrgb/signalrgb.c */
void signalrgb_overlay_rgb(uint8_t led, uint8_t *r, uint8_t *g, uint8_t *b) {
    if (rgb_matrix_get_mode() != RGB_MATRIX_CUSTOM_SIGNALRGB_PRESS_HALO) {
        return;
    }
    apply_press_halo_overlay_rgb(led, r, g, b);
}

void via_custom_value_command_kb(uint8_t *data, uint8_t length) {
    (void)length;
    uint8_t *command_id = &data[0];
    uint8_t *channel_id = &data[1];
    uint8_t *value_id   = &data[2];
    uint8_t *value_data = &data[3];

    if (*channel_id != VIA_RGBFX_CHANNEL) {
        *command_id = id_unhandled;
        return;
    }

    if (*command_id == id_custom_set_value) {
        switch (*value_id) {
            case VIA_PRESS_HALO_R:      g_press_halo_r      = *value_data; break;
            case VIA_PRESS_HALO_G:      g_press_halo_g      = *value_data; break;
            case VIA_PRESS_HALO_B:      g_press_halo_b      = *value_data; break;
            case VIA_PRESS_HALO_FADE:   g_press_halo_fade   = clamp_u8(*value_data, 1, 40); break;
            case VIA_PRESS_HALO_RADIUS: g_press_halo_radius = clamp_u8(*value_data, 0, 8); break;

            case VIA_WAVE_C1_R: g_wave_c1_r = *value_data; break;
            case VIA_WAVE_C1_G: g_wave_c1_g = *value_data; break;
            case VIA_WAVE_C1_B: g_wave_c1_b = *value_data; break;
            case VIA_WAVE_C2_R: g_wave_c2_r = *value_data; break;
            case VIA_WAVE_C2_G: g_wave_c2_g = *value_data; break;
            case VIA_WAVE_C2_B: g_wave_c2_b = *value_data; break;
            case VIA_WAVE_C3_R: g_wave_c3_r = *value_data; break;
            case VIA_WAVE_C3_G: g_wave_c3_g = *value_data; break;
            case VIA_WAVE_C3_B: g_wave_c3_b = *value_data; break;
            case VIA_WAVE_SPEED:     g_wave_speed     = clamp_u8(*value_data, 1, 255); break;
            case VIA_WAVE_DIRECTION: g_wave_direction = clamp_u8(*value_data, 0, 7); break;

            default: *command_id = id_unhandled; return;
        }
        return;
    }

    if (*command_id == id_custom_get_value) {
        switch (*value_id) {
            case VIA_PRESS_HALO_R:      *value_data = g_press_halo_r; break;
            case VIA_PRESS_HALO_G:      *value_data = g_press_halo_g; break;
            case VIA_PRESS_HALO_B:      *value_data = g_press_halo_b; break;
            case VIA_PRESS_HALO_FADE:   *value_data = g_press_halo_fade; break;
            case VIA_PRESS_HALO_RADIUS: *value_data = g_press_halo_radius; break;

            case VIA_WAVE_C1_R: *value_data = g_wave_c1_r; break;
            case VIA_WAVE_C1_G: *value_data = g_wave_c1_g; break;
            case VIA_WAVE_C1_B: *value_data = g_wave_c1_b; break;
            case VIA_WAVE_C2_R: *value_data = g_wave_c2_r; break;
            case VIA_WAVE_C2_G: *value_data = g_wave_c2_g; break;
            case VIA_WAVE_C2_B: *value_data = g_wave_c2_b; break;
            case VIA_WAVE_C3_R: *value_data = g_wave_c3_r; break;
            case VIA_WAVE_C3_G: *value_data = g_wave_c3_g; break;
            case VIA_WAVE_C3_B: *value_data = g_wave_c3_b; break;
            case VIA_WAVE_SPEED:     *value_data = g_wave_speed; break;
            case VIA_WAVE_DIRECTION: *value_data = g_wave_direction; break;

            default: *command_id = id_unhandled; return;
        }
        return;
    }

    if (*command_id == id_custom_save) {
        /* Intentionally no EEPROM save here (runtime config only). */
        return;
    }

    *command_id = id_unhandled;
}

