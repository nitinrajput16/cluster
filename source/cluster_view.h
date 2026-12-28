#ifndef CLUSTER_VIEW_H
#define CLUSTER_VIEW_H

#include "lvgl/lvgl.h"

void cluster_view_create(void);
lv_obj_t *cluster_view_get_screen(void);
void cluster_view_render(void);
void cluster_view_show_dashboard(void);
void cluster_view_attach_rider_back_button(lv_obj_t *rider_container);

#endif
