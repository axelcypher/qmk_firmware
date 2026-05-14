RGB_MATRIX_EFFECT(SIGNALRGB_PRESS_HALO)
RGB_MATRIX_EFFECT(SIGNALRGB_PRESS_RIPPLE)
RGB_MATRIX_EFFECT(WAVE)
RGB_MATRIX_EFFECT(WAVE_PRESS_HALO)
RGB_MATRIX_EFFECT(WAVE_PRESS_RIPPLE)

#ifdef RGB_MATRIX_CUSTOM_EFFECT_IMPLS
extern void get_wave_base_rgb_for_led(uint8_t led, uint8_t *r, uint8_t *g, uint8_t *b);
extern void apply_press_halo_overlay_rgb(uint8_t led, uint8_t *r, uint8_t *g, uint8_t *b);
extern void apply_press_ripple_overlay_rgb(uint8_t led, uint8_t *r, uint8_t *g, uint8_t *b);

static bool SIGNALRGB_PRESS_HALO(effect_params_t *params) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);
    (void)params;
    return rgb_matrix_check_finished_leds(led_max);
}

static bool SIGNALRGB_PRESS_RIPPLE(effect_params_t *params) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);
    (void)params;
    return rgb_matrix_check_finished_leds(led_max);
}

static bool WAVE(effect_params_t *params) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);

    for (uint8_t i = led_min; i < led_max; i++) {
        uint8_t r, g, b;
        get_wave_base_rgb_for_led(i, &r, &g, &b);
        rgb_matrix_set_color(i, r, g, b);
    }

    return rgb_matrix_check_finished_leds(led_max);
}

static bool WAVE_PRESS_HALO(effect_params_t *params) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);

    for (uint8_t i = led_min; i < led_max; i++) {
        uint8_t r, g, b;
        get_wave_base_rgb_for_led(i, &r, &g, &b);
        apply_press_halo_overlay_rgb(i, &r, &g, &b);
        rgb_matrix_set_color(i, r, g, b);
    }

    return rgb_matrix_check_finished_leds(led_max);
}

static bool WAVE_PRESS_RIPPLE(effect_params_t *params) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);

    for (uint8_t i = led_min; i < led_max; i++) {
        uint8_t r, g, b;
        get_wave_base_rgb_for_led(i, &r, &g, &b);
        apply_press_ripple_overlay_rgb(i, &r, &g, &b);
        rgb_matrix_set_color(i, r, g, b);
    }

    return rgb_matrix_check_finished_leds(led_max);
}
#endif
