#include "firmware.h"
#include "stm32_device.h"

#include "systemclock/systemclock.h"
#include "gpio/gpio.h"
#include "timecore/timecore.h"
#include "logger/frontend/logger.h"
#include "version.h"
#include "usb/usb_device_app.h"
#include "swd/test/swd_test.h"

static uint8_t g_led_timer;
static uint8_t g_usb_device_ready;
static uint8_t g_swd_test_pending;

void Firmware_Setup(void)
{
    USB_Status_t usb_status;

    SystemClock_Init();
    GPIO_Init();
    TimeCore_Init();
    LOG_Init();
    LOG_INFO(LOG_MODULE_SYSTEM, "SYSCLK: %lu Hz",
             (unsigned long)SystemClock_GetFrequency());
    LOG_INFO(LOG_MODULE_SYSTEM, "CLOCK CR=%08lX CFGR=%08lX PLLCFGR=%08lX PWR_CSR=%08lX",
             (unsigned long)RCC->CR, (unsigned long)RCC->CFGR,
             (unsigned long)RCC->PLLCFGR, (unsigned long)PWR->CSR);
    LOG_INFO(LOG_MODULE_SYSTEM, "CLOCK USB48 validation=%u",
             (unsigned int)SystemClock_USB48_Init());
    Version_LOG();

    g_led_timer = TimeCore_CreateTimer(1000U);
    TimeCore_StartTimer(g_led_timer);

    /*
     * Start USB first so the host can begin enumeration immediately.
     * The one-shot SWD check is deferred to the main loop and is read-only:
     * it reads DPIDR and CTRL/STAT; it does not erase or program the target.
     */
    usb_status = USB_DeviceApp_Init();
    g_usb_device_ready = (usb_status == USB_STATUS_OK) ? 1U : 0U;
    if (g_usb_device_ready == 0U)
    {
        LOG_ERROR(LOG_MODULE_SYSTEM, "USB init failed: %u",
                  (uint32_t)usb_status);
    }
    else
    {
        g_swd_test_pending = 1U;
        LOG_INFO(LOG_MODULE_SYSTEM,
                 "USB: device stack started; waiting for host enumeration");
    }
}

void Firmware_Loop(void)
{
    if (TimeCore_ContinousExpiredEvent(g_led_timer))
        GPIO_Toggle(GPIO_LED);

    /* Service USB before running the one-shot SWD connectivity test. */
    if (g_usb_device_ready != 0U)
        USB_DeviceApp_Poll();

    if (g_swd_test_pending != 0U)
    {
        g_swd_test_pending = 0U;
        LOG_INFO(LOG_MODULE_SYSTEM,
                 "SWD: running startup target-link check (PB0=SWCLK, PB1=SWDIO)");
        SWD_TestDPRegisters();
    }

    TimeCore_MainLoop();
    LOG_MainLoop(TimeCore_GetTick());
}
