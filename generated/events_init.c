/*
 * Copyright 2020 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "events_init.h"

void events_init(lv_ui *ui)
{
    (void)ui;
    /* Application UI creation and custom overlays are owned in source/cluster_view.c
     * and invoked from source/lvgl_guider.c so GUI Guider re-exports stay safe. */
}
