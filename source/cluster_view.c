#include <stdio.h>
#include "cluster_animation.h"
#include "cluster_model.h"
#include "cluster_view.h"
#include "draw_Task.h"
#include "gui_guider.h"
#include "lvgl/lvgl.h"

extern lv_ui guider_ui;

/* Modern EV Scooter dark cockpit palette */
#define CLR_BG          lv_color_hex(0x080D15)
#define CLR_CARD        lv_color_hex(0x111A28)
#define CLR_DOCK        lv_color_hex(0x0D1522)
#define CLR_BORDER      lv_color_hex(0x21324B)
#define CLR_BTN_DARK    lv_color_hex(0x1B273A)
#define CLR_BTN_PRESSED lv_color_hex(0x2A3C57)
#define CLR_TEXT_MAIN   lv_color_hex(0xF1F5F9)
#define CLR_TEXT_MUTED  lv_color_hex(0x7C8DA6)
#define CLR_ECO         lv_color_hex(0x10E58B)
#define CLR_CITY        lv_color_hex(0x00D4FF)
#define CLR_SPORT       lv_color_hex(0xFF7A18)
#define CLR_WARN        lv_color_hex(0xFFB020)
#define CLR_DANGER      lv_color_hex(0xFF3B5C)
#define CLR_TRACK       lv_color_hex(0x1B2638)

typedef enum
{
    ACT_SPD_DEC = 1,
    ACT_SPD_INC,
    ACT_SPD_DEC_FAST,
    ACT_SPD_INC_FAST,
    ACT_BATT_DEC,
    ACT_BATT_INC,
    ACT_MODE_CYCLE,
    ACT_LIGHT_CYCLE,
    ACT_READY_TOGGLE,
    ACT_REGEN_TOGGLE,
    ACT_TURN_LEFT,
    ACT_TURN_RIGHT,
    ACT_HAZARD,
    ACT_OPEN_TRIP,
    ACT_OPEN_MENU,
    ACT_OPEN_SETTINGS,
    ACT_OPEN_RIDER,
    ACT_CLOSE_OVERLAY,
    ACT_UNIT_TOGGLE,
    ACT_RESET_TRIP,
    ACT_RESET_ALL
} ui_action_t;

static lv_obj_t *s_screen;

/* Top bar */
static lv_obj_t *s_btn_left;
static lv_obj_t *s_btn_right;
static lv_obj_t *s_btn_ready;
static lv_obj_t *s_lbl_ready;
static lv_obj_t *s_btn_regen;
static lv_obj_t *s_lbl_regen;
static lv_obj_t *s_lbl_topbar_info;

/* Center speedometer */
static lv_obj_t *s_arc_speed;
static lv_obj_t *s_arc_power;
static lv_obj_t *s_lbl_speed;
static lv_obj_t *s_lbl_speed_unit;
static lv_obj_t *s_pill_mode;
static lv_obj_t *s_lbl_mode_badge;
static lv_obj_t *s_lbl_mode_cap;

/* Left battery card */
static lv_obj_t *s_lbl_batt_pct;
static lv_obj_t *s_bar_batt;
static lv_obj_t *s_batt_fill;
static lv_obj_t *s_lbl_range_val;

/* Right telemetry card */
static lv_obj_t *s_lbl_power_val;
static lv_obj_t *s_bar_power;
static lv_obj_t *s_lbl_temp_val;
static lv_obj_t *s_lbl_odo_val;
static lv_obj_t *s_lbl_trip_val;
static lv_obj_t *s_lbl_light_badge;

/* Bottom dock buttons */
static lv_obj_t *s_btn_mode;
static lv_obj_t *s_lbl_mode_btn;
static lv_obj_t *s_btn_lights;
static lv_obj_t *s_lbl_lights_btn;
static lv_obj_t *s_btn_hazard;
static lv_obj_t *s_btn_spd_inc;

/* Overlays */
static lv_obj_t *s_ov_menu;
static lv_obj_t *s_ov_settings;
static lv_obj_t *s_ov_trip;
static lv_obj_t *s_lbl_set_unit;
static lv_obj_t *s_lbl_set_regen;
static lv_obj_t *s_lbl_set_ready;
static lv_obj_t *s_lbl_trip_odo;
static lv_obj_t *s_lbl_trip_a;
static lv_obj_t *s_lbl_trip_range;
static lv_obj_t *s_lbl_trip_batt;
static lv_obj_t *s_lbl_trip_temp;
static lv_obj_t *s_lbl_trip_pwr;

static lv_timer_t *s_blink_timer;
static bool s_blink_on;

static lv_color_t mode_color(scooter_ride_mode_t mode)
{
    switch (mode)
    {
        case RIDE_MODE_ECO:   return CLR_ECO;
        case RIDE_MODE_CITY:  return CLR_CITY;
        case RIDE_MODE_SPORT: return CLR_SPORT;
        default:              return CLR_CITY;
    }
}

static lv_color_t battery_color(uint8_t pct)
{
    if (pct > 40U) return CLR_ECO;
    if (pct > 20U) return CLR_WARN;
    return CLR_DANGER;
}

static void hide_all_overlays(void)
{
    if (s_ov_menu != NULL)     lv_obj_add_flag(s_ov_menu, LV_OBJ_FLAG_HIDDEN);
    if (s_ov_settings != NULL) lv_obj_add_flag(s_ov_settings, LV_OBJ_FLAG_HIDDEN);
    if (s_ov_trip != NULL)     lv_obj_add_flag(s_ov_trip, LV_OBJ_FLAG_HIDDEN);
}

static void style_card(lv_obj_t *obj, lv_color_t bg, lv_color_t border, lv_coord_t radius)
{
    lv_obj_set_style_bg_color(obj, bg, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(obj, border, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(obj, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(obj, radius, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

static lv_obj_t *make_label(lv_obj_t *parent, const char *text, const lv_font_t *font,
                            lv_color_t color, lv_coord_t x, lv_coord_t y)
{
    lv_obj_t *lbl = lv_label_create(parent);
    lv_label_set_text(lbl, text);
    lv_obj_set_pos(lbl, x, y);
    lv_obj_set_style_text_font(lbl, font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(lbl, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    return lbl;
}

static void ui_event_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;

    const ui_action_t action = (ui_action_t)(intptr_t)lv_event_get_user_data(event);

    switch (action)
    {
        case ACT_SPD_DEC:       cluster_model_adjust_speed(-1); break;
        case ACT_SPD_INC:       cluster_model_adjust_speed(1);  break;
        case ACT_SPD_DEC_FAST:  cluster_model_adjust_speed(-5); break;
        case ACT_SPD_INC_FAST:  cluster_model_adjust_speed(5);  break;
        case ACT_BATT_DEC:      cluster_model_adjust_battery(-5); break;
        case ACT_BATT_INC:      cluster_model_adjust_battery(5);  break;
        case ACT_MODE_CYCLE:    cluster_model_cycle_ride_mode();  break;
        case ACT_LIGHT_CYCLE:   cluster_model_cycle_light_mode(); break;
        case ACT_READY_TOGGLE:  cluster_model_toggle_ready();     break;
        case ACT_REGEN_TOGGLE:  cluster_model_toggle_regen();     break;
        case ACT_TURN_LEFT:     cluster_model_toggle_turn_left(); break;
        case ACT_TURN_RIGHT:    cluster_model_toggle_turn_right(); break;
        case ACT_HAZARD:        cluster_model_toggle_hazard();    break;
        case ACT_UNIT_TOGGLE:   cluster_model_toggle_speed_unit(); break;
        case ACT_RESET_TRIP:    cluster_model_reset_trip();       break;
        case ACT_RESET_ALL:     cluster_model_reset_gauges();     break;

        case ACT_OPEN_MENU:
            hide_all_overlays();
            lv_obj_clear_flag(s_ov_menu, LV_OBJ_FLAG_HIDDEN);
            break;
        case ACT_OPEN_SETTINGS:
            hide_all_overlays();
            lv_obj_clear_flag(s_ov_settings, LV_OBJ_FLAG_HIDDEN);
            break;
        case ACT_OPEN_TRIP:
            hide_all_overlays();
            lv_obj_clear_flag(s_ov_trip, LV_OBJ_FLAG_HIDDEN);
            break;
        case ACT_OPEN_RIDER:
            hide_all_overlays();
            if (guider_ui.Rider_screen != NULL)
            {
                lv_scr_load(guider_ui.Rider_screen);
            }
            return;
        case ACT_CLOSE_OVERLAY:
            hide_all_overlays();
            break;
        default:
            break;
    }

    cluster_view_render();
}

static lv_obj_t *make_button(lv_obj_t *parent, const char *text, const lv_font_t *font,
                             lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h,
                             lv_color_t bg, lv_color_t text_color, ui_action_t action,
                             lv_obj_t **out_label)
{
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_size(btn, w, h);
    lv_obj_set_style_bg_color(btn, bg, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn, CLR_BTN_PRESSED, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(btn, CLR_BORDER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(btn, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(btn, 12, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(btn, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(btn, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(btn, ui_event_cb, LV_EVENT_CLICKED, (void *)(intptr_t)action);

    lv_obj_t *lbl = lv_label_create(btn);
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_font(lbl, font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(lbl, text_color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_center(lbl);
    lv_obj_clear_flag(lbl, LV_OBJ_FLAG_CLICKABLE);

    if (out_label != NULL)
    {
        *out_label = lbl;
    }
    return btn;
}

static lv_obj_t *make_overlay(lv_obj_t *parent, lv_coord_t card_w, lv_coord_t card_h,
                              const char *title)
{
    lv_obj_t *overlay = lv_obj_create(parent);
    lv_obj_set_pos(overlay, 0, 0);
    lv_obj_set_size(overlay, 800, 480);
    lv_obj_set_style_bg_color(overlay, lv_color_black(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(overlay, LV_OPA_70, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(overlay, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(overlay, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(overlay, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(overlay, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *card = lv_obj_create(overlay);
    lv_obj_set_size(card, card_w, card_h);
    lv_obj_center(card);
    style_card(card, CLR_CARD, CLR_CITY, 18);
    lv_obj_set_style_border_width(card, 2, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *hdr = make_label(card, title, &lv_font_Alatsi_Regular_20, CLR_TEXT_MAIN, 0, 18);
    lv_obj_set_width(hdr, card_w);
    lv_obj_set_style_text_align(hdr, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_add_flag(overlay, LV_OBJ_FLAG_HIDDEN);
    return overlay;
}

static void update_blink_visuals(void)
{
    const cluster_data_t *d = cluster_model_get();

    const bool left_lit = s_blink_on && (d->turn_left || d->hazard);
    const bool right_lit = s_blink_on && (d->turn_right || d->hazard);
    const bool haz_lit = s_blink_on && d->hazard;

    if (s_btn_left != NULL)
    {
        lv_obj_set_style_bg_color(s_btn_left, left_lit ? CLR_ECO : CLR_CARD,
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(s_btn_left, (d->turn_left || d->hazard) ? CLR_ECO : CLR_BORDER,
                                      LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (s_btn_right != NULL)
    {
        lv_obj_set_style_bg_color(s_btn_right, right_lit ? CLR_ECO : CLR_CARD,
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(s_btn_right, (d->turn_right || d->hazard) ? CLR_ECO : CLR_BORDER,
                                      LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (s_btn_hazard != NULL)
    {
        lv_obj_set_style_bg_color(s_btn_hazard, haz_lit ? CLR_DANGER : CLR_BTN_DARK,
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(s_btn_hazard, d->hazard ? CLR_DANGER : CLR_BORDER,
                                      LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

static lv_timer_t *s_clock_timer = NULL;
static uint8_t s_last_clock_hour = 0xFFU;
static uint8_t s_last_clock_min  = 0xFFU;

static void update_topbar_info(void)
{
    if (s_lbl_topbar_info == NULL)
    {
        return;
    }

    const cluster_data_t *d = cluster_model_get();
    const char *m_name = cluster_model_mode_name(d->ride_mode);
    char buf[40];
    (void)snprintf(buf, sizeof(buf), "EV SCOOTER  |  %s  |  %02u:%02u",
                   d->ready_to_ride ? m_name : "PARKED",
                   (unsigned int)draw_RtcTime.hours,
                   (unsigned int)draw_RtcTime.minutes);
    lv_label_set_text(s_lbl_topbar_info, buf);
    s_last_clock_hour = draw_RtcTime.hours;
    s_last_clock_min  = draw_RtcTime.minutes;
}

static void clock_timer_cb(lv_timer_t *timer)
{
    (void)timer;
    draw_RTC_Animate();
    if ((draw_RtcTime.hours != s_last_clock_hour) || (draw_RtcTime.minutes != s_last_clock_min))
    {
        update_topbar_info();
    }
}

static void blink_timer_cb(lv_timer_t *timer)
{
    (void)timer;
    s_blink_on = !s_blink_on;
    update_blink_visuals();
}

static void build_overlays(void)
{
    /* 1. MENU overlay */
    s_ov_menu = make_overlay(s_screen, 360, 344, "SCOOTER MENU");
    lv_obj_t *menu_card = lv_obj_get_child(s_ov_menu, 0);
    make_button(menu_card, "DASHBOARD", &lv_font_Alatsi_Regular_16, 30, 62, 300, 48,
                CLR_CITY, CLR_BG, ACT_CLOSE_OVERLAY, NULL);
    make_button(menu_card, "TRIP & STATS", &lv_font_Alatsi_Regular_16, 30, 118, 300, 48,
                CLR_BTN_DARK, CLR_TEXT_MAIN, ACT_OPEN_TRIP, NULL);
    make_button(menu_card, "RIDER PROFILE", &lv_font_Alatsi_Regular_16, 30, 174, 300, 48,
                CLR_BTN_DARK, CLR_TEXT_MAIN, ACT_OPEN_RIDER, NULL);
    make_button(menu_card, "SETTINGS", &lv_font_Alatsi_Regular_16, 30, 230, 300, 48,
                CLR_BTN_DARK, CLR_TEXT_MAIN, ACT_OPEN_SETTINGS, NULL);
    make_button(menu_card, "CLOSE", &lv_font_Alatsi_Regular_16, 30, 286, 300, 44,
                CLR_CARD, CLR_TEXT_MUTED, ACT_CLOSE_OVERLAY, NULL);

    /* 2. SETTINGS overlay */
    s_ov_settings = make_overlay(s_screen, 380, 344, "SETTINGS");
    lv_obj_t *set_card = lv_obj_get_child(s_ov_settings, 0);
    make_button(set_card, "UNIT: km/h", &lv_font_Alatsi_Regular_16, 30, 62, 320, 48,
                CLR_BTN_DARK, CLR_TEXT_MAIN, ACT_UNIT_TOGGLE, &s_lbl_set_unit);
    make_button(set_card, "REGEN: ON", &lv_font_Alatsi_Regular_16, 30, 118, 320, 48,
                CLR_BTN_DARK, CLR_TEXT_MAIN, ACT_REGEN_TOGGLE, &s_lbl_set_regen);
    make_button(set_card, "STATUS: READY", &lv_font_Alatsi_Regular_16, 30, 174, 320, 48,
                CLR_BTN_DARK, CLR_TEXT_MAIN, ACT_READY_TOGGLE, &s_lbl_set_ready);
    make_button(set_card, "RESET DEFAULTS", &lv_font_Alatsi_Regular_16, 30, 230, 320, 48,
                CLR_DANGER, CLR_TEXT_MAIN, ACT_RESET_ALL, NULL);
    make_button(set_card, "CLOSE", &lv_font_Alatsi_Regular_16, 30, 286, 320, 44,
                CLR_CARD, CLR_TEXT_MUTED, ACT_CLOSE_OVERLAY, NULL);

    /* 3. TRIP & STATS overlay */
    s_ov_trip = make_overlay(s_screen, 420, 336, "TRIP & BATTERY STATS");
    lv_obj_t *trip_card = lv_obj_get_child(s_ov_trip, 0);

    make_label(trip_card, "ODOMETER", &lv_font_Alatsi_Regular_14, CLR_TEXT_MUTED, 32, 66);
    s_lbl_trip_odo = make_label(trip_card, "1248.6 km", &lv_font_Alatsi_Regular_18, CLR_TEXT_MAIN, 240, 62);

    make_label(trip_card, "TRIP A", &lv_font_Alatsi_Regular_14, CLR_TEXT_MUTED, 32, 102);
    s_lbl_trip_a = make_label(trip_card, "18.4 km", &lv_font_Alatsi_Regular_18, CLR_TEXT_MAIN, 240, 98);

    make_label(trip_card, "EST. RANGE", &lv_font_Alatsi_Regular_14, CLR_TEXT_MUTED, 32, 138);
    s_lbl_trip_range = make_label(trip_card, "71 km", &lv_font_Alatsi_Regular_18, CLR_ECO, 240, 134);

    make_label(trip_card, "BATTERY", &lv_font_Alatsi_Regular_14, CLR_TEXT_MUTED, 32, 174);
    s_lbl_trip_batt = make_label(trip_card, "84%", &lv_font_Alatsi_Regular_18, CLR_ECO, 240, 170);

    make_label(trip_card, "MOTOR TEMP", &lv_font_Alatsi_Regular_14, CLR_TEXT_MUTED, 32, 210);
    s_lbl_trip_temp = make_label(trip_card, "43 C", &lv_font_Alatsi_Regular_18, CLR_TEXT_MAIN, 240, 206);

    make_label(trip_card, "POWER DRAW", &lv_font_Alatsi_Regular_14, CLR_TEXT_MUTED, 32, 246);
    s_lbl_trip_pwr = make_label(trip_card, "2.7 kW", &lv_font_Alatsi_Regular_18, CLR_CITY, 240, 242);

    make_button(trip_card, "RESET TRIP A", &lv_font_Alatsi_Regular_15, 32, 282, 170, 42,
                CLR_BTN_DARK, CLR_WARN, ACT_RESET_TRIP, NULL);
    make_button(trip_card, "CLOSE", &lv_font_Alatsi_Regular_15, 218, 282, 170, 42,
                CLR_CITY, CLR_BG, ACT_CLOSE_OVERLAY, NULL);
}

void cluster_view_create(void)
{
    if (s_screen != NULL)
    {
        return;
    }

    s_screen = lv_obj_create(NULL);
    lv_obj_set_size(s_screen, 800, 480);
    lv_obj_set_style_bg_color(s_screen, CLR_BG, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(s_screen, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(s_screen, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(s_screen, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(s_screen, LV_OBJ_FLAG_SCROLLABLE);

    /* ---------- TOP STATUS BAR ---------- */
    s_btn_left = make_button(s_screen, "<< L", &lv_font_Alatsi_Regular_16,
                             18, 12, 82, 44, CLR_CARD, CLR_TEXT_MAIN, ACT_TURN_LEFT, NULL);
    s_btn_ready = make_button(s_screen, "READY", &lv_font_Alatsi_Regular_15,
                              110, 12, 114, 44, CLR_ECO, CLR_BG, ACT_READY_TOGGLE, &s_lbl_ready);

    lv_obj_t *top_mid = lv_obj_create(s_screen);
    lv_obj_set_pos(top_mid, 236, 12);
    lv_obj_set_size(top_mid, 328, 44);
    style_card(top_mid, CLR_CARD, CLR_BORDER, 12);
    s_lbl_topbar_info = make_label(top_mid, "EV SCOOTER  |  --:--",
                                   &lv_font_Alatsi_Regular_16, CLR_TEXT_MAIN, 0, 0);
    lv_obj_center(s_lbl_topbar_info);

    s_btn_regen = make_button(s_screen, "REGEN ON", &lv_font_Alatsi_Regular_14,
                              576, 12, 114, 44, CLR_CARD, CLR_ECO, ACT_REGEN_TOGGLE, &s_lbl_regen);
    s_btn_right = make_button(s_screen, "R >>", &lv_font_Alatsi_Regular_16,
                              700, 12, 82, 44, CLR_CARD, CLR_TEXT_MAIN, ACT_TURN_RIGHT, NULL);

    /* ---------- LEFT CARD: BATTERY & RANGE ---------- */
    lv_obj_t *left_card = lv_obj_create(s_screen);
    lv_obj_set_pos(left_card, 18, 72);
    lv_obj_set_size(left_card, 206, 294);
    style_card(left_card, CLR_CARD, CLR_BORDER, 18);

    make_label(left_card, "BATTERY", &lv_font_Alatsi_Regular_14, CLR_TEXT_MUTED, 18, 14);

    /* Minimal geometric battery icon */
    lv_obj_t *batt_body = lv_obj_create(left_card);
    lv_obj_set_pos(batt_body, 150, 14);
    lv_obj_set_size(batt_body, 34, 18);
    style_card(batt_body, CLR_BG, CLR_TEXT_MUTED, 3);
    lv_obj_set_style_border_width(batt_body, 2, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *batt_cap = lv_obj_create(left_card);
    lv_obj_set_pos(batt_cap, 185, 19);
    lv_obj_set_size(batt_cap, 4, 8);
    style_card(batt_cap, CLR_TEXT_MUTED, CLR_TEXT_MUTED, 1);

    s_batt_fill = lv_obj_create(batt_body);
    lv_obj_set_pos(s_batt_fill, 2, 2);
    lv_obj_set_size(s_batt_fill, 22, 10);
    style_card(s_batt_fill, CLR_ECO, CLR_ECO, 1);
    lv_obj_set_style_border_width(s_batt_fill, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

    s_lbl_batt_pct = make_label(left_card, "84%", &lv_font_Alatsi_Regular_60, CLR_TEXT_MAIN, 18, 38);

    s_bar_batt = lv_bar_create(left_card);
    lv_obj_set_pos(s_bar_batt, 18, 114);
    lv_obj_set_size(s_bar_batt, 170, 14);
    lv_bar_set_range(s_bar_batt, 0, 100);
    lv_obj_set_style_bg_color(s_bar_batt, CLR_TRACK, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(s_bar_batt, 7, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(s_bar_batt, CLR_ECO, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(s_bar_batt, 7, LV_PART_INDICATOR | LV_STATE_DEFAULT);

    make_label(left_card, "EST. RANGE", &lv_font_Alatsi_Regular_14, CLR_TEXT_MUTED, 18, 146);
    s_lbl_range_val = make_label(left_card, "71 km", &lv_font_Alatsi_Regular_22, CLR_ECO, 18, 168);

    /* Demo battery adjust buttons */
    make_label(left_card, "SIMULATE CHARGE", &lv_font_Alatsi_Regular_12, CLR_TEXT_MUTED, 18, 212);
    make_button(left_card, "BAT -", &lv_font_Alatsi_Regular_14, 16, 234, 82, 42,
                CLR_BTN_DARK, CLR_TEXT_MAIN, ACT_BATT_DEC, NULL);
    make_button(left_card, "BAT +", &lv_font_Alatsi_Regular_14, 108, 234, 82, 42,
                CLR_BTN_DARK, CLR_ECO, ACT_BATT_INC, NULL);

    /* ---------- CENTER HERO SPEEDOMETER ---------- */
    lv_obj_t *center_box = lv_obj_create(s_screen);
    lv_obj_set_pos(center_box, 240, 64);
    lv_obj_set_size(center_box, 320, 310);
    lv_obj_set_style_bg_opa(center_box, LV_OPA_TRANSP, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(center_box, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(center_box, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(center_box, LV_OBJ_FLAG_SCROLLABLE);

    /* Outer speed arc */
    s_arc_speed = lv_arc_create(center_box);
    lv_obj_set_size(s_arc_speed, 294, 294);
    lv_obj_center(s_arc_speed);
    lv_arc_set_rotation(s_arc_speed, 150);
    lv_arc_set_bg_angles(s_arc_speed, 0, 240);
    lv_arc_set_range(s_arc_speed, 0, 110);
    lv_arc_set_value(s_arc_speed, 42);
    lv_obj_remove_style(s_arc_speed, NULL, LV_PART_KNOB);
    lv_obj_clear_flag(s_arc_speed, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(s_arc_speed, 18, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_color(s_arc_speed, CLR_TRACK, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_rounded(s_arc_speed, true, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_width(s_arc_speed, 18, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_color(s_arc_speed, CLR_CITY, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_rounded(s_arc_speed, true, LV_PART_INDICATOR | LV_STATE_DEFAULT);

    /* Inner power ring */
    s_arc_power = lv_arc_create(center_box);
    lv_obj_set_size(s_arc_power, 244, 244);
    lv_obj_center(s_arc_power);
    lv_arc_set_rotation(s_arc_power, 150);
    lv_arc_set_bg_angles(s_arc_power, 0, 240);
    lv_arc_set_range(s_arc_power, 0, 110);
    lv_arc_set_value(s_arc_power, 27);
    lv_obj_remove_style(s_arc_power, NULL, LV_PART_KNOB);
    lv_obj_clear_flag(s_arc_power, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(s_arc_power, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_color(s_arc_power, lv_color_hex(0x131E2E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_rounded(s_arc_power, true, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_width(s_arc_power, 6, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_color(s_arc_power, CLR_ECO, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_rounded(s_arc_power, true, LV_PART_INDICATOR | LV_STATE_DEFAULT);

    /* Big hero speed number */
    s_lbl_speed = make_label(center_box, "42", &lv_font_RussoOne_Regular_100, CLR_TEXT_MAIN, 0, 0);
    lv_obj_align(s_lbl_speed, LV_ALIGN_CENTER, 0, -16);

    s_lbl_speed_unit = make_label(center_box, "km/h", &lv_font_Alatsi_Regular_18, CLR_TEXT_MUTED, 0, 0);
    lv_obj_align(s_lbl_speed_unit, LV_ALIGN_CENTER, 0, 42);

    /* Mode pill inside lower arc gap */
    s_pill_mode = lv_obj_create(center_box);
    lv_obj_set_size(s_pill_mode, 110, 32);
    lv_obj_align(s_pill_mode, LV_ALIGN_BOTTOM_MID, 0, -34);
    style_card(s_pill_mode, CLR_CITY, CLR_CITY, 16);
    s_lbl_mode_badge = make_label(s_pill_mode, "CITY", &lv_font_Alatsi_Regular_16, CLR_BG, 0, 0);
    lv_obj_center(s_lbl_mode_badge);

    s_lbl_mode_cap = make_label(center_box, "MAX 75 km/h", &lv_font_Alatsi_Regular_12,
                                CLR_TEXT_MUTED, 0, 0);
    lv_obj_align(s_lbl_mode_cap, LV_ALIGN_BOTTOM_MID, 0, -10);

    /* ---------- RIGHT CARD: POWER & TELEMETRY ---------- */
    lv_obj_t *right_card = lv_obj_create(s_screen);
    lv_obj_set_pos(right_card, 576, 72);
    lv_obj_set_size(right_card, 206, 294);
    style_card(right_card, CLR_CARD, CLR_BORDER, 18);

    make_label(right_card, "POWER & MOTOR", &lv_font_Alatsi_Regular_14, CLR_TEXT_MUTED, 18, 14);
    s_lbl_power_val = make_label(right_card, "2.7 kW", &lv_font_Alatsi_Regular_22, CLR_CITY, 18, 36);

    s_bar_power = lv_bar_create(right_card);
    lv_obj_set_pos(s_bar_power, 18, 68);
    lv_obj_set_size(s_bar_power, 170, 12);
    lv_bar_set_range(s_bar_power, 0, 110);
    lv_obj_set_style_bg_color(s_bar_power, CLR_TRACK, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(s_bar_power, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(s_bar_power, CLR_CITY, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(s_bar_power, 6, LV_PART_INDICATOR | LV_STATE_DEFAULT);

    make_label(right_card, "TEMP", &lv_font_Alatsi_Regular_12, CLR_TEXT_MUTED, 18, 96);
    s_lbl_temp_val = make_label(right_card, "43 C", &lv_font_Alatsi_Regular_16, CLR_TEXT_MAIN, 112, 93);

    make_label(right_card, "ODO", &lv_font_Alatsi_Regular_12, CLR_TEXT_MUTED, 18, 126);
    s_lbl_odo_val = make_label(right_card, "1248.6 km", &lv_font_Alatsi_Regular_15, CLR_TEXT_MAIN, 100, 124);

    make_label(right_card, "TRIP A", &lv_font_Alatsi_Regular_12, CLR_TEXT_MUTED, 18, 154);
    s_lbl_trip_val = make_label(right_card, "18.4 km", &lv_font_Alatsi_Regular_15, CLR_TEXT_MAIN, 112, 152);

    make_label(right_card, "LIGHTS", &lv_font_Alatsi_Regular_12, CLR_TEXT_MUTED, 18, 182);
    s_lbl_light_badge = make_label(right_card, "LOW", &lv_font_Alatsi_Regular_15, CLR_WARN, 112, 180);

    make_label(right_card, "QUICK THROTTLE", &lv_font_Alatsi_Regular_12, CLR_TEXT_MUTED, 18, 212);
    make_button(right_card, "SPD -5", &lv_font_Alatsi_Regular_14, 16, 234, 82, 42,
                CLR_BTN_DARK, CLR_TEXT_MAIN, ACT_SPD_DEC_FAST, NULL);
    make_button(right_card, "SPD +5", &lv_font_Alatsi_Regular_14, 108, 234, 82, 42,
                CLR_BTN_DARK, CLR_CITY, ACT_SPD_INC_FAST, NULL);

    /* ---------- BOTTOM BUTTON DOCK ---------- */
    lv_obj_t *dock = lv_obj_create(s_screen);
    lv_obj_set_pos(dock, 18, 384);
    lv_obj_set_size(dock, 764, 80);
    style_card(dock, CLR_DOCK, CLR_BORDER, 16);

    make_button(dock, "SPD -", &lv_font_Alatsi_Regular_16, 10, 10, 94, 60,
                CLR_BTN_DARK, CLR_TEXT_MAIN, ACT_SPD_DEC, NULL);
    s_btn_spd_inc = make_button(dock, "SPD +", &lv_font_Alatsi_Regular_16, 112, 10, 94, 60,
                                CLR_CITY, CLR_BG, ACT_SPD_INC, NULL);
    s_btn_mode = make_button(dock, "MODE: CITY", &lv_font_Alatsi_Regular_15, 214, 10, 116, 60,
                             CLR_CARD, CLR_CITY, ACT_MODE_CYCLE, &s_lbl_mode_btn);
    s_btn_lights = make_button(dock, "LIGHTS: LOW", &lv_font_Alatsi_Regular_14, 338, 10, 98, 60,
                               CLR_BTN_DARK, CLR_WARN, ACT_LIGHT_CYCLE, &s_lbl_lights_btn);
    s_btn_hazard = make_button(dock, "HAZARD", &lv_font_Alatsi_Regular_14, 444, 10, 98, 60,
                               CLR_BTN_DARK, CLR_TEXT_MAIN, ACT_HAZARD, NULL);
    make_button(dock, "TRIP", &lv_font_Alatsi_Regular_16, 550, 10, 94, 60,
                CLR_BTN_DARK, CLR_TEXT_MAIN, ACT_OPEN_TRIP, NULL);
    make_button(dock, "MENU", &lv_font_Alatsi_Regular_16, 652, 10, 102, 60,
                CLR_BTN_DARK, CLR_TEXT_MAIN, ACT_OPEN_MENU, NULL);

    build_overlays();

    s_blink_timer = lv_timer_create(blink_timer_cb, 450U, NULL);
    if (s_clock_timer == NULL)
    {
        s_clock_timer = lv_timer_create(clock_timer_cb, 1000U, NULL);
    }
    cluster_view_render();
}

lv_obj_t *cluster_view_get_screen(void)
{
    if (s_screen == NULL)
    {
        cluster_view_create();
    }
    return s_screen;
}

void cluster_view_show_dashboard(void)
{
    hide_all_overlays();
    if (s_screen != NULL)
    {
        lv_scr_load(s_screen);
    }
    cluster_view_render();
}

void cluster_view_render(void)
{
    const cluster_data_t *d = cluster_model_get();
    char buf[32];

    uint16_t disp_speed = d->speed_kph;
    uint16_t disp_range = d->range_km;
    uint16_t disp_max = cluster_model_mode_max_speed_kph(d->ride_mode);
    uint32_t disp_odo = d->odometer_dkm;
    uint32_t disp_trip = d->trip_dkm;
    const char *unit_str = d->speed_in_mph ? "mph" : "km/h";
    const char *dist_unit = d->speed_in_mph ? "mi" : "km";

    if (d->speed_in_mph)
    {
        disp_speed = (uint16_t)(((uint32_t)d->speed_kph * 621U + 500U) / 1000U);
        disp_range = (uint16_t)(((uint32_t)d->range_km * 621U + 500U) / 1000U);
        disp_max = (uint16_t)(((uint32_t)disp_max * 621U + 500U) / 1000U);
        disp_odo = (d->odometer_dkm * 621U + 500U) / 1000U;
        disp_trip = (d->trip_dkm * 621U + 500U) / 1000U;
    }

    /* Keep legacy screen labels in sync if present */
    if (guider_ui.screen_Speed_Label != NULL)
    {
        (void)snprintf(buf, sizeof(buf), "%u", (unsigned int)disp_speed);
        lv_label_set_text(guider_ui.screen_Speed_Label, buf);
    }

    if (s_screen == NULL)
    {
        return;
    }

    const lv_color_t m_clr = mode_color(d->ride_mode);
    const lv_color_t b_clr = battery_color(d->battery_percent);
    const char *m_name = cluster_model_mode_name(d->ride_mode);
    const char *l_name = cluster_model_light_name(d->light_mode);

    /* Top bar */
    lv_label_set_text(s_lbl_ready, d->ready_to_ride ? "READY" : "PARK");
    lv_obj_set_style_bg_color(s_btn_ready, d->ready_to_ride ? CLR_ECO : CLR_WARN,
                              LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(s_lbl_ready, CLR_BG, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_label_set_text(s_lbl_regen, d->regen_enabled ? "REGEN ON" : "REGEN OFF");
    lv_obj_set_style_border_color(s_btn_regen, d->regen_enabled ? CLR_ECO : CLR_BORDER,
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(s_lbl_regen, d->regen_enabled ? CLR_ECO : CLR_TEXT_MUTED,
                                LV_PART_MAIN | LV_STATE_DEFAULT);

    update_topbar_info();

    /* Center speedometer */
    (void)snprintf(buf, sizeof(buf), "%u", (unsigned int)disp_speed);
    lv_label_set_text(s_lbl_speed, buf);
    lv_label_set_text(s_lbl_speed_unit, unit_str);

    lv_label_set_text(s_lbl_mode_badge, d->ready_to_ride ? m_name : "PARK");
    lv_obj_set_style_bg_color(s_pill_mode, d->ready_to_ride ? m_clr : CLR_WARN,
                              LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(s_pill_mode, d->ready_to_ride ? m_clr : CLR_WARN,
                                  LV_PART_MAIN | LV_STATE_DEFAULT);

    (void)snprintf(buf, sizeof(buf), "MAX %u %s", (unsigned int)disp_max, unit_str);
    lv_label_set_text(s_lbl_mode_cap, buf);

    lv_obj_set_style_arc_color(s_arc_speed, d->ready_to_ride ? m_clr : CLR_WARN,
                               LV_PART_INDICATOR | LV_STATE_DEFAULT);
    cluster_animation_animate_arc(s_arc_speed, (int16_t)d->speed_kph, 180U);

    int16_t abs_pwr = (d->power_dw < 0) ? (int16_t)(-d->power_dw) : d->power_dw;
    lv_color_t pwr_clr = (d->power_dw < 0) ? CLR_ECO : m_clr;
    lv_obj_set_style_arc_color(s_arc_power, pwr_clr, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    cluster_animation_animate_arc(s_arc_power, abs_pwr, 180U);

    /* Left battery card */
    (void)snprintf(buf, sizeof(buf), "%u%%", (unsigned int)d->battery_percent);
    lv_label_set_text(s_lbl_batt_pct, buf);
    lv_bar_set_value(s_bar_batt, (int32_t)d->battery_percent, LV_ANIM_ON);
    lv_obj_set_style_bg_color(s_bar_batt, b_clr, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(s_batt_fill, b_clr, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_coord_t fill_w = (lv_coord_t)((26U * d->battery_percent + 50U) / 100U);
    if (fill_w < 2) fill_w = 2;
    lv_obj_set_width(s_batt_fill, fill_w);

    (void)snprintf(buf, sizeof(buf), "%u %s", (unsigned int)disp_range, dist_unit);
    lv_label_set_text(s_lbl_range_val, buf);
    lv_obj_set_style_text_color(s_lbl_range_val, b_clr, LV_PART_MAIN | LV_STATE_DEFAULT);

    /* Right power & telemetry card */
    if (d->power_dw < 0)
    {
        int16_t ap = (int16_t)(-d->power_dw);
        (void)snprintf(buf, sizeof(buf), "-%d.%d kW", ap / 10, ap % 10);
    }
    else
    {
        (void)snprintf(buf, sizeof(buf), "%d.%d kW", d->power_dw / 10, d->power_dw % 10);
    }
    lv_label_set_text(s_lbl_power_val, buf);
    lv_obj_set_style_text_color(s_lbl_power_val, pwr_clr, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_bar_set_value(s_bar_power, abs_pwr, LV_ANIM_ON);
    lv_obj_set_style_bg_color(s_bar_power, pwr_clr, LV_PART_INDICATOR | LV_STATE_DEFAULT);

    (void)snprintf(buf, sizeof(buf), "%d C", (int)d->engine_temp_c);
    lv_label_set_text(s_lbl_temp_val, buf);
    lv_obj_set_style_text_color(s_lbl_temp_val,
                                (d->engine_temp_c >= 65) ? CLR_DANGER :
                                (d->engine_temp_c >= 52) ? CLR_WARN : CLR_TEXT_MAIN,
                                LV_PART_MAIN | LV_STATE_DEFAULT);

    (void)snprintf(buf, sizeof(buf), "%lu.%lu %s",
                   (unsigned long)(disp_odo / 10U),
                   (unsigned long)(disp_odo % 10U),
                   dist_unit);
    lv_label_set_text(s_lbl_odo_val, buf);

    (void)snprintf(buf, sizeof(buf), "%lu.%lu %s",
                   (unsigned long)(disp_trip / 10U),
                   (unsigned long)(disp_trip % 10U),
                   dist_unit);
    lv_label_set_text(s_lbl_trip_val, buf);

    lv_label_set_text(s_lbl_light_badge, l_name);
    lv_obj_set_style_text_color(s_lbl_light_badge,
                                (d->light_mode == LIGHT_HIGH) ? CLR_CITY :
                                (d->light_mode == LIGHT_LOW) ? CLR_WARN : CLR_TEXT_MUTED,
                                LV_PART_MAIN | LV_STATE_DEFAULT);

    /* Bottom dock buttons */
    lv_obj_set_style_bg_color(s_btn_spd_inc, d->ready_to_ride ? m_clr : CLR_BTN_DARK,
                              LV_PART_MAIN | LV_STATE_DEFAULT);

    (void)snprintf(buf, sizeof(buf), "MODE: %s", m_name);
    lv_label_set_text(s_lbl_mode_btn, buf);
    lv_obj_set_style_border_color(s_btn_mode, m_clr, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(s_lbl_mode_btn, m_clr, LV_PART_MAIN | LV_STATE_DEFAULT);

    (void)snprintf(buf, sizeof(buf), "LIGHT: %s", l_name);
    lv_label_set_text(s_lbl_lights_btn, buf);
    lv_obj_set_style_border_color(s_btn_lights,
                                  (d->light_mode == LIGHT_HIGH) ? CLR_CITY :
                                  (d->light_mode == LIGHT_LOW) ? CLR_WARN : CLR_BORDER,
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(s_lbl_lights_btn,
                                (d->light_mode == LIGHT_HIGH) ? CLR_CITY :
                                (d->light_mode == LIGHT_LOW) ? CLR_WARN : CLR_TEXT_MUTED,
                                LV_PART_MAIN | LV_STATE_DEFAULT);

    /* Settings overlay dynamic labels */
    lv_label_set_text(s_lbl_set_unit, d->speed_in_mph ? "UNIT: mph" : "UNIT: km/h");
    lv_label_set_text(s_lbl_set_regen, d->regen_enabled ? "REGEN: ON" : "REGEN: OFF");
    lv_label_set_text(s_lbl_set_ready, d->ready_to_ride ? "STATUS: READY" : "STATUS: PARK");

    /* Trip overlay dynamic labels */
    (void)snprintf(buf, sizeof(buf), "%lu.%lu %s",
                   (unsigned long)(disp_odo / 10U),
                   (unsigned long)(disp_odo % 10U), dist_unit);
    lv_label_set_text(s_lbl_trip_odo, buf);

    (void)snprintf(buf, sizeof(buf), "%lu.%lu %s",
                   (unsigned long)(disp_trip / 10U),
                   (unsigned long)(disp_trip % 10U), dist_unit);
    lv_label_set_text(s_lbl_trip_a, buf);

    (void)snprintf(buf, sizeof(buf), "%u %s", (unsigned int)disp_range, dist_unit);
    lv_label_set_text(s_lbl_trip_range, buf);

    (void)snprintf(buf, sizeof(buf), "%u%%", (unsigned int)d->battery_percent);
    lv_label_set_text(s_lbl_trip_batt, buf);

    (void)snprintf(buf, sizeof(buf), "%d C", (int)d->engine_temp_c);
    lv_label_set_text(s_lbl_trip_temp, buf);

    if (d->power_dw < 0)
    {
        int16_t ap = (int16_t)(-d->power_dw);
        (void)snprintf(buf, sizeof(buf), "-%d.%d kW", ap / 10, ap % 10);
    }
    else
    {
        (void)snprintf(buf, sizeof(buf), "%d.%d kW", d->power_dw / 10, d->power_dw % 10);
    }
    lv_label_set_text(s_lbl_trip_pwr, buf);

    update_blink_visuals();
}

static void rider_back_btn_cb(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED)
    {
        return;
    }
    cluster_view_show_dashboard();
}

void cluster_view_attach_rider_back_button(lv_obj_t *rider_container)
{
    if (rider_container == NULL)
    {
        return;
    }

    lv_obj_t *back_btn = lv_btn_create(rider_container);
    lv_obj_set_size(back_btn, 180, 48);
    lv_obj_set_pos(back_btn, 598, 412);
    lv_obj_set_style_radius(back_btn, 12, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0x00D4FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(back_btn, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(back_btn, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(back_btn, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(back_btn, rider_back_btn_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *label = lv_label_create(back_btn);
    lv_label_set_text(label, "BACK TO DASHBOARD");
    lv_obj_set_style_text_font(label, &lv_font_Alatsi_Regular_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0x080D15), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_center(label);
    lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);
}
