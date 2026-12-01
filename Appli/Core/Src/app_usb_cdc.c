#include "app_usb_cdc.h"

#include "main.h"
#include "ux_api.h"
#include "ux_device_class_cdc_acm.h"
#include "ux_device_descriptors.h"
#include "ux_dcd_stm32.h"

#include <string.h>

#define APP_USBX_MEMORY_SIZE 16384U
#define APP_USB_CDC_TX_CHUNK 256U

static PCD_HandleTypeDef usb_pcd;
static UCHAR usbx_memory[APP_USBX_MEMORY_SIZE] __attribute__((aligned(32)));
static UX_SLAVE_CLASS_CDC_ACM *cdc_instance;

volatile int32_t g_991_usb_cdc_state;
volatile int32_t g_991_usb_cdc_ready_reason;
volatile uint32_t g_991_usb_cdc_tx_count;
volatile uint32_t g_991_usb_cdc_irq_count;
volatile uint32_t g_991_usb_cdc_last_irq_status;

static VOID app_usb_cdc_activate(VOID *instance)
{
    cdc_instance = (UX_SLAVE_CLASS_CDC_ACM *)instance;
    g_991_usb_cdc_state = 3;
    g_991_usb_cdc_ready_reason = 1;
}

static VOID app_usb_cdc_deactivate(VOID *instance)
{
    (void)instance;
    cdc_instance = UX_NULL;
    g_991_usb_cdc_state = (cdc_instance != UX_NULL) ? 3 : 2;
    g_991_usb_cdc_ready_reason = -6;
}

static VOID app_usb_cdc_parameter_change(VOID *instance)
{
    (void)instance;
}

static int32_t app_usb_cdc_has_in_endpoint(
    const UX_SLAVE_CLASS_CDC_ACM *instance)
{
    UX_SLAVE_ENDPOINT *endpoint;

    if ((instance == UX_NULL)
        || (instance->ux_slave_class_cdc_acm_interface == UX_NULL))
    {
        return 0;
    }

    endpoint = instance->ux_slave_class_cdc_acm_interface
                   ->ux_slave_interface_first_endpoint;
    while (endpoint != UX_NULL)
    {
        if ((endpoint->ux_slave_endpoint_descriptor.bEndpointAddress
             & UX_ENDPOINT_DIRECTION) == UX_ENDPOINT_IN)
        {
            return 1;
        }
        endpoint = endpoint->ux_slave_endpoint_next_endpoint;
    }

    return 0;
}

static void app_usb_cdc_refresh_instance(void)
{
    UX_SLAVE_CLASS *class_instance;
    UX_SLAVE_CLASS_CDC_ACM *candidate;

    if (cdc_instance != UX_NULL)
    {
        if (app_usb_cdc_has_in_endpoint(cdc_instance))
        {
            g_991_usb_cdc_state = 3;
            g_991_usb_cdc_ready_reason = 1;
            return;
        }
        cdc_instance = UX_NULL;
        g_991_usb_cdc_state = 2;
        g_991_usb_cdc_ready_reason = -7;
    }
    if (_ux_system_slave == UX_NULL)
    {
        g_991_usb_cdc_ready_reason = -1;
        return;
    }
    if (_ux_system_slave->ux_system_slave_device.ux_slave_device_state
        != UX_DEVICE_CONFIGURED)
    {
        g_991_usb_cdc_ready_reason = -2;
        return;
    }

    class_instance = &_ux_system_slave->ux_system_slave_class_array[0];
    if (class_instance->ux_slave_class_status != UX_USED)
    {
        g_991_usb_cdc_ready_reason = -3;
        return;
    }
    if (class_instance->ux_slave_class_instance == UX_NULL)
    {
        g_991_usb_cdc_ready_reason = -4;
        return;
    }

    candidate = (UX_SLAVE_CLASS_CDC_ACM *)
        class_instance->ux_slave_class_instance;
    if (candidate->ux_slave_class_cdc_acm_interface == UX_NULL)
    {
        g_991_usb_cdc_ready_reason = -5;
        return;
    }
    if (!app_usb_cdc_has_in_endpoint(candidate))
    {
        g_991_usb_cdc_ready_reason = -7;
        return;
    }

    cdc_instance = candidate;
    g_991_usb_cdc_state = 3;
    g_991_usb_cdc_ready_reason = 2;
}

int32_t app_usb_cdc_start(void)
{
    RCC_OscInitTypeDef oscillator = {0};
    RCC_PeriphCLKInitTypeDef peripheral_clock = {0};
    UCHAR *framework_hs;
    UCHAR *framework_fs;
    UCHAR *string_framework;
    UCHAR *language_framework;
    ULONG framework_hs_length;
    ULONG framework_fs_length;
    ULONG string_framework_length;
    ULONG language_framework_length;
    ULONG configuration_number;
    ULONG interface_number;
    UX_SLAVE_CLASS_CDC_ACM_PARAMETER parameter = {0};

    if (g_991_usb_cdc_state > 0)
    {
        return 0;
    }

    g_991_usb_cdc_state = 1;
    g_991_usb_cdc_ready_reason = 0;
    g_991_usb_cdc_irq_count = 0U;
    g_991_usb_cdc_last_irq_status = 0U;

    oscillator.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    oscillator.HSEState = RCC_HSE_ON;
    if (HAL_RCC_OscConfig(&oscillator) != HAL_OK)
    {
        g_991_usb_cdc_state = -7;
        return -1;
    }

    peripheral_clock.PeriphClockSelection = RCC_PERIPHCLK_USBOTGHS1;
    peripheral_clock.UsbPhy1ClockSelection =
        RCC_USBPHY1CLKSOURCE_HSE_DIV2;
    peripheral_clock.UsbOtgHs1ClockSelection =
        RCC_USBOTGHS1CLKSOURCE_OTGPHY1;
    if (HAL_RCCEx_PeriphCLKConfig(&peripheral_clock) != HAL_OK)
    {
        g_991_usb_cdc_state = -8;
        return -1;
    }

    if (ux_system_initialize(usbx_memory, sizeof(usbx_memory), UX_NULL, 0U)
        != UX_SUCCESS)
    {
        g_991_usb_cdc_state = -1;
        return -1;
    }

    framework_hs = USBD_Get_Device_Framework_Speed(
        USBD_HIGH_SPEED, &framework_hs_length);
    framework_fs = USBD_Get_Device_Framework_Speed(
        USBD_FULL_SPEED, &framework_fs_length);
    string_framework = USBD_Get_String_Framework(&string_framework_length);
    language_framework = USBD_Get_Language_Id_Framework(
        &language_framework_length);

    if (ux_device_stack_initialize(
            framework_hs, framework_hs_length,
            framework_fs, framework_fs_length,
            string_framework, string_framework_length,
            language_framework, language_framework_length,
            UX_NULL) != UX_SUCCESS)
    {
        g_991_usb_cdc_state = -2;
        return -1;
    }

    configuration_number = USBD_Get_Configuration_Number(
        CLASS_TYPE_CDC_ACM, 0U);
    interface_number = USBD_Get_Interface_Number(CLASS_TYPE_CDC_ACM, 0U);
    parameter.ux_slave_class_cdc_acm_instance_activate =
        app_usb_cdc_activate;
    parameter.ux_slave_class_cdc_acm_instance_deactivate =
        app_usb_cdc_deactivate;
    parameter.ux_slave_class_cdc_acm_parameter_change =
        app_usb_cdc_parameter_change;

    if (ux_device_stack_class_register(
            _ux_system_slave_class_cdc_acm_name,
            ux_device_class_cdc_acm_entry,
            configuration_number,
            interface_number,
            &parameter) != UX_SUCCESS)
    {
        g_991_usb_cdc_state = -3;
        return -1;
    }

    memset(&usb_pcd, 0, sizeof(usb_pcd));
    usb_pcd.Instance = USB1_OTG_HS;
    usb_pcd.Init.dev_endpoints = 9U;
    usb_pcd.Init.speed = PCD_SPEED_HIGH;
    usb_pcd.Init.phy_itface = USB_OTG_HS_EMBEDDED_PHY;
    usb_pcd.Init.Sof_enable = DISABLE;
    usb_pcd.Init.low_power_enable = DISABLE;
    usb_pcd.Init.lpm_enable = DISABLE;
    usb_pcd.Init.use_dedicated_ep1 = DISABLE;
    usb_pcd.Init.vbus_sensing_enable = DISABLE;
    usb_pcd.Init.dma_enable = DISABLE;
    usb_pcd.Init.use_external_vbus = DISABLE;

    if (HAL_PCD_Init(&usb_pcd) != HAL_OK)
    {
        g_991_usb_cdc_state = -4;
        return -1;
    }

    HAL_PCDEx_SetRxFiFo(&usb_pcd, 0x200U);
    HAL_PCDEx_SetTxFiFo(&usb_pcd, 0U, 0x40U);
    HAL_PCDEx_SetTxFiFo(&usb_pcd, 1U, 0x100U);
    HAL_PCDEx_SetTxFiFo(&usb_pcd, 2U, 0x20U);

    if (ux_dcd_stm32_initialize((ULONG)USB1_OTG_HS, (ULONG)&usb_pcd)
        != UX_SUCCESS)
    {
        g_991_usb_cdc_state = -5;
        return -1;
    }

    g_991_usb_cdc_state = 2;
    if (HAL_PCD_Start(&usb_pcd) != HAL_OK)
    {
        g_991_usb_cdc_state = -6;
        return -1;
    }

    return 0;
}

int32_t app_usb_cdc_is_ready(void)
{
    app_usb_cdc_refresh_instance();
    return (cdc_instance != UX_NULL) && (g_991_usb_cdc_state == 3);
}

int32_t app_usb_cdc_write(const void *data, uint32_t length)
{
    UX_SLAVE_CLASS_CDC_ACM *instance;
    const UCHAR *cursor = (const UCHAR *)data;

    app_usb_cdc_refresh_instance();
    instance = cdc_instance;

    if ((instance == UX_NULL) || (data == NULL)
        || !app_usb_cdc_has_in_endpoint(instance))
    {
        return -1;
    }

    while (length > 0U)
    {
        ULONG actual_length = 0U;
        ULONG chunk = (length > APP_USB_CDC_TX_CHUNK)
                          ? APP_USB_CDC_TX_CHUNK
                          : length;

        if ((ux_device_class_cdc_acm_write(
                 instance, (UCHAR *)cursor, chunk, &actual_length)
             != UX_SUCCESS)
            || (actual_length != chunk))
        {
            return -1;
        }

        cursor += actual_length;
        length -= actual_length;
        g_991_usb_cdc_tx_count += actual_length;
    }

    return 0;
}

void app_usb_cdc_irq_handler(void)
{
    g_991_usb_cdc_last_irq_status = usb_pcd.Instance->GINTSTS;
    g_991_usb_cdc_irq_count++;
    HAL_PCD_IRQHandler(&usb_pcd);
}

void HAL_PCD_MspInit(PCD_HandleTypeDef *hpcd)
{
    if (hpcd->Instance != USB1_OTG_HS)
    {
        return;
    }

    __HAL_RCC_PWR_CLK_ENABLE();
    HAL_PWREx_EnableVddUSBVMEN();
    while (__HAL_PWR_GET_FLAG(PWR_FLAG_USB33RDY) == 0U)
    {
    }
    HAL_PWREx_EnableVddUSB();

    __HAL_RCC_USB1_OTG_HS_CLK_ENABLE();
    HAL_Delay(1U);
    USB1_HS_PHYC->USBPHYC_CR &= ~USB_USBPHYC_CR_FSEL;
    USB1_HS_PHYC->USBPHYC_CR |= USB_USBPHYC_CR_OTGDISABLE0
                               | USB_USBPHYC_CR_FSEL_1
                               | USB_USBPHYC_CR_CMN
                               | USB_USBPHYC_CR_RETENABLEN1;
    __HAL_RCC_USB1_OTG_HS_PHY_CLK_ENABLE();

    HAL_NVIC_SetPriority(USB1_OTG_HS_IRQn, 0U, 0U);
    HAL_NVIC_EnableIRQ(USB1_OTG_HS_IRQn);
}
