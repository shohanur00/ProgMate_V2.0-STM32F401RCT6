#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "cdc_descriptors.h"

static const CDC_DescriptorIdentity_t identity = {
    0xFFFFU, 0x0001U, 0x0100U,
    "ProgMate", "ProgMate PM-01 USB CDC", "PM01-0001"
};

static void test_device_descriptor(void)
{
    const uint8_t *d = NULL;
    uint16_t n = 0U;

    assert(CDC_Descriptors_Get((void *)&identity,
        CDC_DESCRIPTOR_TYPE_DEVICE, 0U, 0U, &d, &n) == USB_STATUS_OK);
    assert(d != NULL && n == 18U);
    assert(d[0] == 18U && d[1] == 1U);
    assert(d[2] == 0x00U && d[3] == 0x02U);
    assert(d[4] == 0xEFU && d[5] == 2U && d[6] == 1U);
    assert(d[7] == 64U);
    assert(d[8] == 0xFFU && d[9] == 0xFFU);
    assert(d[10] == 0x01U && d[11] == 0x00U);
    assert(d[17] == 1U);
}

static void test_configuration_descriptor(void)
{
    const uint8_t *d = NULL;
    uint16_t n = 0U;
    uint16_t total;
    uint8_t interfaces = 0U;
    uint8_t endpoint_seen = 0U;
    uint16_t i = 0U;

    assert(CDC_Descriptors_Get((void *)&identity,
        CDC_DESCRIPTOR_TYPE_CONFIGURATION, 0U, 0U, &d, &n) == USB_STATUS_OK);
    assert(d != NULL && n >= 9U);
    assert(d[0] == 9U && d[1] == 2U);
    total = (uint16_t)d[2] | ((uint16_t)d[3] << 8U);
    assert(total == n);
    assert(d[4] == 2U);
    assert(d[5] == CDC_ACM_CONFIGURATION_VALUE);
    assert(d[7] == 0x80U);

    while (i < n)
    {
        uint8_t length = d[i];
        uint8_t type;
        assert(length >= 2U);
        assert((uint16_t)(i + length) <= n);
        type = d[i + 1U];
        if (type == 4U) interfaces++;
        if (type == 5U)
        {
            assert(length == 7U);
            if (d[i + 2U] == CDC_ACM_EP_NOTIFICATION) endpoint_seen |= 1U;
            if (d[i + 2U] == CDC_ACM_EP_DATA_OUT) endpoint_seen |= 2U;
            if (d[i + 2U] == CDC_ACM_EP_DATA_IN) endpoint_seen |= 4U;
        }
        i = (uint16_t)(i + length);
    }

    assert(interfaces == 2U);
    assert(endpoint_seen == 7U);
}

static void test_string_descriptors(void)
{
    const uint8_t *d = NULL;
    uint16_t n = 0U;

    assert(CDC_Descriptors_Get((void *)&identity,
        CDC_DESCRIPTOR_TYPE_STRING, 0U, 0U, &d, &n) == USB_STATUS_OK);
    assert(n == 4U && d[2] == 0x09U && d[3] == 0x04U);

    assert(CDC_Descriptors_Get((void *)&identity,
        CDC_DESCRIPTOR_TYPE_STRING, 1U, 0x0409U, &d, &n) == USB_STATUS_OK);
    assert(n == 18U && d[1] == CDC_DESCRIPTOR_TYPE_STRING);

    assert(CDC_Descriptors_Get((void *)&identity,
        CDC_DESCRIPTOR_TYPE_STRING, 2U, 0x0409U, &d, &n) == USB_STATUS_OK);
    assert(n > 2U && d[1] == CDC_DESCRIPTOR_TYPE_STRING);

    assert(CDC_Descriptors_Get((void *)&identity,
        CDC_DESCRIPTOR_TYPE_STRING, 2U, 0x0411U, &d, &n) == USB_STATUS_UNSUPPORTED);
}

int main(void)
{
    test_device_descriptor();
    test_configuration_descriptor();
    test_string_descriptors();
    puts("USB CDC descriptor tests: PASS");
    return 0;
}
