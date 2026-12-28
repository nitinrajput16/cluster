/*
 * Copyright 2020 NXP
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

//#include "FreeRTOS.h"
//#include "task.h"

#include <core/lv_obj_scroll.h>
#include "fsl_debug_console.h"
#include "lvgl_support.h"
#include "pin_mux.h"
#include "board.h"
#include "lvgl.h"
#include "gui_guider.h"
#include "events_init.h"
#include "custom.h"
#include "cluster_model.h"
#include "cluster_view.h"
#include "cluster_animation.h"


// Screen task
#include "Screen_Task.h"
#include "drawing_speed_RPM.h"

char drawing_speed[4];
char drawing_rpm[4];

//uint8_t drawing_speed_update;
uint8_t drawing_speed_val ;// = 0;
uint8_t drawing_speed_dir;

//uint8_t drawing_rpm_update;
uint8_t drawing_rpm_val; // = 0;
uint8_t drawing_rpm_dir;

uint8_t gear_value;
char gear_value_text[3];

extern volatile uint32_t drawing_screen_speed_rpm ;
extern volatile uint32_t drawing_screen_speed_rpm_inc_enable ;
volatile uint8_t drawing_speed_rpm_update_value;

extern volatile bool pitIsrFlag_drawing;

void convert_number_to_Text(uint16_t speed_val_local, char *text_ptr)
{

	text_ptr[0] = text_ptr[1] = text_ptr[2] = text_ptr[3] = 'a';

	if(speed_val_local > 99)
	{
	    // set text_ptr
		text_ptr[3] = '\0';
		text_ptr[2] = (speed_val_local % 10) + 0x30;
		text_ptr[1] = ((speed_val_local/10) % 10) + 0x30;
		text_ptr[0]  = ((speed_val_local/100) % 10) + 0x30;
	}
	else
	{
		// set text_ptr
		text_ptr[2] = '\0';
		text_ptr[0] = (speed_val_local / 10) + 0x30;
		text_ptr[1] = (speed_val_local % 10) + 0x30;
	}
}

void drawing_speed_update(void)
{
	uint16_t max_kph = cluster_model_mode_max_speed_kph(cluster_model_get()->ride_mode);
	drawing_speed_adjust(drawing_speed_dir == 0U ? 1 : -1);
	if (drawing_speed_val >= max_kph) drawing_speed_dir = 1U;
	else if (drawing_speed_val == 0U) drawing_speed_dir = 0U;
}

void drawing_rpm_update(void)
{
	drawing_rpm_adjust(drawing_rpm_dir == 0U ? 1 : -1);
	if (drawing_rpm_val >= 180U) drawing_rpm_dir = 1U;
	else if (drawing_rpm_val == 0U) drawing_rpm_dir = 0U;
}


//update speed on screen
void drawing_speed_rpm_update(void)
{
	//if(pitIsrFlag_drawing)
	if(drawing_screen_speed_rpm  >= 10)
	{

		drawing_speed_rpm_update_value++;

		if(drawing_speed_rpm_update_value == 2)
		{
			drawing_speed_update();
			drawing_rpm_update();
			drawing_speed_rpm_update_value = 0;
		}

		//pitIsrFlag_drawing = 0;
		drawing_screen_speed_rpm = 0;
	}

	// update gear
	if(pitIsrFlag_drawing)
	{
		gear_value_text[1] = '\0';
		if(gear_value == 0)
		{
			gear_value_text[0] = '1';
		}
		else if (gear_value == 1)
		{
			gear_value_text[0] = '2';
		}
		else if (gear_value == 2)
		{
			gear_value_text[0] = '3';
		}
		else if (gear_value == 3)
		{
			gear_value_text[0] = '4';
		}
		else if (gear_value == 4)
		{
			gear_value_text[0] = '5';
		}
		else if (gear_value == 5)
		{
			gear_value_text[0] = 'R';
		}


//		lv_label_set_text(guider_ui.screen_drawing_Date_Label_drawing, "june 24 2022");
		if (guider_ui.screen_drawing_Gear_value_label != NULL)
		{
			lv_label_set_text(guider_ui.screen_drawing_Gear_value_label, gear_value_text);
		}

		gear_value++;
		if(gear_value == 6)
		{
			gear_value = 0;
		}

		pitIsrFlag_drawing = 0;
	}


}

/* Manual gauge controls use km/h and hundreds of RPM. */
void drawing_speed_adjust(int8_t delta)
{
	cluster_model_adjust_speed(delta);
	drawing_speed_val = (uint8_t)cluster_model_get()->speed_kph;
	cluster_view_render();
}

void drawing_rpm_adjust(int8_t delta)
{
	cluster_model_adjust_rpm(delta);
	drawing_rpm_val = (uint8_t)(cluster_model_get()->engine_rpm / 100U);
	cluster_view_render();
	cluster_animation_set_rpm(cluster_model_get()->engine_rpm);
}
