#include "cluster_animation.h"
#include "gui_guider.h"

extern lv_ui guider_ui;

static void arc_exec_cb(void *object, int32_t value)
{
    lv_arc_set_value((lv_obj_t *)object, (int16_t)value);
}

void cluster_animation_animate_arc(lv_obj_t *arc, int16_t target_value, uint16_t duration_ms)
{
    if (arc == NULL)
    {
        return;
    }

    int16_t current = lv_arc_get_value(arc);
    if (current == target_value)
    {
        return;
    }

    lv_anim_t animation;
    lv_anim_init(&animation);
    lv_anim_set_var(&animation, arc);
    lv_anim_set_exec_cb(&animation, arc_exec_cb);
    lv_anim_set_values(&animation, current, target_value);
    lv_anim_set_time(&animation, duration_ms);
    lv_anim_set_path_cb(&animation, lv_anim_path_ease_out);
    lv_anim_start(&animation);
}

void cluster_animation_set_rpm(uint16_t rpm)
{
    if (guider_ui.screen_drawing_arc_indicator == NULL)
    {
        return;
    }
    const int16_t arc_value = (int16_t)(((uint32_t)rpm * 270U) / 18000U);
    cluster_animation_animate_arc(guider_ui.screen_drawing_arc_indicator, arc_value, 180U);
}
