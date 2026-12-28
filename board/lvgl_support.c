/*
 * Copyright 2019-2022 NXP
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "lvgl_support.h"
#include "lvgl.h"
#include <stdbool.h>
#if defined(SDK_OS_FREE_RTOS)
#include "FreeRTOS.h"
#include "semphr.h"
#endif
#include "board.h"

#include "fsl_gpio.h"
#include "fsl_cache.h"
#include "fsl_debug_console.h"

#include "fsl_gt911.h"

#if LV_USE_GPU_NXP_VG_LITE
#include "vg_lite.h"
#include "vglite_support.h"
#endif

#if LV_USE_GPU_NXP_PXP
#include "draw/nxp/pxp/lv_draw_pxp_blend.h"
#endif

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/* Map the fixed landscape cluster UI to the portrait MIPI panel framebuffer. */
#ifndef DEMO_USE_ROTATE
#if (DEMO_PANEL == DEMO_PANEL_RASPI_7INCH)
#define DEMO_USE_ROTATE 0
#else
#define DEMO_USE_ROTATE 1
#endif
#endif

/* Cache line size. */
#ifndef FSL_FEATURE_L2CACHE_LINESIZE_BYTE
#define FSL_FEATURE_L2CACHE_LINESIZE_BYTE 0
#endif
#ifndef FSL_FEATURE_L1DCACHE_LINESIZE_BYTE
#define FSL_FEATURE_L1DCACHE_LINESIZE_BYTE 0
#endif

#if (FSL_FEATURE_L2CACHE_LINESIZE_BYTE > FSL_FEATURE_L1DCACHE_LINESIZE_BYTE)
#define DEMO_CACHE_LINE_SIZE FSL_FEATURE_L2CACHE_LINESIZE_BYTE
#else
#define DEMO_CACHE_LINE_SIZE FSL_FEATURE_L1DCACHE_LINESIZE_BYTE
#endif

#if (DEMO_CACHE_LINE_SIZE > FRAME_BUFFER_ALIGN)
#define DEMO_FB_ALIGN DEMO_CACHE_LINE_SIZE
#else
#define DEMO_FB_ALIGN FRAME_BUFFER_ALIGN
#endif

#if (LV_ATTRIBUTE_MEM_ALIGN_SIZE > DEMO_FB_ALIGN)
#undef DEMO_FB_ALIGN
#define DEMO_FB_ALIGN LV_ATTRIBUTE_MEM_ALIGN_SIZE
#endif

#define DEMO_FB_SIZE \
    (((DEMO_BUFFER_WIDTH * DEMO_BUFFER_HEIGHT * LCD_FB_BYTE_PER_PIXEL) + DEMO_FB_ALIGN - 1) & ~(DEMO_FB_ALIGN - 1))

#if DEMO_USE_ROTATE
#define LVGL_BUFFER_WIDTH  800U
#define LVGL_BUFFER_HEIGHT 480U
#else
#define LVGL_BUFFER_WIDTH  DEMO_BUFFER_WIDTH
#define LVGL_BUFFER_HEIGHT DEMO_BUFFER_HEIGHT
#endif

#if __CORTEX_M == 4
#define DEMO_FLUSH_DCACHE() L1CACHE_CleanSystemCache()
#else
#define DEMO_FLUSH_DCACHE() SCB_CleanDCache()
#endif

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
static void DEMO_FlushDisplay(lv_disp_drv_t *disp_drv, const lv_area_t *area, lv_color_t *color_p);

#if (LV_USE_GPU_NXP_VG_LITE || LV_USE_GPU_NXP_PXP)
static void DEMO_CleanInvalidateCache(lv_disp_drv_t *disp_drv);
#endif

static bool DEMO_InitTouch(void);

static void DEMO_ReadTouch(lv_indev_drv_t *drv, lv_indev_data_t *data);

static void DEMO_BufferSwitchOffCallback(void *param, void *switchOffBuffer);

static void BOARD_PullMIPIPanelTouchResetPin(bool pullUp);

static void BOARD_ConfigMIPIPanelTouchIntPin(gt911_int_pin_mode_t mode);

static void DEMO_WaitBufferSwitchOff(void);

/*******************************************************************************
 * Variables
 ******************************************************************************/
SDK_ALIGN(static uint8_t s_frameBuffer[2][DEMO_FB_SIZE], DEMO_FB_ALIGN);
#if DEMO_USE_ROTATE
#define LVGL_DRAW_BUF_PIXELS (LVGL_BUFFER_WIDTH * LVGL_BUFFER_HEIGHT)
#define LVGL_DRAW_BUF_SIZE   (LVGL_DRAW_BUF_PIXELS * DEMO_BUFFER_BYTE_PER_PIXEL)
SDK_ALIGN(static uint8_t s_lvglBuffer[1][LVGL_DRAW_BUF_SIZE], DEMO_FB_ALIGN);
static uint16_t s_lutSourceX[DEMO_BUFFER_HEIGHT];
static uint16_t s_lutSourceY[DEMO_BUFFER_WIDTH];
static bool s_lutInitialized = false;
#endif

#if defined(SDK_OS_FREE_RTOS)
static SemaphoreHandle_t s_transferDone;
#else
static volatile bool s_transferDone;
#endif

#if DEMO_USE_ROTATE
/*
 * When rotate is used, LVGL stack draws in one buffer (s_lvglBuffer), and LCD
 * driver uses two buffers (s_frameBuffer) to remove tearing effect.
 */
static void *volatile s_inactiveFrameBuffer;
#endif

static gt911_handle_t s_touchHandle;
static const gt911_config_t s_touchConfig = {
    .I2C_SendFunc     = BOARD_MIPIPanelTouch_I2C_Send,
    .I2C_ReceiveFunc  = BOARD_MIPIPanelTouch_I2C_Receive,
    .pullResetPinFunc = BOARD_PullMIPIPanelTouchResetPin,
    .intPinFunc       = BOARD_ConfigMIPIPanelTouchIntPin,
    .timeDelayMsFunc  = VIDEO_DelayMs,
    .touchPointNum    = 1,
    .i2cAddrMode      = kGT911_I2cAddrMode0,
    .intTrigMode      = kGT911_IntRisingEdge,
};
static int s_touchResolutionX;
static int s_touchResolutionY;

/*******************************************************************************
 * Code
 ******************************************************************************/

void lv_port_pre_init(void)
{
}

void lv_port_disp_init(void)
{
    static lv_disp_draw_buf_t disp_buf;

    memset(s_frameBuffer, 0, sizeof(s_frameBuffer));
#if DEMO_USE_ROTATE
    memset(s_lvglBuffer, 0, sizeof(s_lvglBuffer));
    lv_disp_draw_buf_init(&disp_buf, s_lvglBuffer[0], NULL, LVGL_DRAW_BUF_PIXELS);
#else
    lv_disp_draw_buf_init(&disp_buf, s_frameBuffer[0], s_frameBuffer[1], DEMO_BUFFER_WIDTH * DEMO_BUFFER_HEIGHT);
#endif

    status_t status;
    dc_fb_info_t fbInfo;

#if LV_USE_GPU_NXP_VG_LITE
    /* Initialize GPU. */
    BOARD_PrepareVGLiteController();
#endif

    /*-------------------------
     * Initialize your display
     * -----------------------*/
    status = BOARD_PrepareDisplayController();
    if (kStatus_Success != status)
    {
        PRINTF("Display controller preparation failed: %d\r\n", status);
        assert(0);
    }

    status = g_dc.ops->init(&g_dc);
    if (kStatus_Success != status)
    {
        assert(0);
    }

    g_dc.ops->getLayerDefaultConfig(&g_dc, 0, &fbInfo);
    fbInfo.pixelFormat = DEMO_BUFFER_PIXEL_FORMAT;
    fbInfo.width       = DEMO_BUFFER_WIDTH;
    fbInfo.height      = DEMO_BUFFER_HEIGHT;
    fbInfo.startX      = DEMO_BUFFER_START_X;
    fbInfo.startY      = DEMO_BUFFER_START_Y;
    fbInfo.strideBytes = DEMO_BUFFER_STRIDE_BYTE;
    g_dc.ops->setLayerConfig(&g_dc, 0, &fbInfo);

    g_dc.ops->setCallback(&g_dc, 0, DEMO_BufferSwitchOffCallback, NULL);

#if defined(SDK_OS_FREE_RTOS)
    s_transferDone = xSemaphoreCreateBinary();
    if (NULL == s_transferDone)
    {
        PRINTF("Frame semaphore create failed\r\n");
        assert(0);
    }
#else
    s_transferDone = false;
#endif

#if DEMO_USE_ROTATE
    /* s_frameBuffer[1] is first shown in the panel, s_frameBuffer[0] is inactive. */
    s_inactiveFrameBuffer = (void *)s_frameBuffer[0];
#endif

    /* lvgl starts render in frame buffer 0, so show frame buffer 1 first. */
    g_dc.ops->setFrameBuffer(&g_dc, 0, (void *)s_frameBuffer[1]);

    /* Wait for frame buffer sent to display controller video memory. */
    if ((g_dc.ops->getProperty(&g_dc) & kDC_FB_ReserveFrameBuffer) == 0)
    {
        DEMO_WaitBufferSwitchOff();
    }

    g_dc.ops->enableLayer(&g_dc, 0);

    /*-----------------------------------
     * Register the display in LittlevGL
     *----------------------------------*/

    static lv_disp_drv_t disp_drv; /*Descriptor of a display driver*/
    lv_disp_drv_init(&disp_drv);   /*Basic initialization*/

    /*Set up the functions to access to your display*/

    /*Set the resolution of the display*/
    disp_drv.hor_res = LVGL_BUFFER_WIDTH;
    disp_drv.ver_res = LVGL_BUFFER_HEIGHT;

    /*Used to copy the buffer's content to the display*/
    disp_drv.flush_cb = DEMO_FlushDisplay;

#if (LV_USE_GPU_NXP_VG_LITE || LV_USE_GPU_NXP_PXP)
    disp_drv.clean_dcache_cb = DEMO_CleanInvalidateCache;
#endif

    /*Set a display buffer*/
    disp_drv.draw_buf = &disp_buf;

#if DEMO_USE_ROTATE
    /* Direct mode renders only dirty areas straight into s_lvglBuffer[0],
     * avoiding full-screen LVGL redraws while still swapping complete frames. */
    disp_drv.full_refresh = 0;
    disp_drv.direct_mode  = 1;
#else
    /* Partial refresh */
    disp_drv.full_refresh = 1;
#endif

    /*Finally register the driver*/
    lv_disp_drv_register(&disp_drv);

#if LV_USE_GPU_NXP_VG_LITE
    if (vg_lite_init(DEFAULT_VG_LITE_TW_WIDTH, DEFAULT_VG_LITE_TW_HEIGHT) != VG_LITE_SUCCESS)
    {
        PRINTF("VGLite init error. STOP.");
        vg_lite_close();
        while (1)
            ;
    }

    if (vg_lite_set_command_buffer_size(VG_LITE_COMMAND_BUFFER_SIZE) != VG_LITE_SUCCESS)
    {
        PRINTF("VGLite set command buffer. STOP.");
        vg_lite_close();
        while (1)
            ;
    }
#endif
}

static void DEMO_BufferSwitchOffCallback(void *param, void *switchOffBuffer)
{
#if defined(SDK_OS_FREE_RTOS)
    BaseType_t taskAwake = pdFALSE;

    xSemaphoreGiveFromISR(s_transferDone, &taskAwake);
    portYIELD_FROM_ISR(taskAwake);
#else
    s_transferDone = true;
#endif

#if DEMO_USE_ROTATE
    s_inactiveFrameBuffer = switchOffBuffer;
#endif
}

#if (LV_USE_GPU_NXP_VG_LITE || LV_USE_GPU_NXP_PXP)
static void DEMO_CleanInvalidateCache(lv_disp_drv_t *disp_drv)
{
    DEMO_FLUSH_DCACHE();
}
#endif

static void DEMO_WaitBufferSwitchOff(void)
{
#if defined(SDK_OS_FREE_RTOS)
    if (xSemaphoreTake(s_transferDone, portMAX_DELAY) != pdTRUE)
    {
        PRINTF("Display flush failed\r\n");
        assert(0);
    }
#else
    while (false == s_transferDone)
    {
    }
    s_transferDone = false;
#endif
}

static void DEMO_FlushDisplay(lv_disp_drv_t *disp_drv, const lv_area_t *area, lv_color_t *color_p)
{
#if DEMO_USE_ROTATE

    /*
     * Work flow:
     *
     * 1. Wait for the available inactive frame buffer to draw.
     * 2. Draw the ratated frame to inactive buffer.
     * 3. Pass inactive to LCD controller to show.
     */

    (void)area;

    if (!lv_disp_flush_is_last(disp_drv))
    {
        lv_disp_flush_ready(disp_drv);
        return;
    }

    static bool firstFlush = true;

    /* Only wait for the first time. */
    if (firstFlush)
    {
        firstFlush = false;
    }
    else
    {
        /* Wait frame buffer. */
        DEMO_WaitBufferSwitchOff();
    }

    /* Scale the 800x480 UI into a landscape viewport, rotate it into the
     * panel's native portrait framebuffer, and center it with aspect ratio
     * preserved. Precompute sourceX/sourceY LUTs once to avoid per-pixel
     * integer divisions on every frame. */
    void *inactiveFrameBuffer = s_inactiveFrameBuffer;
    static uint32_t contentWidth;
    static uint32_t contentHeight;
    static uint32_t offsetY;

    if (!s_lutInitialized)
    {
        if ((DEMO_BUFFER_HEIGHT * LVGL_BUFFER_HEIGHT) <= (DEMO_BUFFER_WIDTH * LVGL_BUFFER_WIDTH))
        {
            contentWidth  = DEMO_BUFFER_HEIGHT;
            contentHeight = LVGL_BUFFER_HEIGHT * DEMO_BUFFER_HEIGHT / LVGL_BUFFER_WIDTH;
        }
        else
        {
            contentWidth  = LVGL_BUFFER_WIDTH * DEMO_BUFFER_WIDTH / LVGL_BUFFER_HEIGHT;
            contentHeight = DEMO_BUFFER_WIDTH;
        }
        offsetY = (DEMO_BUFFER_HEIGHT - contentWidth) / 2U;

        for (uint32_t y = offsetY; y < (offsetY + contentWidth); y++)
        {
            s_lutSourceX[y] = (uint16_t)((contentWidth - 1U - (y - offsetY)) * LVGL_BUFFER_WIDTH / contentWidth);
        }
        for (uint32_t x = 0; x < contentHeight; x++)
        {
            s_lutSourceY[x] = (uint16_t)(x * LVGL_BUFFER_HEIGHT / contentHeight);
        }
        s_lutInitialized = true;
    }

    /* Copy only the active landscape viewport rows; letterbox bars are already
     * zeroed once by memset(s_frameBuffer, 0, sizeof(s_frameBuffer)) at init. */
    const lv_color_t *srcBuf = (const lv_color_t *)s_lvglBuffer[0];
    for (uint32_t y = offsetY; y < (offsetY + contentWidth); y++)
    {
        lv_color_t *dstRow = &((lv_color_t *)inactiveFrameBuffer)[y * DEMO_BUFFER_WIDTH];
        uint32_t sourceX   = s_lutSourceX[y];
        for (uint32_t x = 0; x < contentHeight; x++)
        {
            dstRow[x] = srcBuf[(uint32_t)s_lutSourceY[x] * LVGL_BUFFER_WIDTH + sourceX];
        }
    }

    DEMO_FLUSH_DCACHE();

    g_dc.ops->setFrameBuffer(&g_dc, 0, inactiveFrameBuffer);

    /* IMPORTANT!!!
     * Inform the graphics library that you are ready with the flushing*/
    lv_disp_flush_ready(disp_drv);

#else  /* DEMO_USE_ROTATE */
    DEMO_FLUSH_DCACHE();

    g_dc.ops->setFrameBuffer(&g_dc, 0, (void *)color_p);

    DEMO_WaitBufferSwitchOff();

    /* IMPORTANT!!!
     * Inform the graphics library that you are ready with the flushing*/
    lv_disp_flush_ready(disp_drv);
#endif /* DEMO_USE_ROTATE */
}

void lv_port_indev_init(void)
{
    static lv_indev_drv_t indev_drv;

    /*------------------
     * Touchpad
     * -----------------*/

    /*Initialize your touchpad */
    if (!DEMO_InitTouch())
    {
        /* Keep the display usable if the optional touch controller is absent. */
        PRINTF("Touch input disabled; GT911 initialization failed\r\n");
        return;
    }

    /*Register a touchpad input device*/
    lv_indev_drv_init(&indev_drv);
    indev_drv.type    = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = DEMO_ReadTouch;
    lv_indev_drv_register(&indev_drv);
}

static void BOARD_PullMIPIPanelTouchResetPin(bool pullUp)
{
    if (pullUp)
    {
        GPIO_PinWrite(BOARD_MIPI_PANEL_TOUCH_RST_GPIO, BOARD_MIPI_PANEL_TOUCH_RST_PIN, 1);
    }
    else
    {
        GPIO_PinWrite(BOARD_MIPI_PANEL_TOUCH_RST_GPIO, BOARD_MIPI_PANEL_TOUCH_RST_PIN, 0);
    }
}

static void BOARD_ConfigMIPIPanelTouchIntPin(gt911_int_pin_mode_t mode)
{
    uint32_t primask;

    if (mode == kGT911_IntPinInput)
    {
        primask = DisableGlobalIRQ();
        BOARD_MIPI_PANEL_TOUCH_INT_GPIO->GDIR &= ~(1UL << BOARD_MIPI_PANEL_TOUCH_INT_PIN);
        EnableGlobalIRQ(primask);
    }
    else
    {
        if (mode == kGT911_IntPinPullDown)
        {
            GPIO_PinWrite(BOARD_MIPI_PANEL_TOUCH_INT_GPIO, BOARD_MIPI_PANEL_TOUCH_INT_PIN, 0);
        }
        else
        {
            GPIO_PinWrite(BOARD_MIPI_PANEL_TOUCH_INT_GPIO, BOARD_MIPI_PANEL_TOUCH_INT_PIN, 1);
        }

        primask = DisableGlobalIRQ();
        BOARD_MIPI_PANEL_TOUCH_INT_GPIO->GDIR |= (1UL << BOARD_MIPI_PANEL_TOUCH_INT_PIN);
        EnableGlobalIRQ(primask);
    }
}

/*Initialize your touchpad*/
static bool DEMO_InitTouch(void)
{
    status_t status;

    const gpio_pin_config_t resetPinConfig = {
        .direction = kGPIO_DigitalOutput, .outputLogic = 0, .interruptMode = kGPIO_NoIntmode};
    GPIO_PinInit(BOARD_MIPI_PANEL_TOUCH_INT_GPIO, BOARD_MIPI_PANEL_TOUCH_INT_PIN, &resetPinConfig);
    GPIO_PinInit(BOARD_MIPI_PANEL_TOUCH_RST_GPIO, BOARD_MIPI_PANEL_TOUCH_RST_PIN, &resetPinConfig);

    status = GT911_Init(&s_touchHandle, &s_touchConfig);

    if (kStatus_Success != status)
    {
        PRINTF("Touch IC initialization failed\r\n");
        return false;
    }

    GT911_GetResolution(&s_touchHandle, &s_touchResolutionX, &s_touchResolutionY);
    return (s_touchResolutionX > 0) && (s_touchResolutionY > 0);
}

/* Will be called by the library to read the touchpad */
static void DEMO_ReadTouch(lv_indev_drv_t *drv, lv_indev_data_t *data)
{
    static int touch_x = 0;
    static int touch_y = 0;

    status_t status = GT911_GetSingleTouch(&s_touchHandle, &touch_x, &touch_y);
    if (kStatus_Success == status)
    {
        data->state = LV_INDEV_STATE_PR;
    }
    else
    {
        data->state = LV_INDEV_STATE_REL;
        if (kStatus_TOUCHPANEL_NotTouched != status)
        {
            touch_x = 0;
            touch_y = 0;
        }
    }

    /* Convert panel coordinates to the logical LVGL canvas. Keep this transform
     * inverse to DEMO_FlushDisplay's scale, letterbox, and 90-degree rotation. */
#if DEMO_USE_ROTATE
    uint32_t contentWidth;
    uint32_t contentHeight;
    uint32_t offsetY;
    uint32_t panelX;
    uint32_t panelY;

    if ((DEMO_BUFFER_HEIGHT * LVGL_BUFFER_HEIGHT) <= (DEMO_BUFFER_WIDTH * LVGL_BUFFER_WIDTH))
    {
        contentWidth  = DEMO_BUFFER_HEIGHT;
        contentHeight = LVGL_BUFFER_HEIGHT * DEMO_BUFFER_HEIGHT / LVGL_BUFFER_WIDTH;
    }
    else
    {
        contentWidth  = LVGL_BUFFER_WIDTH * DEMO_BUFFER_WIDTH / LVGL_BUFFER_HEIGHT;
        contentHeight = DEMO_BUFFER_WIDTH;
    }
    offsetY = (DEMO_BUFFER_HEIGHT - contentWidth) / 2U;

    panelX = (uint32_t)touch_x * DEMO_PANEL_WIDTH / (uint32_t)s_touchResolutionX;
    panelY = (uint32_t)touch_y * DEMO_PANEL_HEIGHT / (uint32_t)s_touchResolutionY;
    if (panelY < offsetY) panelY = offsetY;
    if (panelY >= offsetY + contentWidth) panelY = offsetY + contentWidth - 1U;

    data->point.x = (lv_coord_t)((contentWidth - 1U - (panelY - offsetY)) * LVGL_BUFFER_WIDTH / contentWidth);
    data->point.y = (lv_coord_t)(panelX * LVGL_BUFFER_HEIGHT / contentHeight);
#else
    data->point.x = (lv_coord_t)((uint32_t)touch_x * DEMO_PANEL_WIDTH / (uint32_t)s_touchResolutionX);
    data->point.y = (lv_coord_t)((uint32_t)touch_y * DEMO_PANEL_HEIGHT / (uint32_t)s_touchResolutionY);
#endif

    if (data->point.x >= LVGL_BUFFER_WIDTH) data->point.x = LVGL_BUFFER_WIDTH - 1U;
    if (data->point.y >= LVGL_BUFFER_HEIGHT) data->point.y = LVGL_BUFFER_HEIGHT - 1U;
}
