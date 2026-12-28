#ifndef CLUSTER_ANIMATION_H
#define CLUSTER_ANIMATION_H

#include <stdint.h>
#include "lvgl/lvgl.h"

void cluster_animation_set_rpm(uint16_t rpm);
void cluster_animation_animate_arc(lv_obj_t *arc, int16_t target_value, uint16_t duration_ms);

#endif
