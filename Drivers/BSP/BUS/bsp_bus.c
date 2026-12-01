#include "bsp_bus.h"
#include "main.h"

/* The SCM0003-MB02 level shifter crosses the camera I2C signals:
 * sensor SCL is PD4 and sensor SDA is PD14. I2C2 cannot swap these pins, so
 * the camera middleware uses the bit-banged bus already validated in 004. */
#define CAMERA_I2C_PORT         CAM_I2C_SCL_GPIO_Port
#define CAMERA_I2C_SCL_PIN      CAM_I2C_SCL_Pin
#define CAMERA_I2C_SDA_PIN      CAM_I2C_SDA_Pin
#define CAMERA_I2C_HZ           100000U
#define CAMERA_I2C_STRETCH_MAX  1000U

static uint32_t camera_i2c_half_cycles;
static uint8_t camera_i2c_init_counter;

volatile int32_t g_991_camera_i2c_status;
volatile uint16_t g_991_camera_i2c_address;
volatile uint16_t g_991_camera_i2c_register;
volatile uint8_t g_991_camera_i2c_data;

static inline void camera_i2c_delay(void)
{
    uint32_t start = DWT->CYCCNT;

    while ((DWT->CYCCNT - start) < camera_i2c_half_cycles)
    {
    }
}

static inline void camera_i2c_scl(uint32_t level)
{
    CAMERA_I2C_PORT->BSRR = level ? CAMERA_I2C_SCL_PIN :
                                    ((uint32_t)CAMERA_I2C_SCL_PIN << 16);
}

static inline void camera_i2c_sda(uint32_t level)
{
    CAMERA_I2C_PORT->BSRR = level ? CAMERA_I2C_SDA_PIN :
                                    ((uint32_t)CAMERA_I2C_SDA_PIN << 16);
}

static inline uint32_t camera_i2c_sda_read(void)
{
    return (CAMERA_I2C_PORT->IDR & CAMERA_I2C_SDA_PIN) ? 1U : 0U;
}

static uint8_t camera_i2c_scl_high(void)
{
    uint32_t timeout = CAMERA_I2C_STRETCH_MAX;

    camera_i2c_scl(1U);
    while ((CAMERA_I2C_PORT->IDR & CAMERA_I2C_SCL_PIN) == 0U)
    {
        if (timeout-- == 0U)
        {
            return 0U;
        }
        camera_i2c_delay();
    }

    return 1U;
}

static uint8_t camera_i2c_start(void)
{
    camera_i2c_sda(1U);
    if (camera_i2c_scl_high() == 0U)
    {
        return 0U;
    }
    camera_i2c_delay();
    camera_i2c_sda(0U);
    camera_i2c_delay();
    camera_i2c_scl(0U);
    camera_i2c_delay();

    return 1U;
}

static void camera_i2c_stop(void)
{
    camera_i2c_sda(0U);
    camera_i2c_delay();
    (void)camera_i2c_scl_high();
    camera_i2c_delay();
    camera_i2c_sda(1U);
    camera_i2c_delay();
}

static uint8_t camera_i2c_write_byte(uint8_t byte)
{
    uint8_t ack;

    for (uint32_t bit = 0U; bit < 8U; bit++)
    {
        camera_i2c_sda((byte & 0x80U) != 0U);
        byte <<= 1;
        camera_i2c_delay();
        if (camera_i2c_scl_high() == 0U)
        {
            return 0U;
        }
        camera_i2c_delay();
        camera_i2c_scl(0U);
    }

    camera_i2c_sda(1U);
    camera_i2c_delay();
    if (camera_i2c_scl_high() == 0U)
    {
        return 0U;
    }
    camera_i2c_delay();
    ack = (camera_i2c_sda_read() == 0U);
    camera_i2c_scl(0U);
    camera_i2c_delay();

    return ack;
}

static uint8_t camera_i2c_read_byte(uint8_t acknowledge)
{
    uint8_t byte = 0U;

    camera_i2c_sda(1U);
    for (uint32_t bit = 0U; bit < 8U; bit++)
    {
        camera_i2c_delay();
        (void)camera_i2c_scl_high();
        camera_i2c_delay();
        byte = (uint8_t)((byte << 1) | camera_i2c_sda_read());
        camera_i2c_scl(0U);
    }

    camera_i2c_sda(acknowledge ? 0U : 1U);
    camera_i2c_delay();
    (void)camera_i2c_scl_high();
    camera_i2c_delay();
    camera_i2c_scl(0U);
    camera_i2c_delay();
    camera_i2c_sda(1U);

    return byte;
}

int32_t bsp_i2c2_init(void)
{
    uint32_t pulse;

    if (camera_i2c_init_counter++ != 0U)
    {
        return 0;
    }

    DCB->DEMCR |= DCB_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    camera_i2c_half_cycles = HAL_RCC_GetCpuClockFreq() / (2U * CAMERA_I2C_HZ);
    camera_i2c_scl(1U);
    camera_i2c_sda(1U);

    for (pulse = 0U; (pulse < 9U) && (camera_i2c_sda_read() == 0U); pulse++)
    {
        camera_i2c_scl(0U);
        camera_i2c_delay();
        camera_i2c_scl(1U);
        camera_i2c_delay();
    }

    g_991_camera_i2c_status = 1;
    return 0;
}

int32_t bsp_i2c2_deinit(void)
{
    if (camera_i2c_init_counter != 0U)
    {
        camera_i2c_init_counter--;
    }
    return 0;
}

int32_t bsp_i2c2_write_reg16(uint16_t address, uint16_t reg,
                             uint8_t *data, uint16_t length)
{
    uint8_t ok;

    g_991_camera_i2c_address = address;
    g_991_camera_i2c_register = reg;
    g_991_camera_i2c_status = 30;

    ok = camera_i2c_start();
    if (ok == 0U)
    {
        g_991_camera_i2c_status = -30;
    }
    else if (camera_i2c_write_byte((uint8_t)(address & 0xFEU)) == 0U)
    {
        ok = 0U;
        g_991_camera_i2c_status = -31;
    }
    else if (camera_i2c_write_byte((uint8_t)(reg >> 8)) == 0U)
    {
        ok = 0U;
        g_991_camera_i2c_status = -32;
    }
    else if (camera_i2c_write_byte((uint8_t)reg) == 0U)
    {
        ok = 0U;
        g_991_camera_i2c_status = -33;
    }

    for (uint16_t index = 0U; ok && (index < length); index++)
    {
        ok = camera_i2c_write_byte(data[index]);
        if (ok == 0U)
        {
            g_991_camera_i2c_status = -34;
        }
    }
    camera_i2c_stop();

    if (ok != 0U)
    {
        g_991_camera_i2c_status = 40;
    }

    return ok ? 0 : -1;
}

int32_t bsp_i2c2_read_reg16(uint16_t address, uint16_t reg,
                            uint8_t *data, uint16_t length)
{
    uint8_t ok;

    g_991_camera_i2c_address = address;
    g_991_camera_i2c_register = reg;
    g_991_camera_i2c_status = 10;

    ok = camera_i2c_start();
    if (ok == 0U)
    {
        g_991_camera_i2c_status = -10;
    }
    else if (camera_i2c_write_byte((uint8_t)(address & 0xFEU)) == 0U)
    {
        ok = 0U;
        g_991_camera_i2c_status = -11;
    }
    else if (camera_i2c_write_byte((uint8_t)(reg >> 8)) == 0U)
    {
        ok = 0U;
        g_991_camera_i2c_status = -12;
    }
    else if (camera_i2c_write_byte((uint8_t)reg) == 0U)
    {
        ok = 0U;
        g_991_camera_i2c_status = -13;
    }
    else if (camera_i2c_start() == 0U)
    {
        ok = 0U;
        g_991_camera_i2c_status = -14;
    }
    else if (camera_i2c_write_byte((uint8_t)(address | 0x01U)) == 0U)
    {
        ok = 0U;
        g_991_camera_i2c_status = -15;
    }

    for (uint16_t index = 0U; ok && (index < length); index++)
    {
        data[index] = camera_i2c_read_byte((index + 1U) < length);
    }
    camera_i2c_stop();

    if (ok != 0U)
    {
        if (length != 0U)
        {
            g_991_camera_i2c_data = data[0];
        }
        g_991_camera_i2c_status = 20;
    }

    return ok ? 0 : -1;
}

int32_t bsp_bus_get_tick(void)
{
    return (int32_t)HAL_GetTick();
}
