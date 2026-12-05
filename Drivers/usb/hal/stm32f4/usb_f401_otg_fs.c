/**
 * @file usb_f401_otg_fs.c
 * @brief Bare-metal USB OTG FS device backend for STM32F401RCT6.
 *
 * Internal FS PHY, FIFO mode (no DMA). USB Chapter 9 and CDC class logic
 * remain in the MCU-independent USB core.
 */
#include "usb_f401_otg_fs.h"

#include <stddef.h>
#include <string.h>

#include "stm32_device.h"
#include "systemclock/systemclock.h"
#include "usb/core/usb_core.h"
#include "logger/frontend/logger.h"

#define USB_F401_EP_COUNT              4U
#define USB_F401_EP0_MPS               64U
#define USB_F401_RX_FIFO_WORDS         128U
#define USB_F401_EP0_TX_FIFO_WORDS     64U
#define USB_F401_EP1_TX_FIFO_WORDS     16U
#define USB_F401_EP2_TX_FIFO_WORDS     64U
#define USB_F401_TIMEOUT               1000000UL

#define USB_F401_GINT_RXFLVL           (1UL << 4U)
#define USB_F401_GINT_USBSUSP          (1UL << 11U)
#define USB_F401_GINT_USBRST           (1UL << 12U)
#define USB_F401_GINT_ENUMDNE          (1UL << 13U)
#define USB_F401_GINT_IEPINT           (1UL << 18U)
#define USB_F401_GINT_OEPINT           (1UL << 19U)
#define USB_F401_GINT_WKUINT           (1UL << 31U)
#define USB_F401_GINT_DISCINT          (1UL << 29U)

#define USB_F401_EPCTL_USBAEP          (1UL << 15U)
#define USB_F401_EPCTL_EPTYP_SHIFT     18U
#define USB_F401_EPCTL_STALL           (1UL << 21U)
#define USB_F401_EPCTL_TXFNUM_SHIFT    22U
#define USB_F401_EPCTL_CNAK            (1UL << 26U)
#define USB_F401_EPCTL_SNAK            (1UL << 27U)
#define USB_F401_EPCTL_SD0PID          (1UL << 28U)
#define USB_F401_EPCTL_EPDIS           (1UL << 30U)
#define USB_F401_EPCTL_EPENA           (1UL << 31U)

#define USB_F401_EPINT_XFRC            (1UL << 0U)
#define USB_F401_EPINT_EPDISD          (1UL << 1U)
#define USB_F401_EPINT_AHBERR           (1UL << 2U)
#define USB_F401_DOEPINT_STUP          (1UL << 3U)
#define USB_F401_DIEPINT_TXFE          (1UL << 7U)

#define USB_F401_GRSTCTL_CSRST         (1UL << 0U)
#define USB_F401_GRSTCTL_RXFFLSH       (1UL << 4U)
#define USB_F401_GRSTCTL_TXFFLSH       (1UL << 5U)
#define USB_F401_GRSTCTL_TXFNUM_SHIFT  6U
#define USB_F401_GRSTCTL_AHBIDL        (1UL << 31U)

#define USB_F401_DCTL_SDIS             (1UL << 1U)
#define USB_F401_DCFG_DAD_MASK         (0x7FUL << 4U)
#define USB_F401_DCFG_RESET_VALUE      0x02200000UL
#define USB_F401_DCTL_SGONAK           (1UL << 9U)
#define USB_F401_DCTL_CGONAK           (1UL << 10U)
#define USB_F401_GINT_GONAKEFF         (1UL << 7U)

#define USB_F401_RXSTS_EPNUM_MASK      (0x0FUL)
#define USB_F401_RXSTS_BCNT_SHIFT      4U
#define USB_F401_RXSTS_BCNT_MASK       (0x7FFUL << 4U)
#define USB_F401_RXSTS_PKTSTS_SHIFT    17U
#define USB_F401_RXSTS_PKTSTS_MASK     (0x0FUL << 17U)
#define USB_F401_RXSTS_OUT_DATA        0x02U
#define USB_F401_RXSTS_OUT_COMPLETE    0x03U
#define USB_F401_RXSTS_SETUP_COMPLETE  0x04U
#define USB_F401_RXSTS_SETUP_DATA      0x06U

#define USB_F401_XFRSIZ_MASK           (0x7FFFFUL)
#define USB_F401_PKTCNT_SHIFT          19U
#define USB_F401_PKTCNT_MASK           (0x3FFUL << 19U)
#define USB_F401_STUPCNT_SHIFT         29U

#define USB_F401_EPTYPE_CONTROL        0U
#define USB_F401_EPTYPE_ISO            1U
#define USB_F401_EPTYPE_BULK           2U
#define USB_F401_EPTYPE_INTERRUPT      3U

typedef struct
{
    uint8_t *buffer;
    uint16_t length;
    uint16_t transferred;
    uint8_t active;
} USB_F401_Transfer_t;

typedef struct
{
    uint16_t tx_mps;
    uint16_t rx_mps;
    USB_EndpointType_t type;
    uint8_t tx_open;
    uint8_t rx_open;
    USB_F401_Transfer_t tx;
    USB_F401_Transfer_t rx;
} USB_F401_Endpoint_t;

typedef struct
{
    USB_Device_t *device;
    USB_F401_Endpoint_t ep[USB_F401_EP_COUNT];
    uint8_t initialized;
    uint8_t setup[8];
    uint8_t setup_pending;
} USB_F401_Context_t;

static USB_F401_Context_t g_usb_f401;
/* DCFG readback is unreliable on affected STM32F401 revisions; keep a write shadow. */
static uint32_t g_usb_f401_dcfg_shadow;
static volatile uint32_t g_diag_reset, g_diag_enum, g_diag_rx, g_diag_setup, g_diag_stup;
static uint32_t g_diag_report_reset, g_diag_report_enum, g_diag_report_rx, g_diag_report_setup, g_diag_report_stup;
/* Last control-transfer snapshots; written in IRQ/callback context, printed in foreground. */
static volatile uint32_t g_diag_last_rx_status;
static volatile uint32_t g_diag_last_setup0, g_diag_last_setup1, g_diag_last_setup_result;
static volatile uint32_t g_diag_setup_count;
static volatile uint32_t g_diag_ep0_in_submit, g_diag_ep0_in_complete;
static volatile uint32_t g_diag_ep0_in_size, g_diag_ep0_in_ctl;
static volatile uint32_t g_diag_ep0_in_fifo_free, g_diag_ep0_in_fifo_written;
static volatile uint32_t g_diag_ep0_in_flags, g_diag_ep0_in_active;
static volatile uint32_t g_diag_ep0_in_ahberr;
static volatile uint32_t g_diag_ep0_in_event_result;
static volatile uint32_t g_diag_ep0_out_xfrc, g_diag_ep0_setup_arm;
static volatile uint32_t g_diag_ep0_setup_arm_skip;
static volatile uint32_t g_diag_ep0_setup_arm_pre_ctl, g_diag_ep0_setup_arm_pre_size;
static volatile uint32_t g_diag_ep0_out_flags, g_diag_ep0_out_size, g_diag_ep0_out_ctl;
static volatile uint32_t g_diag_ep0_after_event_stage, g_diag_ep0_after_event_state;
static volatile uint32_t g_diag_ep0_after_event_address, g_diag_ep0_after_event_pending_address;
static volatile uint32_t g_diag_set_address_count, g_diag_set_address_value;

#define USB_F401_GLOBAL ((USB_OTG_GlobalTypeDef *)USB_OTG_FS_PERIPH_BASE)
#define USB_F401_DEVICE ((USB_OTG_DeviceTypeDef *)(USB_OTG_FS_PERIPH_BASE + USB_OTG_DEVICE_BASE))
#define USB_F401_IN_EP(n) ((USB_OTG_INEndpointTypeDef *)(USB_OTG_FS_PERIPH_BASE + USB_OTG_IN_ENDPOINT_BASE + ((uint32_t)(n) * USB_OTG_EP_REG_SIZE)))
#define USB_F401_OUT_EP(n) ((USB_OTG_OUTEndpointTypeDef *)(USB_OTG_FS_PERIPH_BASE + USB_OTG_OUT_ENDPOINT_BASE + ((uint32_t)(n) * USB_OTG_EP_REG_SIZE)))
#define USB_F401_FIFO(n) (*(volatile uint32_t *)(USB_OTG_FS_PERIPH_BASE + USB_OTG_FIFO_BASE + ((uint32_t)(n) * 0x1000UL)))

static uint8_t USB_F401_WaitMask(volatile uint32_t *reg,
                                 uint32_t mask,
                                 uint8_t set)
{
    uint32_t timeout = USB_F401_TIMEOUT;
    while (((*reg & mask) != 0U) != (set != 0U))
    {
        if (timeout-- == 0U) return 0U;
    }
    return 1U;
}

static uint8_t USB_F401_FlushRxFifo(void)
{
    uint32_t timeout = USB_F401_TIMEOUT;
    USB_F401_GLOBAL->GRSTCTL = USB_F401_GRSTCTL_RXFFLSH;
    while ((USB_F401_GLOBAL->GRSTCTL & USB_F401_GRSTCTL_RXFFLSH) != 0U)
    {
        if (timeout-- == 0U) return 0U;
    }
    return 1U;
}

static uint8_t USB_F401_FlushTxFifo(uint8_t fifo)
{
    uint32_t timeout = USB_F401_TIMEOUT;
    USB_F401_GLOBAL->GRSTCTL = USB_F401_GRSTCTL_TXFFLSH |
        ((uint32_t)fifo << USB_F401_GRSTCTL_TXFNUM_SHIFT);
    while ((USB_F401_GLOBAL->GRSTCTL & USB_F401_GRSTCTL_TXFFLSH) != 0U)
    {
        if (timeout-- == 0U) return 0U;
    }
    return 1U;
}

static uint32_t USB_F401_EndpointType(USB_EndpointType_t type)
{
    switch (type)
    {
        case USB_ENDPOINT_ISOCHRONOUS: return USB_F401_EPTYPE_ISO;
        case USB_ENDPOINT_BULK: return USB_F401_EPTYPE_BULK;
        case USB_ENDPOINT_INTERRUPT: return USB_F401_EPTYPE_INTERRUPT;
        case USB_ENDPOINT_CONTROL:
        default: return USB_F401_EPTYPE_CONTROL;
    }
}

static void USB_F401_ReadFifo(uint8_t *buffer,
                              uint16_t byte_count, uint16_t capacity,
                              uint16_t *copied)
{
    uint16_t offset = 0U;
    uint16_t stored = 0U;
    uint16_t words = (uint16_t)((byte_count + 3U) / 4U);

    while (words-- != 0U)
    {
        /* OTG FS has one shared RX FIFO (FIFO0); endpoint number is
           carried in GRXSTSP and does not select the RX FIFO address. */
        uint32_t word = USB_F401_FIFO(0U);
        uint8_t i;
        for (i = 0U; i < 4U && offset < byte_count; ++i, ++offset)
        {
            if ((buffer != NULL) && (stored < capacity))
            {
                buffer[stored++] = (uint8_t)(word >> (8U * i));
            }
        }
    }
    if (copied != NULL) *copied = stored;
}

static void USB_F401_WriteFifo(uint8_t ep, const uint8_t *buffer,
                               uint16_t length)
{
    uint16_t offset = 0U;
    while (offset < length)
    {
        uint32_t word = 0xFFFFFFFFUL;
        uint8_t i;
        for (i = 0U; i < 4U && offset < length; ++i, ++offset)
        {
            word &= ~(0xFFUL << (8U * i));
            word |= ((uint32_t)buffer[offset] << (8U * i));
        }
        USB_F401_FIFO(ep) = word;
    }
}

static void USB_F401_FillInFifo(uint8_t ep)
{
    USB_F401_Endpoint_t *endpoint = &g_usb_f401.ep[ep];
    USB_F401_Transfer_t *transfer = &endpoint->tx;
    USB_OTG_INEndpointTypeDef *in = USB_F401_IN_EP(ep);
    uint32_t free_words;

    if ((transfer->active == 0U) || (transfer->length == 0U))
    {
        USB_F401_DEVICE->DIEPEMPMSK &= ~(1UL << ep);
        return;
    }

    free_words = in->DTXFSTS & 0xFFFFUL;
    while ((free_words != 0U) &&
           (transfer->transferred < transfer->length))
    {
        uint16_t remaining = (uint16_t)(transfer->length - transfer->transferred);
        uint16_t count = (remaining >= 4U) ? 4U : remaining;
        USB_F401_WriteFifo(ep,
            &transfer->buffer[transfer->transferred], count);
        transfer->transferred = (uint16_t)(transfer->transferred + count);
        free_words--;
    }

    if (transfer->transferred >= transfer->length)
        USB_F401_DEVICE->DIEPEMPMSK &= ~(1UL << ep);
}

static void USB_F401_ArmSetup(void)
{
    USB_OTG_OUTEndpointTypeDef *out = USB_F401_OUT_EP(0U);
    uint32_t ctl = out->DOEPCTL;

    g_diag_ep0_setup_arm_pre_ctl = ctl;
    g_diag_ep0_setup_arm_pre_size = out->DOEPTSIZ;

    /*
     * RM0368: DOEPTSIZ must be programmed before enabling EP0 OUT.
     * The OTG core clears EPENA before STUP/XFRC; if EPENA is still set,
     * an earlier setup arm is already active and its transfer size must
     * not be overwritten. This matches ST's USB_EP0_OutStart() guard.
     */
    if ((ctl & USB_F401_EPCTL_EPENA) != 0U)
    {
        g_diag_ep0_setup_arm_skip++;
        g_diag_ep0_out_size = out->DOEPTSIZ;
        g_diag_ep0_out_ctl = ctl;
        return;
    }

    g_usb_f401.ep[0].rx.buffer = NULL;
    g_usb_f401.ep[0].rx.length = 0U;
    g_usb_f401.ep[0].rx.transferred = 0U;
    g_usb_f401.ep[0].rx.active = 0U;

    out->DOEPTSIZ = (24UL) |
                    (1UL << USB_F401_PKTCNT_SHIFT) |
                    (3UL << USB_F401_STUPCNT_SHIFT);
    out->DOEPCTL |= USB_F401_EPCTL_EPENA | USB_F401_EPCTL_CNAK;
    g_diag_ep0_setup_arm++;
    g_diag_ep0_out_size = out->DOEPTSIZ;
    g_diag_ep0_out_ctl = out->DOEPCTL;
}

static USB_Status_t USB_F401_ArmOut(uint8_t ep, uint16_t length)
{
    USB_F401_Endpoint_t *endpoint = &g_usb_f401.ep[ep];
    USB_F401_Transfer_t *transfer = &endpoint->rx;
    USB_OTG_OUTEndpointTypeDef *out = USB_F401_OUT_EP(ep);
    uint32_t packets;

    if ((endpoint->rx_open == 0U) || (transfer->active != 0U))
        return USB_STATUS_BUSY;

    packets = (length == 0U) ? 1U :
        (((uint32_t)length + endpoint->rx_mps - 1U) / endpoint->rx_mps);
    if ((packets == 0U) || (packets > 1023U))
        return USB_STATUS_INVALID_PARAM;

    transfer->length = length;
    transfer->transferred = 0U;
    transfer->active = 1U;

    out->DOEPTSIZ = ((uint32_t)length & USB_F401_XFRSIZ_MASK) |
                    (packets << USB_F401_PKTCNT_SHIFT);
    if (ep == 0U)
        out->DOEPTSIZ |= (3UL << USB_F401_STUPCNT_SHIFT);

    out->DOEPCTL |= USB_F401_EPCTL_EPENA | USB_F401_EPCTL_CNAK;
    return USB_STATUS_OK;
}

static void USB_F401_ProcessRxStatus(uint32_t status);

/*
 * Stop an OUT endpoint. EP0 OUT cannot be disabled by software, so it is only
 * NAKed. Other OUT endpoints can be disabled only under global OUT NAK.
 */
static USB_Status_t USB_F401_DisableOut(uint8_t ep)
{
    USB_OTG_OUTEndpointTypeDef *out = USB_F401_OUT_EP(ep);
    USB_Status_t result = USB_STATUS_OK;
    uint32_t timeout = USB_F401_TIMEOUT;

    out->DOEPCTL |= USB_F401_EPCTL_SNAK;
    if ((ep == 0U) || ((out->DOEPCTL & USB_F401_EPCTL_EPENA) == 0U))
        return USB_STATUS_OK;

    USB_F401_DEVICE->DCTL |= USB_F401_DCTL_SGONAK;
    while ((USB_F401_GLOBAL->GINTSTS & USB_F401_GINT_GONAKEFF) == 0U)
    {
        /* Global NAK takes effect only after earlier RX entries are popped. */
        if ((USB_F401_GLOBAL->GINTSTS & USB_F401_GINT_RXFLVL) != 0U)
            USB_F401_ProcessRxStatus(USB_F401_GLOBAL->GRXSTSP);
        if (timeout-- == 0U)
        {
            result = USB_STATUS_TIMEOUT;
            break;
        }
    }

    if (result == USB_STATUS_OK)
    {
        out->DOEPCTL |= USB_F401_EPCTL_EPDIS | USB_F401_EPCTL_SNAK;
        if (USB_F401_WaitMask(&out->DOEPCTL,
                              USB_F401_EPCTL_EPENA, 0U) == 0U)
            result = USB_STATUS_TIMEOUT;
        out->DOEPINT = USB_F401_EPINT_EPDISD;
    }

    USB_F401_DEVICE->DCTL |= USB_F401_DCTL_CGONAK;
    return result;
}

static USB_Status_t USB_F401_Init(void *context)
{
    USB_Device_t *device = (USB_Device_t *)context;
    uint32_t i;
    uint32_t timeout;

    if (device == NULL) return USB_STATUS_INVALID_PARAM;
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: RCC CR=%08lX CFGR=%08lX PLLCFGR=%08lX",
             (unsigned long)RCC->CR, (unsigned long)RCC->CFGR,
             (unsigned long)RCC->PLLCFGR);
    if (SystemClock_USB48_Init() == 0U)
    {
        LOG_ERROR(LOG_MODULE_SYSTEM, "USB: 48MHz clock validation FAILED");
        return USB_STATUS_TIMEOUT;
    }
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: 48MHz clock validation PASS");

    (void)memset(&g_usb_f401, 0, sizeof(g_usb_f401));
    g_usb_f401.device = device;

    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->AHB2ENR |= RCC_AHB2ENR_OTGFSEN;
    (void)RCC->AHB2ENR;

    /* PA11=OTG_FS_DM, PA12=OTG_FS_DP, alternate function 10. */
    GPIOA->MODER = (GPIOA->MODER & ~((3UL << 22U) | (3UL << 24U))) |
                   (2UL << 22U) | (2UL << 24U);
    GPIOA->OTYPER &= ~((1UL << 11U) | (1UL << 12U));
    GPIOA->OSPEEDR = (GPIOA->OSPEEDR & ~((3UL << 22U) | (3UL << 24U))) |
                     (3UL << 22U) | (3UL << 24U);
    GPIOA->PUPDR &= ~((3UL << 22U) | (3UL << 24U));
    GPIOA->AFR[1] = (GPIOA->AFR[1] & ~((0xFUL << 12U) | (0xFUL << 16U))) |
                   (10UL << 12U) | (10UL << 16U);
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: GPIO MODER=%08lX AFRH=%08lX IDR=%08lX",
             (unsigned long)GPIOA->MODER, (unsigned long)GPIOA->AFR[1],
             (unsigned long)GPIOA->IDR);

    /* Select the embedded full-speed PHY and wait for AHB idle. */
    USB_F401_GLOBAL->GUSBCFG |= (1UL << 6U);
    if (USB_F401_WaitMask(&USB_F401_GLOBAL->GRSTCTL,
                          USB_F401_GRSTCTL_AHBIDL, 1U) == 0U)
    {
        LOG_ERROR(LOG_MODULE_SYSTEM, "USB: AHB idle timeout GRSTCTL=%08lX",
                  (unsigned long)USB_F401_GLOBAL->GRSTCTL);
        return USB_STATUS_TIMEOUT;
    }
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: AHB idle");

    USB_F401_GLOBAL->GRSTCTL |= USB_F401_GRSTCTL_CSRST;
    if (USB_F401_WaitMask(&USB_F401_GLOBAL->GRSTCTL,
                          USB_F401_GRSTCTL_CSRST, 0U) == 0U)
    {
        LOG_ERROR(LOG_MODULE_SYSTEM, "USB: core reset timeout GRSTCTL=%08lX",
                  (unsigned long)USB_F401_GLOBAL->GRSTCTL);
        return USB_STATUS_TIMEOUT;
    }
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: core soft reset complete");

    /* Force device mode; TRDT=9 is required for an 84 MHz AHB clock. */
    USB_F401_GLOBAL->GUSBCFG =
        (USB_F401_GLOBAL->GUSBCFG & ~(0xFUL << 10U)) |
        (9UL << 10U) | (1UL << 6U) | (1UL << 30U);

    /* The forced mode needs up to 25 ms to take effect. */
    {
        volatile uint32_t delay = SystemCoreClock / 120U;
        while (delay != 0U) --delay;
    }

    /* Do not expose a pull-up unless the OTG core actually entered device mode. */
    if ((USB_F401_GLOBAL->GINTSTS & 1UL) != 0U)
    {
        LOG_ERROR(LOG_MODULE_SYSTEM, "USB: device mode FAILED GINTSTS=%08lX GUSBCFG=%08lX",
                  (unsigned long)USB_F401_GLOBAL->GINTSTS,
                  (unsigned long)USB_F401_GLOBAL->GUSBCFG);
        return USB_STATUS_ERROR;
    }
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: device mode confirmed GINTSTS=%08lX",
             (unsigned long)USB_F401_GLOBAL->GINTSTS);

    timeout = USB_F401_TIMEOUT;
    while ((USB_F401_GLOBAL->GINTSTS & 1UL) != 0U)
    {
        if (timeout-- == 0U) return USB_STATUS_TIMEOUT;
    }

    /* Power the internal FS transceiver; disable VBUS sensing (PA9 is UART1_TX). */
    USB_F401_GLOBAL->GCCFG = (1UL << 16U) | (1UL << 21U);
    USB_F401_DEVICE->DCTL |= USB_F401_DCTL_SDIS;
    g_usb_f401_dcfg_shadow = USB_F401_DCFG_RESET_VALUE | 0x3UL; /* Preserve RM0368 reset values in reserved fields. */
    USB_F401_DEVICE->DCFG = g_usb_f401_dcfg_shadow;

    /* FIFO layout: RX 128, EP0 TX 64, EP1 TX 16, EP2 TX 64 words. */
    USB_F401_GLOBAL->GRXFSIZ = USB_F401_RX_FIFO_WORDS;
    USB_F401_GLOBAL->DIEPTXF0_HNPTXFSIZ =
        (USB_F401_EP0_TX_FIFO_WORDS << 16U) | USB_F401_RX_FIFO_WORDS;
    USB_F401_GLOBAL->DIEPTXF[0] =
        (USB_F401_EP1_TX_FIFO_WORDS << 16U) |
        (USB_F401_RX_FIFO_WORDS + USB_F401_EP0_TX_FIFO_WORDS);
    USB_F401_GLOBAL->DIEPTXF[1] =
        (USB_F401_EP2_TX_FIFO_WORDS << 16U) |
        (USB_F401_RX_FIFO_WORDS + USB_F401_EP0_TX_FIFO_WORDS +
         USB_F401_EP1_TX_FIFO_WORDS);

    if ((USB_F401_FlushRxFifo() == 0U) ||
        (USB_F401_FlushTxFifo(0x10U) == 0U))
    {
        LOG_ERROR(LOG_MODULE_SYSTEM, "USB: FIFO flush timeout GRSTCTL=%08lX",
                  (unsigned long)USB_F401_GLOBAL->GRSTCTL);
        return USB_STATUS_TIMEOUT;
    }
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: FIFO flush/configuration PASS");

    USB_F401_GLOBAL->GINTSTS = 0xFFFFFFFFUL;
    USB_F401_DEVICE->DIEPMSK = USB_F401_EPINT_XFRC |
                               USB_F401_EPINT_EPDISD |
                               USB_F401_EPINT_AHBERR;
    USB_F401_DEVICE->DOEPMSK = USB_F401_EPINT_XFRC |
                               USB_F401_EPINT_EPDISD |
                               USB_F401_EPINT_AHBERR |
                               USB_F401_DOEPINT_STUP;
    USB_F401_DEVICE->DAINTMSK = 0U;
    USB_F401_DEVICE->DIEPEMPMSK = 0U;

    USB_F401_GLOBAL->GINTMSK =
        USB_F401_GINT_RXFLVL | USB_F401_GINT_USBRST |
        USB_F401_GINT_ENUMDNE | USB_F401_GINT_IEPINT |
        USB_F401_GINT_OEPINT | USB_F401_GINT_USBSUSP |
        USB_F401_GINT_WKUINT | USB_F401_GINT_DISCINT;

    USB_F401_GLOBAL->GAHBCFG = (1UL << 0U); /* Global interrupt enable. */

    /* Mark ready first: an IRQ ignored by the handler would re-fire forever. */
    g_usb_f401.initialized = 1U;

    NVIC_SetPriority(OTG_FS_IRQn, 5U);
    NVIC_ClearPendingIRQ(OTG_FS_IRQn);
    NVIC_EnableIRQ(OTG_FS_IRQn);
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: IRQ enabled GAHBCFG=%08lX GINTMSK=%08lX",
             (unsigned long)USB_F401_GLOBAL->GAHBCFG,
             (unsigned long)USB_F401_GLOBAL->GINTMSK);

    for (i = 0U; i < USB_F401_EP_COUNT; ++i)
    {
        g_usb_f401.ep[i].tx_open = 0U;
        g_usb_f401.ep[i].rx_open = 0U;
    }

    LOG_INFO(LOG_MODULE_SYSTEM, "USB: HAL initialization complete");
    return USB_STATUS_OK;
}

static void USB_F401_Deinit(void *context)
{
    (void)context;
    if (g_usb_f401.initialized == 0U) return;
    USB_F401_DEVICE->DCTL |= USB_F401_DCTL_SDIS;
    USB_F401_GLOBAL->GINTMSK = 0U;
    USB_F401_GLOBAL->GAHBCFG &= ~1UL;
    NVIC_DisableIRQ(OTG_FS_IRQn);
    (void)USB_F401_FlushRxFifo();
    (void)USB_F401_FlushTxFifo(0x10U);
    g_usb_f401.initialized = 0U;
    g_usb_f401.device = NULL;
}

static USB_Status_t USB_F401_Connect(void *context)
{
    (void)context;
    if (g_usb_f401.initialized == 0U) return USB_STATUS_NOT_INITIALIZED;
    USB_F401_DEVICE->DCTL &= ~USB_F401_DCTL_SDIS;
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: pull-up enabled DCTL=%08lX DCFG=%08lX",
             (unsigned long)USB_F401_DEVICE->DCTL,
             (unsigned long)USB_F401_DEVICE->DCFG);
    return USB_STATUS_OK;
}

static void USB_F401_Disconnect(void *context)
{
    (void)context;
    USB_F401_DEVICE->DCTL |= USB_F401_DCTL_SDIS;
}

static USB_Status_t USB_F401_SetAddress(void *context, uint8_t address)
{
    (void)context;
    if (address > 127U) return USB_STATUS_INVALID_PARAM;
    g_usb_f401_dcfg_shadow =
        (g_usb_f401_dcfg_shadow & ~USB_F401_DCFG_DAD_MASK) |
        ((uint32_t)address << 4U);
    USB_F401_DEVICE->DCFG = g_usb_f401_dcfg_shadow;
    g_diag_set_address_count++;
    g_diag_set_address_value = address;
    return USB_STATUS_OK;
}

static USB_Status_t USB_F401_EndpointOpen(void *context,
    uint8_t address, USB_EndpointType_t type,
    uint16_t max_packet_size, uint8_t interval)
{
    uint8_t ep = (uint8_t)(address & 0x0FU);
    uint8_t in = (uint8_t)((address & 0x80U) != 0U);
    uint32_t ctl;
    (void)context;
    (void)interval;

    if ((ep >= USB_F401_EP_COUNT) || (max_packet_size == 0U) ||
        (max_packet_size > 64U) ||
        ((ep == 0U) && (type != USB_ENDPOINT_CONTROL)) ||
        ((ep != 0U) && (type == USB_ENDPOINT_CONTROL)))
        return USB_STATUS_INVALID_PARAM;

    if (in != 0U)
    {
        USB_F401_Endpoint_t *endpoint = &g_usb_f401.ep[ep];
        if (endpoint->tx_open != 0U) return USB_STATUS_BUSY;
        endpoint->tx_mps = max_packet_size;
        endpoint->type = type;
        endpoint->tx_open = 1U;

        /*
         * EP0 MPSIZ is encoded: 00 means 64 bytes. EP0 also reserves
         * SD0PID; that bit is only valid for non-control IN endpoints.
         */
        ctl = ((ep == 0U) ? 0U : (uint32_t)max_packet_size) |
              USB_F401_EPCTL_USBAEP |
              (USB_F401_EndpointType(type) << USB_F401_EPCTL_EPTYP_SHIFT) |
              ((uint32_t)ep << USB_F401_EPCTL_TXFNUM_SHIFT) |
              ((ep == 0U) ? 0U : USB_F401_EPCTL_SD0PID) |
              USB_F401_EPCTL_SNAK;
        USB_F401_IN_EP(ep)->DIEPCTL = ctl;
        USB_F401_DEVICE->DAINTMSK |= (1UL << ep);
    }
    else
    {
        USB_F401_Endpoint_t *endpoint = &g_usb_f401.ep[ep];
        if (endpoint->rx_open != 0U) return USB_STATUS_BUSY;
        endpoint->rx_mps = max_packet_size;
        endpoint->type = type;
        endpoint->rx_open = 1U;

        /*
         * EP0 MPSIZ is encoded: 00 means 64 bytes. EP0 reserves SD0PID;
         * that bit is only valid for non-control OUT endpoints.
         */
        ctl = ((ep == 0U) ? 0U : (uint32_t)max_packet_size) |
              USB_F401_EPCTL_USBAEP |
              (USB_F401_EndpointType(type) << USB_F401_EPCTL_EPTYP_SHIFT) |
              ((ep == 0U) ? 0U : USB_F401_EPCTL_SD0PID) |
              USB_F401_EPCTL_SNAK;
        USB_F401_OUT_EP(ep)->DOEPCTL = ctl;
        USB_F401_DEVICE->DAINTMSK |= (1UL << (16U + ep));
        if (ep == 0U) USB_F401_ArmSetup();
    }
    return USB_STATUS_OK;
}

static USB_Status_t USB_F401_EndpointClose(void *context, uint8_t address)
{
    uint8_t ep = (uint8_t)(address & 0x0FU);
    uint8_t in = (uint8_t)((address & 0x80U) != 0U);
    (void)context;
    if (ep >= USB_F401_EP_COUNT) return USB_STATUS_INVALID_PARAM;

    if (in != 0U)
    {
        USB_OTG_INEndpointTypeDef *endpoint = USB_F401_IN_EP(ep);
        endpoint->DIEPCTL |= USB_F401_EPCTL_SNAK;
        if ((endpoint->DIEPCTL & USB_F401_EPCTL_EPENA) != 0U)
            endpoint->DIEPCTL |= USB_F401_EPCTL_EPDIS;
        if (USB_F401_WaitMask(&endpoint->DIEPCTL,
                              USB_F401_EPCTL_EPENA, 0U) == 0U)
            return USB_STATUS_TIMEOUT;
        endpoint->DIEPCTL &= ~USB_F401_EPCTL_USBAEP;
        g_usb_f401.ep[ep].tx_open = 0U;
        g_usb_f401.ep[ep].tx.active = 0U;
        USB_F401_DEVICE->DAINTMSK &= ~(1UL << ep);
        if (USB_F401_FlushTxFifo(ep) == 0U) return USB_STATUS_TIMEOUT;
    }
    else
    {
        USB_OTG_OUTEndpointTypeDef *endpoint = USB_F401_OUT_EP(ep);
        USB_Status_t status = USB_F401_DisableOut(ep);
        if (status != USB_STATUS_OK) return status;
        endpoint->DOEPCTL &= ~USB_F401_EPCTL_USBAEP;
        g_usb_f401.ep[ep].rx_open = 0U;
        g_usb_f401.ep[ep].rx.active = 0U;
        USB_F401_DEVICE->DAINTMSK &= ~(1UL << (16U + ep));
    }
    return USB_STATUS_OK;
}

static USB_Status_t USB_F401_TransferSubmit(void *context,
    uint8_t address, uint8_t *buffer, uint16_t length)
{
    uint8_t ep = (uint8_t)(address & 0x0FU);
    uint8_t in = (uint8_t)((address & 0x80U) != 0U);
    USB_F401_Endpoint_t *endpoint;
    uint32_t packets;
    (void)context;

    if ((ep >= USB_F401_EP_COUNT) || ((buffer == NULL) && (length != 0U)))
        return USB_STATUS_INVALID_PARAM;
    endpoint = &g_usb_f401.ep[ep];

    if (in != 0U)
    {
        USB_F401_Transfer_t *transfer = &endpoint->tx;
        USB_OTG_INEndpointTypeDef *in_ep = USB_F401_IN_EP(ep);
        if (endpoint->tx_open == 0U) return USB_STATUS_NOT_INITIALIZED;
        if (transfer->active != 0U) return USB_STATUS_BUSY;
        packets = (length == 0U) ? 1U :
            (((uint32_t)length + endpoint->tx_mps - 1U) / endpoint->tx_mps);
        if (packets > 1023U) return USB_STATUS_INVALID_PARAM;

        transfer->buffer = buffer;
        transfer->length = length;
        transfer->transferred = 0U;
        transfer->active = 1U;

        /* The TXFE IRQ also fills this FIFO and edits DIEPEMPMSK. */
        uint32_t primask = __get_PRIMASK();
        __disable_irq();

        in_ep->DIEPTSIZ = ((uint32_t)length & USB_F401_XFRSIZ_MASK) |
                          (packets << USB_F401_PKTCNT_SHIFT);
        in_ep->DIEPCTL |= USB_F401_EPCTL_EPENA | USB_F401_EPCTL_CNAK;
        if (length != 0U)
        {
            USB_F401_DEVICE->DIEPEMPMSK |= (1UL << ep);
            USB_F401_FillInFifo(ep);
        }
        else
        {
            USB_F401_DEVICE->DIEPEMPMSK &= ~(1UL << ep);
        }
        if (ep == 0U)
        {
            g_diag_ep0_in_submit++;
            g_diag_ep0_in_size = in_ep->DIEPTSIZ;
            g_diag_ep0_in_ctl = in_ep->DIEPCTL;
            g_diag_ep0_in_fifo_free = in_ep->DTXFSTS & 0xFFFFUL;
            g_diag_ep0_in_fifo_written = transfer->transferred;
            g_diag_ep0_in_active = transfer->active;
        }
        __set_PRIMASK(primask);
    }
    else
    {
        USB_F401_Transfer_t *transfer = &endpoint->rx;
        if (endpoint->rx_open == 0U) return USB_STATUS_NOT_INITIALIZED;
        if (transfer->active != 0U) return USB_STATUS_BUSY;
        transfer->buffer = buffer;
        return USB_F401_ArmOut(ep, length);
    }
    return USB_STATUS_OK;
}

static USB_Status_t USB_F401_EndpointStall(void *context, uint8_t address)
{
    uint8_t ep = (uint8_t)(address & 0x0FU);
    (void)context;
    if (ep >= USB_F401_EP_COUNT) return USB_STATUS_INVALID_PARAM;
    if ((address & 0x80U) != 0U)
        USB_F401_IN_EP(ep)->DIEPCTL |= USB_F401_EPCTL_STALL |
                                      USB_F401_EPCTL_SNAK;
    else
        USB_F401_OUT_EP(ep)->DOEPCTL |= USB_F401_EPCTL_STALL |
                                       USB_F401_EPCTL_SNAK;
    return USB_STATUS_OK;
}

static USB_Status_t USB_F401_EndpointClearStall(void *context, uint8_t address)
{
    uint8_t ep = (uint8_t)(address & 0x0FU);
    (void)context;
    if (ep >= USB_F401_EP_COUNT) return USB_STATUS_INVALID_PARAM;
    if ((address & 0x80U) != 0U)
        USB_F401_IN_EP(ep)->DIEPCTL =
            (USB_F401_IN_EP(ep)->DIEPCTL & ~USB_F401_EPCTL_STALL) |
            USB_F401_EPCTL_SD0PID | USB_F401_EPCTL_CNAK;
    else
        USB_F401_OUT_EP(ep)->DOEPCTL =
            (USB_F401_OUT_EP(ep)->DOEPCTL & ~USB_F401_EPCTL_STALL) |
            USB_F401_EPCTL_SD0PID | USB_F401_EPCTL_CNAK;
    return USB_STATUS_OK;
}

static USB_Status_t USB_F401_TransferCancel(void *context, uint8_t address)
{
    uint8_t ep = (uint8_t)(address & 0x0FU);
    uint8_t in = (uint8_t)((address & 0x80U) != 0U);
    (void)context;
    if (ep >= USB_F401_EP_COUNT) return USB_STATUS_INVALID_PARAM;

    if (in != 0U)
    {
        USB_OTG_INEndpointTypeDef *endpoint = USB_F401_IN_EP(ep);
        endpoint->DIEPCTL |= USB_F401_EPCTL_SNAK;
        if ((endpoint->DIEPCTL & USB_F401_EPCTL_EPENA) != 0U)
            endpoint->DIEPCTL |= USB_F401_EPCTL_EPDIS;
        if (USB_F401_WaitMask(&endpoint->DIEPCTL,
                              USB_F401_EPCTL_EPENA, 0U) == 0U)
            return USB_STATUS_TIMEOUT;
        USB_F401_DEVICE->DIEPEMPMSK &= ~(1UL << ep);
        if (USB_F401_FlushTxFifo(ep) == 0U) return USB_STATUS_TIMEOUT;
        g_usb_f401.ep[ep].tx.active = 0U;
    }
    else
    {
        USB_Status_t status = USB_F401_DisableOut(ep);
        if (status != USB_STATUS_OK) return status;
        g_usb_f401.ep[ep].rx.active = 0U;
    }
    return USB_STATUS_OK;
}

static void USB_F401_OnSetupPacket(const uint8_t raw[8])
{
    USB_Event_t event;
    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_SETUP;
    event.endpoint_address = 0U;
    event.setup.bmRequestType = raw[0];
    event.setup.bRequest = raw[1];
    event.setup.wValue = (uint16_t)raw[2] | ((uint16_t)raw[3] << 8U);
    event.setup.wIndex = (uint16_t)raw[4] | ((uint16_t)raw[5] << 8U);
    event.setup.wLength = (uint16_t)raw[6] | ((uint16_t)raw[7] << 8U);
    g_diag_last_setup0 = (uint32_t)raw[0] | ((uint32_t)raw[1] << 8U) |
                         ((uint32_t)raw[2] << 16U) | ((uint32_t)raw[3] << 24U);
    g_diag_last_setup1 = (uint32_t)raw[4] | ((uint32_t)raw[5] << 8U) |
                         ((uint32_t)raw[6] << 16U) | ((uint32_t)raw[7] << 24U);
    g_diag_setup_count++;
    g_diag_last_setup_result = (uint32_t)USB_Core_OnEvent(g_usb_f401.device, &event);

    if ((g_usb_f401.ep[0].rx.active == 0U) &&
        (g_usb_f401.ep[0].rx_open != 0U))
        USB_F401_ArmSetup();
    g_diag_ep0_after_event_stage = g_usb_f401.device->control_stage;
    g_diag_ep0_after_event_state = g_usb_f401.device->state;
    g_diag_ep0_after_event_address = g_usb_f401.device->address;
    g_diag_ep0_after_event_pending_address = g_usb_f401.device->control_pending_address;
    g_diag_ep0_out_size = USB_F401_OUT_EP(0U)->DOEPTSIZ;
    g_diag_ep0_out_ctl = USB_F401_OUT_EP(0U)->DOEPCTL;
}

static void USB_F401_ProcessRxStatus(uint32_t status)
{
    uint8_t ep = (uint8_t)(status & USB_F401_RXSTS_EPNUM_MASK);
    uint16_t count = (uint16_t)((status & USB_F401_RXSTS_BCNT_MASK) >>
                                USB_F401_RXSTS_BCNT_SHIFT);
    uint8_t packet_status = (uint8_t)((status & USB_F401_RXSTS_PKTSTS_MASK) >>
                                      USB_F401_RXSTS_PKTSTS_SHIFT);
    g_diag_last_rx_status = status;

    if (ep >= USB_F401_EP_COUNT)
    {
        USB_F401_ReadFifo(NULL, count, 0U, NULL);
        return;
    }

    g_diag_rx++;
    if ((packet_status == USB_F401_RXSTS_SETUP_DATA) && (ep == 0U))
    {
        uint8_t raw[8] = {0U};
        g_diag_setup++;
        USB_F401_ReadFifo(raw, count, sizeof(raw), NULL);
        if (count == 8U)
        {
            /* Dispatched on the STUP interrupt, when the stage is done. */
            (void)memcpy(g_usb_f401.setup, raw, sizeof(raw));
            g_usb_f401.setup_pending = 1U;
        }
    }
    else if (packet_status == USB_F401_RXSTS_OUT_DATA)
    {
        USB_F401_Transfer_t *transfer = &g_usb_f401.ep[ep].rx;
        uint16_t remaining = 0U;
        uint16_t copied = 0U;
        if ((transfer->active != 0U) && (count != 0U) &&
            (transfer->buffer != NULL) &&
            (transfer->transferred <= transfer->length))
        {
            remaining = (uint16_t)(transfer->length - transfer->transferred);
            USB_F401_ReadFifo(
                &transfer->buffer[transfer->transferred],
                count, remaining, &copied);
            transfer->transferred =
                (uint16_t)(transfer->transferred + copied);
        }
        else
        {
            USB_F401_ReadFifo(NULL, count, 0U, NULL);
        }
    }
    else if (count != 0U)
    {
        USB_F401_ReadFifo(NULL, count, 0U, NULL);
    }
}

static void USB_F401_HandleInInterrupt(uint8_t ep)
{
    USB_OTG_INEndpointTypeDef *in = USB_F401_IN_EP(ep);
    uint32_t flags = in->DIEPINT;
    USB_F401_Transfer_t *transfer = &g_usb_f401.ep[ep].tx;
    if (ep == 0U)
    {
        g_diag_ep0_in_flags = flags;
        g_diag_ep0_in_active = transfer->active;
        if ((flags & USB_F401_EPINT_AHBERR) != 0U) g_diag_ep0_in_ahberr++;
    }

    if ((flags & USB_F401_DIEPINT_TXFE) != 0U)
        USB_F401_FillInFifo(ep);

    if ((flags & USB_F401_EPINT_XFRC) != 0U)
    {
        USB_Event_t event;
        in->DIEPINT = USB_F401_EPINT_XFRC;
        if (transfer->active != 0U)
        {
            if (ep == 0U)
            {
                g_diag_ep0_in_complete++;
                g_diag_ep0_in_fifo_written = transfer->transferred;
            }
            transfer->active = 0U;
            (void)memset(&event, 0, sizeof(event));
            event.type = USB_EVENT_DATA_IN;
            event.endpoint_address = (uint8_t)(0x80U | ep);
            event.data_length = transfer->length;
            {
                USB_Status_t event_status = USB_Core_OnEvent(g_usb_f401.device, &event);
                if (ep == 0U)
                {
                    g_diag_ep0_in_event_result = (uint32_t)event_status;
                    g_diag_ep0_after_event_stage = g_usb_f401.device->control_stage;
                    g_diag_ep0_after_event_state = g_usb_f401.device->state;
                    g_diag_ep0_after_event_address = g_usb_f401.device->address;
                    g_diag_ep0_after_event_pending_address = g_usb_f401.device->control_pending_address;
                    g_diag_ep0_out_size = USB_F401_OUT_EP(0U)->DOEPTSIZ;
                    g_diag_ep0_out_ctl = USB_F401_OUT_EP(0U)->DOEPCTL;
                }
            }
        }
    }

    if ((flags & (USB_F401_EPINT_EPDISD | USB_F401_EPINT_AHBERR)) != 0U)
        in->DIEPINT = flags & (USB_F401_EPINT_EPDISD | USB_F401_EPINT_AHBERR);
}

static void USB_F401_HandleOutInterrupt(uint8_t ep)
{
    USB_OTG_OUTEndpointTypeDef *out = USB_F401_OUT_EP(ep);
    uint32_t flags = out->DOEPINT;
    USB_F401_Transfer_t *transfer = &g_usb_f401.ep[ep].rx;

    if (ep == 0U)
    {
        g_diag_ep0_out_flags = flags;
        g_diag_ep0_out_size = out->DOEPTSIZ;
        g_diag_ep0_out_ctl = out->DOEPCTL;
    }

    if ((flags & USB_F401_EPINT_XFRC) != 0U)
    {
        USB_Event_t event;
        out->DOEPINT = USB_F401_EPINT_XFRC;
        if (ep == 0U) g_diag_ep0_out_xfrc++;
        if (transfer->active != 0U)
        {
            transfer->active = 0U;
            (void)memset(&event, 0, sizeof(event));
            event.type = USB_EVENT_DATA_OUT;
            event.endpoint_address = ep;
            event.data_length = transfer->transferred;
            event.data = transfer->buffer;
            (void)USB_Core_OnEvent(g_usb_f401.device, &event);
            if (ep == 0U)
            {
                g_diag_ep0_after_event_stage = g_usb_f401.device->control_stage;
                g_diag_ep0_after_event_state = g_usb_f401.device->state;
                g_diag_ep0_after_event_address = g_usb_f401.device->address;
                g_diag_ep0_after_event_pending_address = g_usb_f401.device->control_pending_address;
            }
        }

        if ((ep == 0U) && (g_usb_f401.ep[0].rx.active == 0U) &&
            (g_usb_f401.ep[0].rx_open != 0U))
            USB_F401_ArmSetup();
    }

    if ((flags & (USB_F401_EPINT_EPDISD | USB_F401_EPINT_AHBERR)) != 0U)
        out->DOEPINT = flags & (USB_F401_EPINT_EPDISD | USB_F401_EPINT_AHBERR);

    /* After XFRC, so an older completion cannot hit the new request. */
    if ((flags & USB_F401_DOEPINT_STUP) != 0U)
    {
        out->DOEPINT = USB_F401_DOEPINT_STUP;
        if ((ep == 0U) && (g_usb_f401.setup_pending != 0U))
        {
            g_diag_stup++;
            g_usb_f401.setup_pending = 0U;
            USB_F401_OnSetupPacket(g_usb_f401.setup);
        }
    }
}

static void USB_F401_Reset(void)
{
    USB_Event_t event;
    uint32_t i;

    for (i = 0U; i < USB_F401_EP_COUNT; ++i)
    {
        g_usb_f401.ep[i].tx.active = 0U;
        g_usb_f401.ep[i].rx.active = 0U;
        g_usb_f401.ep[i].tx_open = 0U;
        g_usb_f401.ep[i].rx_open = 0U;
    }
    g_usb_f401.setup_pending = 0U;
    USB_F401_DEVICE->DIEPEMPMSK = 0U;
    USB_F401_DEVICE->DAINTMSK = 0U;
    g_usb_f401_dcfg_shadow &= ~USB_F401_DCFG_DAD_MASK;
    USB_F401_DEVICE->DCFG = g_usb_f401_dcfg_shadow;
    (void)USB_F401_FlushRxFifo();
    (void)USB_F401_FlushTxFifo(0x10U);

    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_BUS_RESET;
    event.speed = USB_SPEED_FULL;
    (void)USB_Core_OnEvent(g_usb_f401.device, &event);
}

static void USB_F401_IRQHandler(void *context)
{
    uint32_t pending;
    uint32_t guard = 0U;
    (void)context;

    if ((g_usb_f401.initialized == 0U) || (g_usb_f401.device == NULL))
        return;

    pending = USB_F401_GLOBAL->GINTSTS & USB_F401_GLOBAL->GINTMSK;

    if ((pending & USB_F401_GINT_USBRST) != 0U)
    {
        g_diag_reset++;
        USB_F401_GLOBAL->GINTSTS = USB_F401_GINT_USBRST;
        USB_F401_Reset();
    }

    if ((pending & USB_F401_GINT_ENUMDNE) != 0U)
    {
        g_diag_enum++;
        USB_F401_GLOBAL->GINTSTS = USB_F401_GINT_ENUMDNE;
    }

    while (((USB_F401_GLOBAL->GINTSTS & USB_F401_GINT_RXFLVL) != 0U) &&
           (guard++ < 64U))
    {
        uint32_t status = USB_F401_GLOBAL->GRXSTSP;
        USB_F401_ProcessRxStatus(status);
    }

    if ((pending & USB_F401_GINT_IEPINT) != 0U)
    {
        uint32_t daint = USB_F401_DEVICE->DAINT &
                         USB_F401_DEVICE->DAINTMSK & 0xFFFFUL;
        uint8_t ep;
        for (ep = 0U; ep < USB_F401_EP_COUNT; ++ep)
            if ((daint & (1UL << ep)) != 0U)
                USB_F401_HandleInInterrupt(ep);
    }

    if ((pending & USB_F401_GINT_OEPINT) != 0U)
    {
        uint32_t daint = (USB_F401_DEVICE->DAINT &
                          USB_F401_DEVICE->DAINTMSK) >> 16U;
        uint8_t ep;
        for (ep = 0U; ep < USB_F401_EP_COUNT; ++ep)
            if ((daint & (1UL << ep)) != 0U)
                USB_F401_HandleOutInterrupt(ep);
    }

    if ((pending & USB_F401_GINT_USBSUSP) != 0U)
    {
        USB_Event_t event = {0};
        USB_F401_GLOBAL->GINTSTS = USB_F401_GINT_USBSUSP;
        event.type = USB_EVENT_SUSPEND;
        (void)USB_Core_OnEvent(g_usb_f401.device, &event);
    }

    if ((pending & USB_F401_GINT_WKUINT) != 0U)
    {
        USB_Event_t event = {0};
        USB_F401_GLOBAL->GINTSTS = USB_F401_GINT_WKUINT;
        event.type = USB_EVENT_RESUME;
        (void)USB_Core_OnEvent(g_usb_f401.device, &event);
    }

    if ((pending & USB_F401_GINT_DISCINT) != 0U)
        USB_F401_GLOBAL->GINTSTS = USB_F401_GINT_DISCINT;
}

static const USB_HAL_Driver_t g_usb_f401_driver =
{
    USB_F401_Init,
    USB_F401_Deinit,
    USB_F401_Connect,
    USB_F401_Disconnect,
    USB_F401_SetAddress,
    USB_F401_EndpointOpen,
    USB_F401_EndpointClose,
    USB_F401_TransferSubmit,
    USB_F401_EndpointStall,
    USB_F401_EndpointClearStall,
    USB_F401_IRQHandler,
    USB_F401_TransferCancel
};

void USB_F401_OTG_FS_DebugPoll(void)
{
    uint32_t reset = g_diag_reset, enumeration = g_diag_enum;
    uint32_t rx = g_diag_rx, setup = g_diag_setup, stup = g_diag_stup;
    if ((reset != g_diag_report_reset) || (enumeration != g_diag_report_enum) ||
        (rx != g_diag_report_rx) || (setup != g_diag_report_setup) ||
        (stup != g_diag_report_stup))
    {
        LOG_INFO(LOG_MODULE_SYSTEM, "USB EVT reset=%lu enum=%lu rx=%lu setup=%lu stup=%lu",
                 (unsigned long)reset, (unsigned long)enumeration,
                 (unsigned long)rx, (unsigned long)setup, (unsigned long)stup);
        LOG_INFO(LOG_MODULE_SYSTEM, "USB REG GINTSTS=%08lX GRXSTSR=%08lX DCTL=%08lX DCFG=%08lX",
                 (unsigned long)USB_F401_GLOBAL->GINTSTS,
                 (unsigned long)USB_F401_GLOBAL->GRXSTSR,
                 (unsigned long)USB_F401_DEVICE->DCTL,
                 (unsigned long)USB_F401_DEVICE->DCFG);
        LOG_INFO(LOG_MODULE_SYSTEM,
                 "USB SETUP #%lu: %02lX %02lX %04lX %04lX %04lX result=%lu RXSTS=%08lX",
                 (unsigned long)g_diag_setup_count,
                 (unsigned long)(g_diag_last_setup0 & 0xFFUL),
                 (unsigned long)((g_diag_last_setup0 >> 8U) & 0xFFUL),
                 (unsigned long)((g_diag_last_setup0 >> 16U) & 0xFFFFUL),
                 (unsigned long)(g_diag_last_setup1 & 0xFFFFUL),
                 (unsigned long)((g_diag_last_setup1 >> 16U) & 0xFFFFUL),
                 (unsigned long)g_diag_last_setup_result,
                 (unsigned long)g_diag_last_rx_status);
        LOG_INFO(LOG_MODULE_SYSTEM,
                 "USB EP0 IN submit=%lu complete=%lu size=%08lX ctl=%08lX free=%lu written=%lu active=%lu",
                 (unsigned long)g_diag_ep0_in_submit,
                 (unsigned long)g_diag_ep0_in_complete,
                 (unsigned long)g_diag_ep0_in_size,
                 (unsigned long)g_diag_ep0_in_ctl,
                 (unsigned long)g_diag_ep0_in_fifo_free,
                 (unsigned long)g_diag_ep0_in_fifo_written,
                 (unsigned long)g_diag_ep0_in_active);
        LOG_INFO(LOG_MODULE_SYSTEM,
                 "USB EP0 IRQ flags=%08lX AHBERR=%lu",
                 (unsigned long)g_diag_ep0_in_flags,
                 (unsigned long)g_diag_ep0_in_ahberr);
        LOG_INFO(LOG_MODULE_SYSTEM,
                 "USB EP0 OUT XFRC=%lu setup-arm=%lu skipped=%lu pre-size=%08lX pre-ctl=%08lX flags=%08lX DOEPTSIZ=%08lX DOEPCTL=%08lX",
                 (unsigned long)g_diag_ep0_out_xfrc,
                 (unsigned long)g_diag_ep0_setup_arm,
                 (unsigned long)g_diag_ep0_setup_arm_skip,
                 (unsigned long)g_diag_ep0_setup_arm_pre_size,
                 (unsigned long)g_diag_ep0_setup_arm_pre_ctl,
                 (unsigned long)g_diag_ep0_out_flags,
                 (unsigned long)g_diag_ep0_out_size,
                 (unsigned long)g_diag_ep0_out_ctl);
        LOG_INFO(LOG_MODULE_SYSTEM,
                 "USB EP0 state stage=%lu state=%lu address=%lu pending-address=%lu",
                 (unsigned long)g_diag_ep0_after_event_stage,
                 (unsigned long)g_diag_ep0_after_event_state,
                 (unsigned long)g_diag_ep0_after_event_address,
                 (unsigned long)g_diag_ep0_after_event_pending_address);
        LOG_INFO(LOG_MODULE_SYSTEM,
                 "USB ADDRESS count=%lu value=%lu DCFG-shadow=%08lX EP0-event-result=%lu",
                 (unsigned long)g_diag_set_address_count,
                 (unsigned long)g_diag_set_address_value,
                 (unsigned long)g_usb_f401_dcfg_shadow,
                 (unsigned long)g_diag_ep0_in_event_result);
        g_diag_report_reset = reset; g_diag_report_enum = enumeration;
        g_diag_report_rx = rx; g_diag_report_setup = setup;
        g_diag_report_stup = stup;
    }
}

const USB_HAL_Driver_t *USB_F401_OTG_FS_GetDriver(void)
{
    return &g_usb_f401_driver;
}

void OTG_FS_IRQHandler(void)
{
    USB_F401_IRQHandler(NULL);
}
