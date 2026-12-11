// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H
#include "via.h"
#include "usb_device_state.h"
#include "tessera_rgb.h"
#include <math.h>

#ifndef RGB_MATRIX_SLEEP
#    error "RGB_MATRIX_SLEEP fehlt: ohne ihn bleibt das Licht bei ausgeschaltetem PC an"
#endif

/* ---------- Basic Keymap config ---------- */
// pre-defined Layers
#define _BL 0
#define _FL 1

const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
    [_BL] = LAYOUT(
        KC_ESC, KC_F1,   KC_F2,   KC_F3,   KC_F4,   KC_F5,   KC_F6,   KC_F7,   KC_F8,   KC_F9,   KC_F10,  KC_F11,  KC_F12,  KC_PSCR, KC_DEL,  KC_INS,  KC_PGUP, KC_PGDN,
        KC_GRV,  KC_1,    KC_2,    KC_3,    KC_4,    KC_5,    KC_6,    KC_7,    KC_8,    KC_9,    KC_0,    KC_MINS, KC_EQL,  KC_BSPC, KC_NUM,  KC_PSLS, KC_PAST, KC_PMNS,
        KC_TAB,  KC_Q,    KC_W,    KC_E,    KC_R,    KC_T,    KC_Y,    KC_U,    KC_I,    KC_O,    KC_P,    KC_LBRC, KC_RBRC, KC_ENT,  KC_P7,   KC_P8,   KC_P9,   KC_PPLS,
        KC_CAPS, KC_A,    KC_S,    KC_D,    KC_F,    KC_G,    KC_H,    KC_J,    KC_K,    KC_L,    KC_SCLN, KC_QUOT, KC_NUHS,          KC_P4,   KC_P5,   KC_P6,
        KC_LSFT, KC_NUBS, KC_Z,    KC_X,    KC_C,    KC_V,    KC_B,    KC_N,    KC_M,    KC_COMM, KC_DOT,  KC_SLSH, KC_RSFT, KC_UP,   KC_P1,   KC_P2,   KC_P3,   KC_PENT,
        KC_LCTL, KC_LGUI, KC_LALT,                            KC_SPC,                             KC_RALT, MO(_FL), KC_RCTL, KC_LEFT, KC_DOWN, KC_RGHT, KC_P0,   KC_PDOT
    ),

    [_FL] = LAYOUT(
        QK_BOOT, KC_MYCM, KC_WHOM, _______, _______, KC_MPRV, KC_MPLY, KC_MNXT, KC_MSTP, KC_VOLD, KC_VOLU, KC_MUTE, _______, _______, _______, _______, RM_PREV, RM_NEXT,
        QK_RBT,  _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, KC_CALC, _______, _______, RM_VALD,
        _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, RM_VALU,
        _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______,          _______, _______, _______,
        _______, _______, RM_SATU, RM_SATD, RM_SPDD, RM_SPDU, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______,
        _______, UC_WIN,  _______,                            _______,                            _______, _______, _______, _______, _______, _______, _______, _______
    )
};


/* ---------- Licht nur bei laufendem PC ----------
   Die Tastatur hat auch bei ausgeschaltetem PC Strom (USB-Standby). QMK schaltet das RGB von sich
   aus nur im USB-Suspend ab. Ist der PC aus und hat die Tastatur nie angemeldet (Strom kam bei
   ausgeschaltetem PC) oder nach einem Bus-Reset nicht wieder, liefe der Effekt weiter. Deshalb
   leuchtet sie nur, solange der PC sie konfiguriert hat; in jedem anderen USB-Zustand ist das
   RGB im Ruhezustand (alle LEDs aus, kein Effekt, keine Anzeigen). */
static void update_host_power_gate(void) {
    bool host_on = usb_device_state_get_configure_state() == USB_DEVICE_STATE_CONFIGURED;
    if (rgb_matrix_get_suspend_state() == host_on) {
        rgb_matrix_set_suspend_state(!host_on);
    }
}

void housekeeping_task_user(void) {
    update_host_power_gate();
}

/* ---------- Custom RGB Matrix effects und Tessera ----------
   Eigene Effekte (Wave, Wave + Press Halo, Wave + Press Ripple), solange Tessera nicht sendet.
   Sendet Tessera Bilder (Raw HID, Protokoll in tessera_rgb.c), zeigt die Tastatur diese statt
   der Welle; ohne Bild für TESSERA_RGB_TIMEOUT ms kommt der eigene Effekt zurück. Halo bzw.
   Ripple der gewählten Variante und die Lock-Anzeigen liegen in beiden Fällen obenauf und laufen
   mit der Bildrate der Tastatur, nicht mit der von Tessera (Tessera sendet nur Änderungen und
   wiederholt ein stehendes Bild nur einmal je Sekunde).
*/

void apply_press_halo_overlay_rgb(uint8_t led, uint8_t *r, uint8_t *g, uint8_t *b);
void apply_press_ripple_overlay_rgb(uint8_t led, uint8_t *r, uint8_t *g, uint8_t *b);
static uint8_t mode_variant_from_mode(uint8_t mode);

// Mitgelesene Farben aus Tesseras Set-LEDs-Bericht (E2 start_lo start_hi n (r g b)×n, höchstens
// 9 LEDs je Bericht). Den Bericht wertet tessera_rgb.c aus (Zeitlimit, Antworten); hier wird nur
// eine Kopie gehalten, weil das Modul seine Farben nicht herausgibt (tessera_rgb_render malt sie
// nur, ohne Halo/Ripple). Die Kopie wird nie geleert: Tessera schickt nach einer Pause nur
// Änderungen gegenüber seinem letzten Bild, und genau das steht hier noch.
#define TESSERA_SET_LEDS   0xE2
#define TESSERA_PER_PACKET 9
#define TESSERA_REPORT_LEN 32

static uint8_t g_tessera_rgb[RGB_MATRIX_LED_COUNT][3];

static void tessera_copy_frame(const uint8_t *data, uint8_t length) {
    if (length < TESSERA_REPORT_LEN || data[0] != TESSERA_SET_LEDS) {
        return;
    }
    uint16_t start = (uint16_t)(data[1] | (data[2] << 8));
    uint8_t  n     = data[3] > TESSERA_PER_PACKET ? TESSERA_PER_PACKET : data[3];
    for (uint8_t i = 0; i < n && start + i < RGB_MATRIX_LED_COUNT; i++) {
        g_tessera_rgb[start + i][0] = data[4 + i * 3];
        g_tessera_rgb[start + i][1] = data[5 + i * 3];
        g_tessera_rgb[start + i][2] = data[6 + i * 3];
    }
}

// Mit der Helligkeit der Tastatur skaliert, wie früher unter SignalRGB und wie die Welle, damit
// Fn+Num+/Num− auch für Tesseras Bild gelten. QMK hält sie bei höchstens
// RGB_MATRIX_MAXIMUM_BRIGHTNESS, das USB-Strombudget aus tessera_rgb.c gilt also weiter.
static uint8_t tessera_limit(uint8_t value) {
    return (uint8_t)(((uint16_t)value * (uint16_t)rgb_matrix_get_val() + 127u) / 255u);
}

static void render_tessera_frame(uint8_t led_min, uint8_t led_max) {
    uint8_t variant = mode_variant_from_mode(rgb_matrix_get_mode());
    for (uint8_t i = led_min; i < led_max && i < RGB_MATRIX_LED_COUNT; i++) {
        uint8_t r = tessera_limit(g_tessera_rgb[i][0]);
        uint8_t g = tessera_limit(g_tessera_rgb[i][1]);
        uint8_t b = tessera_limit(g_tessera_rgb[i][2]);
        if (variant == 1) {
            apply_press_halo_overlay_rgb(i, &r, &g, &b);
        } else if (variant == 2) {
            apply_press_ripple_overlay_rgb(i, &r, &g, &b);
        }
        rgb_matrix_set_color(i, r, g, b);
    }
}

#define CAPS_LED_INDEX     54
#define NUM_LOCK_LED_INDEX 32

bool rgb_matrix_indicators_advanced_user(uint8_t led_min, uint8_t led_max) {
    if (tessera_rgb_active()) {
        render_tessera_frame(led_min, led_max);
    }

    led_t state = host_keyboard_led_state();
    if (state.caps_lock) {
        RGB_MATRIX_INDICATOR_SET_COLOR(CAPS_LED_INDEX, 50, 255, 50);   // Caps an = grün
    }
    if (!state.num_lock) {
        RGB_MATRIX_INDICATOR_SET_COLOR(NUM_LOCK_LED_INDEX, 255, 50, 50); // Num aus = rot
    }

    return false;
}

// VIA: Tesseras Befehle (0xE0..0xE3) vor VIA abfangen; alles andere bearbeitet VIA wie bisher.
bool via_command_kb(uint8_t *data, uint8_t length) {
    tessera_copy_frame(data, length);
    return tessera_rgb_receive(data, length);
}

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
    VIA_WAVE_DIRECTION,
    VIA_FX_MODE,
    VIA_RIPPLE_R,
    VIA_RIPPLE_G,
    VIA_RIPPLE_B,
    VIA_RIPPLE_FADE,
    VIA_RIPPLE_WIDTH,
    VIA_RIPPLE_SPEED,
    VIA_SHOW_DISABLED_MODES,
    VIA_PRESS_HALO_COLOR,
    VIA_RIPPLE_COLOR,
    VIA_WAVE_C1_COLOR,
    VIA_WAVE_C2_COLOR,
    VIA_WAVE_C3_COLOR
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

/* Press-halo settings (WAVE_PRESS_HALO and Tessera frames) */
uint8_t g_press_halo_r      = 255;
uint8_t g_press_halo_g      = 255;
uint8_t g_press_halo_b      = 255;
uint8_t g_press_halo_h      = 0;
uint8_t g_press_halo_s      = 0;
uint8_t g_press_halo_fade   = 18; /* 1..40 */
uint8_t g_press_halo_radius = 2;  /* 0..8 */

/* Wave-only settings (used by WAVE and WAVE_PRESS_HALO) */
uint8_t g_wave_c1_r = 0,   g_wave_c1_g = 170, g_wave_c1_b = 255;
uint8_t g_wave_c2_r = 0,   g_wave_c2_g = 255, g_wave_c2_b = 140;
uint8_t g_wave_c3_r = 180, g_wave_c3_g = 80,  g_wave_c3_b = 255;
uint8_t g_wave_c1_h = 128, g_wave_c1_s = 255;
uint8_t g_wave_c2_h = 108, g_wave_c2_s = 255;
uint8_t g_wave_c3_h = 202, g_wave_c3_s = 175;
uint8_t g_wave_speed     = 96; /* 1..255 */
uint8_t g_wave_direction = WAVE_DIR_H_RIGHT; /* 0..7 */

/* Press-ripple settings (WAVE_PRESS_RIPPLE and Tessera frames) */
uint8_t g_ripple_r     = 140;
uint8_t g_ripple_g     = 220;
uint8_t g_ripple_b     = 255;
uint8_t g_ripple_h     = 128;
uint8_t g_ripple_s     = 160;
uint8_t g_ripple_fade  = 24; /* 1..60 */
uint8_t g_ripple_width = 20; /* 20..40 */
uint8_t g_ripple_speed = 5;  /* 1..20 */
uint8_t g_show_disabled_modes = 0;

typedef struct __attribute__((packed)) {
    uint8_t version;
    uint8_t mode_variant; // 0=base, 1=press halo, 2=press ripple

    uint8_t press_halo_r;
    uint8_t press_halo_g;
    uint8_t press_halo_b;
    uint8_t press_halo_h;
    uint8_t press_halo_s;
    uint8_t press_halo_fade;
    uint8_t press_halo_radius;

    uint8_t wave_c1_r;
    uint8_t wave_c1_g;
    uint8_t wave_c1_b;
    uint8_t wave_c1_h;
    uint8_t wave_c1_s;
    uint8_t wave_c2_r;
    uint8_t wave_c2_g;
    uint8_t wave_c2_b;
    uint8_t wave_c2_h;
    uint8_t wave_c2_s;
    uint8_t wave_c3_r;
    uint8_t wave_c3_g;
    uint8_t wave_c3_b;
    uint8_t wave_c3_h;
    uint8_t wave_c3_s;
    uint8_t wave_speed;
    uint8_t wave_direction;

    uint8_t ripple_r;
    uint8_t ripple_g;
    uint8_t ripple_b;
    uint8_t ripple_h;
    uint8_t ripple_s;
    uint8_t ripple_fade;
    uint8_t ripple_width;
    uint8_t ripple_speed;
} rgbfx_persist_t;

_Static_assert(sizeof(rgbfx_persist_t) <= EECONFIG_USER_DATA_SIZE, "rgbfx_persist_t passt nicht in EECONFIG_USER_DATA_SIZE");

// 6: ohne SignalRGB-Modi; mode_variant ist 0=Wave, 1=Wave+Halo, 2=Wave+Ripple.
#define RGBFX_PERSIST_VERSION 6
static rgbfx_persist_t g_rgbfx_persist;
static uint8_t         g_mode_variant_pref = 0; // 0=Wave, 1=Wave+Halo, 2=Wave+Ripple

#define PRESS_HALO_EVENT_SLOTS 12
uint8_t  g_press_halo_event_led[PRESS_HALO_EVENT_SLOTS] = { NO_LED };
uint32_t g_press_halo_event_t0[PRESS_HALO_EVENT_SLOTS]  = { 0 };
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

static uint8_t scale_by_u8(uint8_t v, uint8_t scale) {
    return (uint8_t)(((uint16_t)v * (uint16_t)scale + 127U) / 255U);
}

static uint32_t abs_i32_to_u32(int32_t v) {
    return (v < 0) ? (uint32_t)(-v) : (uint32_t)v;
}

static void set_press_halo_color_hs(uint8_t h, uint8_t s) {
    g_press_halo_h = h;
    g_press_halo_s = s;
    rgb_t rgb      = hsv_to_rgb((hsv_t){h, s, 255});
    g_press_halo_r = rgb.r;
    g_press_halo_g = rgb.g;
    g_press_halo_b = rgb.b;
}

static void set_ripple_color_hs(uint8_t h, uint8_t s) {
    g_ripple_h = h;
    g_ripple_s = s;
    rgb_t rgb  = hsv_to_rgb((hsv_t){h, s, 255});
    g_ripple_r = rgb.r;
    g_ripple_g = rgb.g;
    g_ripple_b = rgb.b;
}

static void set_wave_c1_color_hs(uint8_t h, uint8_t s) {
    g_wave_c1_h = h;
    g_wave_c1_s = s;
    rgb_t rgb   = hsv_to_rgb((hsv_t){h, s, 255});
    g_wave_c1_r = rgb.r;
    g_wave_c1_g = rgb.g;
    g_wave_c1_b = rgb.b;
}

static void set_wave_c2_color_hs(uint8_t h, uint8_t s) {
    g_wave_c2_h = h;
    g_wave_c2_s = s;
    rgb_t rgb   = hsv_to_rgb((hsv_t){h, s, 255});
    g_wave_c2_r = rgb.r;
    g_wave_c2_g = rgb.g;
    g_wave_c2_b = rgb.b;
}

static void set_wave_c3_color_hs(uint8_t h, uint8_t s) {
    g_wave_c3_h = h;
    g_wave_c3_s = s;
    rgb_t rgb   = hsv_to_rgb((hsv_t){h, s, 255});
    g_wave_c3_r = rgb.r;
    g_wave_c3_g = rgb.g;
    g_wave_c3_b = rgb.b;
}

// Ripple UI translation layer:
// - fade: 1:1
// - width: 1:1 with minimum 20
// - speed: 1:1 with maximum 20
static uint8_t ripple_fade_ui_to_internal(uint8_t ui) {
    return clamp_u8(ui, 1, 40); // 1:1
}

static uint8_t ripple_fade_internal_to_ui(uint8_t internal) {
    return clamp_u8(internal, 1, 40); // 1:1
}

static uint8_t ripple_width_ui_to_internal(uint8_t ui) {
    return clamp_u8(ui, 20, 40); // 1:1, min 20
}

static uint8_t ripple_width_internal_to_ui(uint8_t internal) {
    return clamp_u8(internal, 20, 40); // 1:1, min 20
}

static uint8_t ripple_speed_ui_to_internal(uint8_t ui) {
    return clamp_u8(ui, 1, 20); // 1:1, max 20
}

static uint8_t ripple_speed_internal_to_ui(uint8_t internal) {
    return clamp_u8(internal, 1, 20); // 1:1, max 20
}

static uint8_t mode_variant_from_mode(uint8_t mode) {
    if (mode == RGB_MATRIX_CUSTOM_WAVE_PRESS_HALO) {
        return 1;
    }
    if (mode == RGB_MATRIX_CUSTOM_WAVE_PRESS_RIPPLE) {
        return 2;
    }
    return 0;
}

static uint8_t mode_from_variant(uint8_t variant) {
    switch (variant) {
        case 1:
            return RGB_MATRIX_CUSTOM_WAVE_PRESS_HALO;
        case 2:
            return RGB_MATRIX_CUSTOM_WAVE_PRESS_RIPPLE;
        default:
            return RGB_MATRIX_CUSTOM_WAVE;
    }
}

static uint8_t sanitize_mode_variant(uint8_t variant) {
    return (variant <= 2) ? variant : 0;
}

static void persist_load_defaults(void) {
    g_rgbfx_persist.version        = RGBFX_PERSIST_VERSION;
    g_rgbfx_persist.mode_variant   = 0;

    g_rgbfx_persist.press_halo_r      = 255;
    g_rgbfx_persist.press_halo_g      = 255;
    g_rgbfx_persist.press_halo_b      = 255;
    g_rgbfx_persist.press_halo_h      = 0;
    g_rgbfx_persist.press_halo_s      = 0;
    g_rgbfx_persist.press_halo_fade   = 18;
    g_rgbfx_persist.press_halo_radius = 2;

    g_rgbfx_persist.wave_c1_r = 0;   g_rgbfx_persist.wave_c1_g = 170; g_rgbfx_persist.wave_c1_b = 255;
    g_rgbfx_persist.wave_c1_h = 128; g_rgbfx_persist.wave_c1_s = 255;
    g_rgbfx_persist.wave_c2_r = 0;   g_rgbfx_persist.wave_c2_g = 255; g_rgbfx_persist.wave_c2_b = 140;
    g_rgbfx_persist.wave_c2_h = 108; g_rgbfx_persist.wave_c2_s = 255;
    g_rgbfx_persist.wave_c3_r = 180; g_rgbfx_persist.wave_c3_g = 80;  g_rgbfx_persist.wave_c3_b = 255;
    g_rgbfx_persist.wave_c3_h = 202; g_rgbfx_persist.wave_c3_s = 175;
    g_rgbfx_persist.wave_speed     = 96;
    g_rgbfx_persist.wave_direction = WAVE_DIR_H_RIGHT;

    g_rgbfx_persist.ripple_r     = 140;
    g_rgbfx_persist.ripple_g     = 220;
    g_rgbfx_persist.ripple_b     = 255;
    g_rgbfx_persist.ripple_h     = 128;
    g_rgbfx_persist.ripple_s     = 160;
    g_rgbfx_persist.ripple_fade  = 24;
    g_rgbfx_persist.ripple_width = 20;
    g_rgbfx_persist.ripple_speed = 5;
}

static void persist_capture_runtime(void) {
    g_rgbfx_persist.version      = RGBFX_PERSIST_VERSION;
    g_rgbfx_persist.mode_variant = mode_variant_from_mode(rgb_matrix_get_mode());

    g_rgbfx_persist.press_halo_r      = g_press_halo_r;
    g_rgbfx_persist.press_halo_g      = g_press_halo_g;
    g_rgbfx_persist.press_halo_b      = g_press_halo_b;
    g_rgbfx_persist.press_halo_h      = g_press_halo_h;
    g_rgbfx_persist.press_halo_s      = g_press_halo_s;
    g_rgbfx_persist.press_halo_fade   = g_press_halo_fade;
    g_rgbfx_persist.press_halo_radius = g_press_halo_radius;

    g_rgbfx_persist.wave_c1_r = g_wave_c1_r; g_rgbfx_persist.wave_c1_g = g_wave_c1_g; g_rgbfx_persist.wave_c1_b = g_wave_c1_b;
    g_rgbfx_persist.wave_c1_h = g_wave_c1_h; g_rgbfx_persist.wave_c1_s = g_wave_c1_s;
    g_rgbfx_persist.wave_c2_r = g_wave_c2_r; g_rgbfx_persist.wave_c2_g = g_wave_c2_g; g_rgbfx_persist.wave_c2_b = g_wave_c2_b;
    g_rgbfx_persist.wave_c2_h = g_wave_c2_h; g_rgbfx_persist.wave_c2_s = g_wave_c2_s;
    g_rgbfx_persist.wave_c3_r = g_wave_c3_r; g_rgbfx_persist.wave_c3_g = g_wave_c3_g; g_rgbfx_persist.wave_c3_b = g_wave_c3_b;
    g_rgbfx_persist.wave_c3_h = g_wave_c3_h; g_rgbfx_persist.wave_c3_s = g_wave_c3_s;
    g_rgbfx_persist.wave_speed     = g_wave_speed;
    g_rgbfx_persist.wave_direction = g_wave_direction;

    g_rgbfx_persist.ripple_r     = g_ripple_r;
    g_rgbfx_persist.ripple_g     = g_ripple_g;
    g_rgbfx_persist.ripple_b     = g_ripple_b;
    g_rgbfx_persist.ripple_h     = g_ripple_h;
    g_rgbfx_persist.ripple_s     = g_ripple_s;
    g_rgbfx_persist.ripple_fade  = g_ripple_fade;
    g_rgbfx_persist.ripple_width = g_ripple_width;
    g_rgbfx_persist.ripple_speed = g_ripple_speed;
}

static void persist_apply_runtime(void) {
    set_press_halo_color_hs(g_rgbfx_persist.press_halo_h, g_rgbfx_persist.press_halo_s);
    g_press_halo_fade   = clamp_u8(g_rgbfx_persist.press_halo_fade, 1, 40);
    g_press_halo_radius = clamp_u8(g_rgbfx_persist.press_halo_radius, 0, 8);

    set_wave_c1_color_hs(g_rgbfx_persist.wave_c1_h, g_rgbfx_persist.wave_c1_s);
    set_wave_c2_color_hs(g_rgbfx_persist.wave_c2_h, g_rgbfx_persist.wave_c2_s);
    set_wave_c3_color_hs(g_rgbfx_persist.wave_c3_h, g_rgbfx_persist.wave_c3_s);
    g_wave_speed     = clamp_u8(g_rgbfx_persist.wave_speed, 1, 255);
    g_wave_direction = clamp_u8(g_rgbfx_persist.wave_direction, 0, 7);

    set_ripple_color_hs(g_rgbfx_persist.ripple_h, g_rgbfx_persist.ripple_s);
    g_ripple_fade  = clamp_u8(g_rgbfx_persist.ripple_fade, 1, 60);
    g_ripple_width = clamp_u8(g_rgbfx_persist.ripple_width, 20, 40);
    g_ripple_speed = clamp_u8(g_rgbfx_persist.ripple_speed, 1, 20);
}

void eeconfig_init_user(void) {
    persist_load_defaults();
    persist_apply_runtime();
    eeconfig_update_user_datablock(&g_rgbfx_persist, 0, sizeof(g_rgbfx_persist));
}

void keyboard_post_init_user(void) {
    for (uint8_t s = 0; s < PRESS_HALO_EVENT_SLOTS; s++) {
        g_press_halo_event_led[s] = NO_LED; // { NO_LED } setzt nur den ersten Slot
    }

    if (!eeconfig_is_user_datablock_valid()) {
        eeconfig_init_user();
    } else {
        eeconfig_read_user_datablock(&g_rgbfx_persist, 0, sizeof(g_rgbfx_persist));
        if (g_rgbfx_persist.version != RGBFX_PERSIST_VERSION) {
            eeconfig_init_user();
        } else {
            persist_apply_runtime();
        }
    }
    g_mode_variant_pref = sanitize_mode_variant(g_rgbfx_persist.mode_variant);
    g_rgbfx_persist.mode_variant = g_mode_variant_pref;
    rgb_matrix_mode_noeeprom(mode_from_variant(g_mode_variant_pref));
    update_host_power_gate();
}


static void push_press_halo_event(uint8_t led) {
    g_press_halo_event_led[g_press_halo_event_head] = led;
    g_press_halo_event_t0[g_press_halo_event_head]  = timer_read32();
    g_press_halo_event_head = (g_press_halo_event_head + 1) % PRESS_HALO_EVENT_SLOTS;
}

static uint8_t cycle_allowed_mode(bool forward, uint8_t cur) {
    static const uint8_t modes[] = {
        RGB_MATRIX_CUSTOM_WAVE,
        RGB_MATRIX_CUSTOM_WAVE_PRESS_HALO,
        RGB_MATRIX_CUSTOM_WAVE_PRESS_RIPPLE,
    };
    const uint8_t count = (uint8_t)(sizeof(modes) / sizeof(modes[0]));

    uint8_t idx = 0xFF;
    for (uint8_t i = 0; i < count; i++) {
        if (modes[i] == cur) {
            idx = i;
            break;
        }
    }

    if (idx == 0xFF) {
        return modes[0];
    }

    if (forward) {
        idx = (uint8_t)((idx + 1) % count);
    } else {
        idx = (idx == 0) ? (count - 1) : (uint8_t)(idx - 1);
    }

    return modes[idx];
}

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    if (record->event.pressed) {
        if (keycode == RM_NEXT || keycode == RM_PREV || keycode == UG_NEXT || keycode == UG_PREV) {
            bool forward   = (keycode == RM_NEXT || keycode == UG_NEXT);
            uint8_t cur    = rgb_matrix_get_mode();
            uint8_t target = cycle_allowed_mode(forward, cur);
            g_rgbfx_persist.mode_variant = mode_variant_from_mode(target);
            g_mode_variant_pref = g_rgbfx_persist.mode_variant;
            rgb_matrix_mode_noeeprom(target);
            return false; // globales Durchsteppen blocken
        }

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
    uint8_t base_val = rgb_matrix_get_val();
    *r = scale_by_u8(*r, base_val);
    *g = scale_by_u8(*g, base_val);
    *b = scale_by_u8(*b, base_val);
}

/* Halo overlay: WAVE_PRESS_HALO and Tessera frames */
void apply_press_halo_overlay_rgb(uint8_t led, uint8_t *r, uint8_t *g, uint8_t *b) {
    uint16_t fade_ms = (uint16_t)clamp_u8(g_press_halo_fade, 1, 40) * 35;
    uint16_t r_px    = (uint16_t)clamp_u8(g_press_halo_radius, 0, 8) * 12;
    uint32_t r2      = (uint32_t)r_px * r_px;
    uint8_t amp_max  = 0;

    for (uint8_t s = 0; s < PRESS_HALO_EVENT_SLOTS; s++) {
        uint8_t src = g_press_halo_event_led[s];
        if (src == NO_LED) continue;

        uint32_t age = timer_elapsed32(g_press_halo_event_t0[s]);
        if (age >= fade_ms) {
            g_press_halo_event_led[s] = NO_LED; // abgelaufenen Slot hart löschen
            continue;
        }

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

/* Ripple overlay: WAVE_PRESS_RIPPLE and Tessera frames */
void apply_press_ripple_overlay_rgb(uint8_t led, uint8_t *r, uint8_t *g, uint8_t *b) {
    uint16_t fade_ms  = (uint16_t)clamp_u8(g_ripple_fade, 1, 60) * 35;
    uint16_t width_px = (uint16_t)clamp_u8(g_ripple_width, 20, 40);
    uint8_t speed     = clamp_u8(g_ripple_speed, 1, 20);
    uint8_t amp_max   = 0;

    for (uint8_t s = 0; s < PRESS_HALO_EVENT_SLOTS; s++) {
        uint8_t src = g_press_halo_event_led[s];
        if (src == NO_LED) continue;

        uint32_t age = timer_elapsed32(g_press_halo_event_t0[s]);
        if (age >= fade_ms) {
            g_press_halo_event_led[s] = NO_LED;
            continue;
        }

        int16_t dx = (int16_t)g_led_config.point[led].x - (int16_t)g_led_config.point[src].x;
        int16_t dy = (int16_t)g_led_config.point[led].y - (int16_t)g_led_config.point[src].y;
        uint32_t d2 = (uint32_t)((int32_t)dx * (int32_t)dx + (int32_t)dy * (int32_t)dy);

        // Subpixel domain: 16 units = 1 px.
        uint32_t dist_fp      = (uint32_t)(sqrtf((float)d2) * 16.0f + 0.5f);
        uint32_t radius_fp    = age * speed;        // speed = subpixels/ms
        uint32_t half_band_fp = (uint32_t)width_px * 8U + (radius_fp / 32U); // slight growth to reduce far-distance stair-stepping
        uint32_t delta_fp     = abs_i32_to_u32((int32_t)dist_fp - (int32_t)radius_fp);

        if (delta_fp >= half_band_fp) {
            continue;
        }

        uint16_t spatial  = (uint16_t)(((half_band_fp - delta_fp) * 255U) / half_band_fp);
        uint16_t temporal = (uint16_t)((fade_ms - age) * 255U / fade_ms);
        uint8_t amp       = (uint8_t)((spatial * temporal) / 255U);
        if (amp > amp_max) amp_max = amp;
    }

    uint8_t add_r = (uint8_t)((uint16_t)g_ripple_r * amp_max / 255U);
    uint8_t add_g = (uint8_t)((uint16_t)g_ripple_g * amp_max / 255U);
    uint8_t add_b = (uint8_t)((uint16_t)g_ripple_b * amp_max / 255U);

    *r = sat_add_u8(*r, add_r);
    *g = sat_add_u8(*g, add_g);
    *b = sat_add_u8(*b, add_b);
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
            case VIA_WAVE_C1_COLOR: set_wave_c1_color_hs(value_data[0], value_data[1]); break;
            case VIA_WAVE_C2_COLOR: set_wave_c2_color_hs(value_data[0], value_data[1]); break;
            case VIA_WAVE_C3_COLOR: set_wave_c3_color_hs(value_data[0], value_data[1]); break;
            case VIA_RIPPLE_R: g_ripple_r = *value_data; break;
            case VIA_RIPPLE_G: g_ripple_g = *value_data; break;
            case VIA_RIPPLE_B: g_ripple_b = *value_data; break;
            case VIA_RIPPLE_FADE:  g_ripple_fade  = ripple_fade_ui_to_internal(*value_data); break;
            case VIA_RIPPLE_WIDTH: g_ripple_width = ripple_width_ui_to_internal(*value_data); break;
            case VIA_RIPPLE_SPEED: g_ripple_speed = ripple_speed_ui_to_internal(*value_data); break;
            case VIA_SHOW_DISABLED_MODES: g_show_disabled_modes = (*value_data ? 1 : 0); break;
            case VIA_PRESS_HALO_COLOR:
                set_press_halo_color_hs(value_data[0], value_data[1]);
                break;
            case VIA_RIPPLE_COLOR:
                set_ripple_color_hs(value_data[0], value_data[1]);
                break;
            case VIA_FX_MODE: {
                // Werte der bisherigen VIA-Definition: 2/3/5 = Wave, Wave+Halo, Wave+Ripple.
                // Die früheren SignalRGB-Einträge 0/1/4 wählen die passende Wave-Variante.
                static const uint8_t variant_of_value[6] = {0, 1, 0, 1, 2, 2};
                g_mode_variant_pref = variant_of_value[clamp_u8(*value_data, 0, 5)];
                g_rgbfx_persist.mode_variant = g_mode_variant_pref;
                rgb_matrix_mode_noeeprom(mode_from_variant(g_mode_variant_pref));
                break;
            }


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
            case VIA_WAVE_C1_COLOR:
                value_data[0] = g_wave_c1_h;
                value_data[1] = g_wave_c1_s;
                break;
            case VIA_WAVE_C2_COLOR:
                value_data[0] = g_wave_c2_h;
                value_data[1] = g_wave_c2_s;
                break;
            case VIA_WAVE_C3_COLOR:
                value_data[0] = g_wave_c3_h;
                value_data[1] = g_wave_c3_s;
                break;
            case VIA_RIPPLE_R: *value_data = g_ripple_r; break;
            case VIA_RIPPLE_G: *value_data = g_ripple_g; break;
            case VIA_RIPPLE_B: *value_data = g_ripple_b; break;
            case VIA_RIPPLE_FADE:  *value_data = ripple_fade_internal_to_ui(g_ripple_fade); break;
            case VIA_RIPPLE_WIDTH: *value_data = ripple_width_internal_to_ui(g_ripple_width); break;
            case VIA_RIPPLE_SPEED: *value_data = ripple_speed_internal_to_ui(g_ripple_speed); break;
            case VIA_SHOW_DISABLED_MODES: *value_data = g_show_disabled_modes; break;
            case VIA_PRESS_HALO_COLOR:
                value_data[0] = g_press_halo_h;
                value_data[1] = g_press_halo_s;
                break;
            case VIA_RIPPLE_COLOR:
                value_data[0] = g_ripple_h;
                value_data[1] = g_ripple_s;
                break;
            case VIA_FX_MODE: {
                static const uint8_t value_of_variant[3] = {2, 3, 5};
                *value_data = value_of_variant[mode_variant_from_mode(rgb_matrix_get_mode())];
                break;
            }
            default: *command_id = id_unhandled; return;
        }
        return;
    }

    if (*command_id == id_custom_save) {
        persist_capture_runtime();
        eeconfig_update_user_datablock(&g_rgbfx_persist, 0, sizeof(g_rgbfx_persist));
        return;
    }

    *command_id = id_unhandled;
}
