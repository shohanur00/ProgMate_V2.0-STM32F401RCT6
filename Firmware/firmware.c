#include "firmware.h"
#include "stm32_device.h"

#include "systemclock/systemclock.h"
#include "gpio/gpio.h"
#include "timecore/timecore.h"
#include "logger/frontend/logger.h"
#include "version.h"
#include "usb/usb_device_app.h"
#include "swd/test/swd_test.h"
#include "swd/test/swd_program_test.h"

#include <stdbool.h>

/* --------------------------------------------------------------------------
 * Firmware timers and runtime state
 * -------------------------------------------------------------------------- */

static uint8_t LED_timer;
static uint8_t Target_Reset_timer;
static uint8_t SWD_Test_timer;

static uint8_t g_usb_device_ready;
static uint8_t g_swd_test_done;

/* --------------------------------------------------------------------------
 * Firmware Setup
 * -------------------------------------------------------------------------- */

void Firmware_Setup(void)
{
    USB_Status_t usb_status;

    SystemClock_Init();
    GPIO_Init();
    TimeCore_Init();
    LOG_Init();

    LOG_INFO(LOG_MODULE_SYSTEM, "SYSCLK: %lu Hz",
             (unsigned long)SystemClock_GetFrequency());
    LOG_INFO(LOG_MODULE_SYSTEM,
             "CLOCK CR=%08lX CFGR=%08lX PLLCFGR=%08lX PWR_CSR=%08lX",
             (unsigned long)RCC->CR,
             (unsigned long)RCC->CFGR,
             (unsigned long)RCC->PLLCFGR,
             (unsigned long)PWR->CSR);
    LOG_INFO(LOG_MODULE_SYSTEM, "CLOCK USB48 validation=%u",
             (unsigned int)SystemClock_USB48_Init());

    Version_LOG();

    LED_timer = TimeCore_CreateTimer(200U);
    Target_Reset_timer = TimeCore_CreateTimer(15000U);
    SWD_Test_timer = TimeCore_CreateTimer(1500U);

    TimeCore_SetDurationSecurely(LED_timer, 1000U);

    TimeCore_StartTimer(LED_timer);
    TimeCore_StartTimer(Target_Reset_timer);
    TimeCore_StartTimer(SWD_Test_timer);

    /*
     * USB must be initialized before the destructive SWD package test.
     * The main loop will poll USB for 1.5 seconds before starting the test,
     * giving the host time to enumerate the CDC device.
     */
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: initializing STM32F401 OTG FS CDC");

    usb_status = USB_DeviceApp_Init();
    g_usb_device_ready = (usb_status == USB_STATUS_OK) ? 1U : 0U;

    if (g_usb_device_ready == 0U)
    {
        LOG_ERROR(LOG_MODULE_SYSTEM, "USB init failed: %u",
                  (unsigned int)usb_status);
    }
    else
    {
        LOG_INFO(LOG_MODULE_SYSTEM,
                 "USB: device stack started; waiting for host enumeration");
    }

    g_swd_test_done = 0U;
}

/* --------------------------------------------------------------------------
 * Firmware Loop
 * -------------------------------------------------------------------------- */

void Firmware_Loop(void)
{
    if (TimeCore_ContinousExpiredEvent(LED_timer))
    {
        GPIO_Toggle(GPIO_LED);
    }

    /* Keep the USB device stack serviced while waiting for the SWD test. */
    if (g_usb_device_ready != 0U)
    {
        USB_DeviceApp_Poll();
    }

    /*
     * STM32G0 package-based program + verify test, executed by F401.
     * DESTRUCTIVE: erases target Flash before programming.
     * Programmer SWD pins: PB0 = SWCLK, PB1 = SWDIO.
     */
    if ((g_swd_test_done == 0U) &&
        TimeCore_ContinousExpiredEvent(SWD_Test_timer))
    {
        g_swd_test_done = 1U;

        LOG_INFO(LOG_MODULE_SWD,
                 "Starting STM32G0 target package program/verify test");
        LOG_INFO(LOG_MODULE_SWD,
                 "Programmer SWD pins: PB0=SWCLK, PB1=SWDIO");

        SWD_TestProgramImage();
    }

    /*
     * Reserved for a future target-reset policy.
     * Do not reset the target periodically during programming or USB use.
     */
    if (TimeCore_ContinousExpiredEvent(Target_Reset_timer))
    {
        /* Intentionally no automatic target reset. */
    }

    TimeCore_MainLoop();
    LOG_MainLoop(TimeCore_GetTick());
}
