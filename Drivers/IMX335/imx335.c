/**
 ****************************************************************************************************
 * @file        imx335.c
 * @author      正点原子团队(ALIENTEK)
 * @version     V1.0
 * @date        2025-01-13
 * @brief       IMX335驱动代码
 * @license     Copyright (c) 2020-2032, 广州市星翼电子科技有限公司
 ****************************************************************************************************
 * @attention
 * 
 * 实验平台:正点原子 N647开发板
 * 在线视频:www.yuanzige.com
 * 技术论坛:www.openedv.com
 * 公司网址:www.alientek.com
 * 购买地址:openedv.taobao.com
 * 
 ****************************************************************************************************
 */

#include "imx335.h"
#include "STM32_IMX335/imx335.h"
#include "isp_api.h"
#include "isp_param_conf.h"

/* The camera I2C lines are crossed by the level shifter on the SCM0003-MB02 baseboard (Q7/Q2):
 * camera SCL is wired to PD4 (I2C2_SDA) and camera SDA to PD14 (I2C2_SCL). The I2C2 peripheral cannot
 * swap its pins, so the sensor bus is bit-banged (open-drain, ~100 kHz) on these two pins instead. */
#define IMX335_I2C_PORT         CAM_I2C_SCL_GPIO_Port   /* SCL and SDA are both on GPIOD */
#define IMX335_I2C_SCL_PIN      CAM_I2C_SCL_Pin
#define IMX335_I2C_SDA_PIN      CAM_I2C_SDA_Pin
#define IMX335_I2C_HZ           100000U
#define IMX335_I2C_STRETCH_MAX  1000U   /* half-periods to wait for a stretched SCL */

static uint32_t imx335_i2c_half_cycles;

extern DCMIPP_HandleTypeDef hdcmipp; /* defined in main.c, configured by MX_DCMIPP_Init() */
static __IO uint32_t imx335_capture_frame_count = 0;
static IMX335_Object_t imx335_object = {0};
static ISP_HandleTypeDef imx335_hisp = {0};
static int32_t imx335_isp_gain;
static int32_t imx335_isp_exposure;

static uint8_t imx335_dcmipp_init(void);
static void imx335_i2c_init(void);
static int32_t imx335_io_init(void);
static int32_t imx335_io_deinit(void);
static int32_t imx335_io_writereg(uint16_t dev_addr, uint16_t reg, uint8_t *data, uint16_t length);
static int32_t imx335_io_readreg(uint16_t dev_addr, uint16_t reg, uint8_t *data, uint16_t length);
static int32_t imx335_io_gettick(void);
static ISP_StatusTypeDef imx335_get_sensor_info_helper(uint32_t instance, ISP_SensorInfoTypeDef *sensor_info);
static ISP_StatusTypeDef imx335_set_sensor_gain_helper(uint32_t instance, int32_t gain);
static ISP_StatusTypeDef imx335_get_sensor_gain_helper(uint32_t instance, int32_t *gain);
static ISP_StatusTypeDef imx335_set_sensor_exposure_helper(uint32_t instance, int32_t exposure);
static ISP_StatusTypeDef imx335_get_sensor_exposure_helper(uint32_t instance, int32_t *exposure);

/**
 * @brief   初始化IMX335
 * @param   无
 * @retval  初始化结果
 * @arg     0: 初始化成功
 * @arg     1: 初始化失败
 */
uint8_t imx335_init(void)
{
    IMX335_IO_t imx335_io_struct = {0};
    uint32_t id;
    ISP_AppliHelpersTypeDef isp_appli_helpers_struct = {0};
    ISP_StatAreaTypeDef isp_stat_area_struct = {0};

    imx335_i2c_init();

    if (imx335_dcmipp_init() != 0)
    {
        return 1;
    }

    imx335_io_struct.Init = imx335_io_init;
    imx335_io_struct.DeInit = imx335_io_deinit;
    imx335_io_struct.Address = IMX335_ADDR;
    imx335_io_struct.WriteReg = imx335_io_writereg;
    imx335_io_struct.ReadReg = imx335_io_readreg;
    imx335_io_struct.GetTick = imx335_io_gettick;
    if (IMX335_RegisterBusIO(&imx335_object, &imx335_io_struct) != IMX335_OK)
    {
        return 1;
    }
    else if (IMX335_ReadID(&imx335_object, &id) != IMX335_OK)
    {
        return 1;
    }
    else
    {
        if (id != (uint32_t)IMX335_ID)
        {
            return 1;
        }
        else
        {
            if (IMX335_Init(&imx335_object, IMX335_R2592_1944, IMX335_RAW_RGGB10) != IMX335_OK)
            {
                return 1;
            }
            else if (IMX335_SetFrequency(&imx335_object, IMX335_INCK_37MHZ) != IMX335_OK)
            {
                return 1;
            }
        }
    }

    isp_appli_helpers_struct.GetSensorInfo = imx335_get_sensor_info_helper;
    isp_appli_helpers_struct.SetSensorGain = imx335_set_sensor_gain_helper;
    isp_appli_helpers_struct.GetSensorGain = imx335_get_sensor_gain_helper;
    isp_appli_helpers_struct.SetSensorExposure = imx335_set_sensor_exposure_helper;
    isp_appli_helpers_struct.GetSensorExposure = imx335_get_sensor_exposure_helper;
    isp_stat_area_struct.X0 = 0;
    isp_stat_area_struct.Y0 = 0;
    isp_stat_area_struct.XSize = 2592;
    isp_stat_area_struct.YSize = 1944;
    ISP_Init(&imx335_hisp, &hdcmipp, 0, &isp_appli_helpers_struct, &isp_stat_area_struct, ISP_IQParamCacheInit[0]);

    if (ISP_Start(&imx335_hisp) != ISP_OK)
    {
        return 1;
    }

    return 0;
}

/**
 * @brief   IMX335采集图像
 * @param   无
 * @retval  采集结果
 * @arg     0: 采集成功
 * @arg     1: 采集失败
 */
uint8_t imx335_get_capture(uint32_t address)
{
    imx335_capture_frame_count = 0;
    if (HAL_DCMIPP_CSI_PIPE_Start(&hdcmipp, DCMIPP_PIPE1, DCMIPP_VIRTUAL_CHANNEL0, address, DCMIPP_MODE_SNAPSHOT) != HAL_OK)
    {
        return 1;
    }

    return 0;
}

/**
 * @brief   启动IMX335采集图像
 * @param   无
 * @retval  启动结果
 * @arg     0: 启动成功
 * @arg     1: 启动失败
 */
uint8_t imx335_start_capture(uint32_t address)
{
    imx335_capture_frame_count = 0;
    if (HAL_DCMIPP_CSI_PIPE_Start(&hdcmipp, DCMIPP_PIPE1, DCMIPP_VIRTUAL_CHANNEL0, address, DCMIPP_MODE_CONTINUOUS) != HAL_OK)
    {
        return 1;
    }

    return 0;
}

/**
 * @brief   停止IMX335采集图像
 * @param   无
 * @retval  无
 */
void imx335_stop_capture(void)
{
    HAL_DCMIPP_CSI_PIPE_Stop(&hdcmipp, DCMIPP_PIPE1, DCMIPP_VIRTUAL_CHANNEL0);
}

/**
 * @brief   获取IMX335采集帧数
 * @param   无
 * @retval  帧数
 */
uint32_t imx335_get_capture_frame_count(void)
{
    return imx335_capture_frame_count;
}

/**
 * @brief   IMX335 ISP后台处理函数
 * @param   无
 * @retval  处理结果
 * @arg     0: 处理成功
 * @arg     1: 处理失败
 */
uint8_t imx335_isp_background_process(void)
{
    if (ISP_BackgroundProcess(&imx335_hisp) != ISP_OK)
    {
        return 1;
    }

    return 0;
}

/**
 * @brief   IMX335 DCMIPP pipe 帧事件回调函数
 * @param   pHdcmipp: DCMIPP句柄指针
 * @param   pipe: DCMIPP pipe号
 * @retval  无
 */
void imx335_dcmipp_pipe_frame_cb(DCMIPP_HandleTypeDef *hdcmipp, uint32_t pipe)
{
    UNUSED(hdcmipp);
    UNUSED(pipe);

    imx335_capture_frame_count++;
}

/**
 * @brief   IMX335 DCMIPP pipe Vsync事件回调函数
 * @param   pHdcmipp: DCMIPP句柄指针
 * @param   pipe: DCMIPP pipe号
 * @retval  无
 */
void imx335_dcmipp_pipe_vsync_cb(DCMIPP_HandleTypeDef *hdcmipp, uint32_t pipe)
{
    UNUSED(hdcmipp);

    switch (pipe)
    {
        case DCMIPP_PIPE0:
        {
            ISP_IncDumpFrameId(&imx335_hisp);
            break;
        }
        case DCMIPP_PIPE1:
        {
            ISP_IncMainFrameId(&imx335_hisp);
            ISP_GatherStatistics(&imx335_hisp);
            break;
        }
        case DCMIPP_PIPE2:
        {
            ISP_IncAncillaryFrameId(&imx335_hisp);
            break;
        }
    }
}

/**
 * @brief   初始化IMX335 DCMIPP
 * @param   无
 * @retval  初始化结果
 * @arg     0: 初始化成功
 * @arg     1: 初始化失败
 */
static uint8_t imx335_dcmipp_init(void)
{
    DCMIPP_DownsizeTypeDef dcmipp_down_size_struct = {0};

    IMX335_PWDN(1);
    IMX335_RST(0);
    HAL_Delay(200);

    IMX335_RST(1);
    HAL_Delay(3);

    /* DCMIPP, CSI and pipe 1 (2 lanes, RAW10, RGB565, pitch 1600) are set up by MX_DCMIPP_Init();
     * only the downsize block is not generated by CubeMX. */
    dcmipp_down_size_struct.VSize = 480;
    dcmipp_down_size_struct.HSize = 800;
    dcmipp_down_size_struct.VRatio = 33161;
    dcmipp_down_size_struct.HRatio = 25656;
    dcmipp_down_size_struct.VDivFactor = 253;
    dcmipp_down_size_struct.HDivFactor = 316;
    if (HAL_DCMIPP_PIPE_SetDownsizeConfig(&hdcmipp, DCMIPP_PIPE1, &dcmipp_down_size_struct) != HAL_OK)
    {
        return 1;
    }

    if (HAL_DCMIPP_PIPE_EnableDownsize(&hdcmipp, DCMIPP_PIPE1) != HAL_OK)
    {
        return 1;
    }

    return 0;
}

/**
 * @brief   IMX335 IO初始化
 * @param   无
 * @retval  执行结果
 */
static int32_t imx335_io_init(void)
{
    return 0;
}

/**
 * @brief   IMX335 IO反初始化
 * @param   无
 * @retval  执行结果
 */
static int32_t imx335_io_deinit(void)
{
    return 0;
}

/* ---- bit-banged I2C (SCL = PD4, SDA = PD14, open drain) ---- */

static inline void imx335_i2c_delay(void)
{
    uint32_t start = DWT->CYCCNT;

    while ((DWT->CYCCNT - start) < imx335_i2c_half_cycles)
    {
    }
}

static inline void imx335_i2c_scl(uint32_t level)
{
    IMX335_I2C_PORT->BSRR = level ? IMX335_I2C_SCL_PIN : ((uint32_t)IMX335_I2C_SCL_PIN << 16);
}

static inline void imx335_i2c_sda(uint32_t level)
{
    IMX335_I2C_PORT->BSRR = level ? IMX335_I2C_SDA_PIN : ((uint32_t)IMX335_I2C_SDA_PIN << 16);
}

static inline uint32_t imx335_i2c_sda_read(void)
{
    return (IMX335_I2C_PORT->IDR & IMX335_I2C_SDA_PIN) ? 1U : 0U;
}

/* Release SCL and wait until it is really high (clock stretching); returns 0 on timeout */
static uint8_t imx335_i2c_scl_high(void)
{
    uint32_t n = IMX335_I2C_STRETCH_MAX;

    imx335_i2c_scl(1);
    while (!(IMX335_I2C_PORT->IDR & IMX335_I2C_SCL_PIN))
    {
        if (n-- == 0U)
        {
            return 0;
        }
        imx335_i2c_delay();
    }
    return 1;
}

static void imx335_i2c_init(void)
{
    uint32_t i;

    /* PD4/PD14 are set up by MX_GPIO_Init() from the .ioc: open-drain, pull-up, idle high */

    DCB->DEMCR |= DCB_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    imx335_i2c_half_cycles = HAL_RCC_GetCpuClockFreq() / (2U * IMX335_I2C_HZ);

    /* bus recovery: if a slave holds SDA low, clock it out */
    for (i = 0; i < 9U && !imx335_i2c_sda_read(); i++)
    {
        imx335_i2c_scl(0);
        imx335_i2c_delay();
        imx335_i2c_scl(1);
        imx335_i2c_delay();
    }
}

static uint8_t imx335_i2c_start(void)
{
    imx335_i2c_sda(1);
    if (!imx335_i2c_scl_high())
    {
        return 0;
    }
    imx335_i2c_delay();
    imx335_i2c_sda(0);
    imx335_i2c_delay();
    imx335_i2c_scl(0);
    imx335_i2c_delay();
    return 1;
}

static void imx335_i2c_stop(void)
{
    imx335_i2c_sda(0);
    imx335_i2c_delay();
    imx335_i2c_scl_high();
    imx335_i2c_delay();
    imx335_i2c_sda(1);
    imx335_i2c_delay();
}

/* returns 1 if the slave ACKed */
static uint8_t imx335_i2c_write_byte(uint8_t byte)
{
    uint8_t i, ack;

    for (i = 0; i < 8U; i++)
    {
        imx335_i2c_sda((byte & 0x80U) ? 1U : 0U);
        byte <<= 1;
        imx335_i2c_delay();
        imx335_i2c_scl_high();
        imx335_i2c_delay();
        imx335_i2c_scl(0);
    }
    imx335_i2c_sda(1);          /* release SDA for the ACK bit */
    imx335_i2c_delay();
    imx335_i2c_scl_high();
    imx335_i2c_delay();
    ack = imx335_i2c_sda_read() ? 0U : 1U;
    imx335_i2c_scl(0);
    imx335_i2c_delay();
    return ack;
}

static uint8_t imx335_i2c_read_byte(uint8_t ack)
{
    uint8_t i, byte = 0;

    imx335_i2c_sda(1);
    for (i = 0; i < 8U; i++)
    {
        imx335_i2c_delay();
        imx335_i2c_scl_high();
        imx335_i2c_delay();
        byte = (uint8_t)((byte << 1) | imx335_i2c_sda_read());
        imx335_i2c_scl(0);
    }
    imx335_i2c_sda(ack ? 0U : 1U);
    imx335_i2c_delay();
    imx335_i2c_scl_high();
    imx335_i2c_delay();
    imx335_i2c_scl(0);
    imx335_i2c_delay();
    imx335_i2c_sda(1);
    return byte;
}

/**
 * @brief   IMX335 IO写寄存器 (bit-banged I2C, dev_addr is the 8-bit address)
 * @retval  0: 成功, 1: 失败
 */
static int32_t imx335_io_writereg(uint16_t dev_addr, uint16_t reg, uint8_t *data, uint16_t length)
{
    uint16_t i;
    uint8_t ok;

    ok = imx335_i2c_start();
    ok = ok && imx335_i2c_write_byte((uint8_t)(dev_addr & 0xFEU));
    ok = ok && imx335_i2c_write_byte((uint8_t)(reg >> 8));
    ok = ok && imx335_i2c_write_byte((uint8_t)reg);
    for (i = 0; ok && i < length; i++)
    {
        ok = imx335_i2c_write_byte(data[i]);
    }
    imx335_i2c_stop();

    return ok ? 0 : 1;
}

/**
 * @brief   IMX335 IO读寄存器 (bit-banged I2C, dev_addr is the 8-bit address)
 * @retval  0: 成功, 1: 失败
 */
static int32_t imx335_io_readreg(uint16_t dev_addr, uint16_t reg, uint8_t *data, uint16_t length)
{
    uint16_t i;
    uint8_t ok;

    ok = imx335_i2c_start();
    ok = ok && imx335_i2c_write_byte((uint8_t)(dev_addr & 0xFEU));
    ok = ok && imx335_i2c_write_byte((uint8_t)(reg >> 8));
    ok = ok && imx335_i2c_write_byte((uint8_t)reg);
    ok = ok && imx335_i2c_start();      /* repeated start */
    ok = ok && imx335_i2c_write_byte((uint8_t)(dev_addr | 0x01U));
    for (i = 0; ok && i < length; i++)
    {
        data[i] = imx335_i2c_read_byte(i + 1U < length);
    }
    imx335_i2c_stop();

    return ok ? 0 : 1;
}

/**
 * @brief   IMX335 IO获取Tick
 * @param   无
 * @retval  Tick
 */
static int32_t imx335_io_gettick(void)
{
    return (int32_t)HAL_GetTick();
}

/**
 * @brief   IMX335获取传感器信息
 * @param   instance: 对象
 * @param   sensor_info: 传感器信息
 * @retval  ISP状态
 */
static ISP_StatusTypeDef imx335_get_sensor_info_helper(uint32_t instance, ISP_SensorInfoTypeDef *sensor_info)
{
    UNUSED(instance);

    return (ISP_StatusTypeDef)IMX335_GetSensorInfo(&imx335_object, (IMX335_SensorInfo_t *)sensor_info);
}

/**
 * @brief   IMX335设置传感器增益
 * @param   instance: 对象
 * @param   gain: 传感器增益
 * @retval  ISP状态
 */
static ISP_StatusTypeDef imx335_set_sensor_gain_helper(uint32_t instance, int32_t gain)
{
    UNUSED(instance);

    imx335_isp_gain = gain;
    return (ISP_StatusTypeDef)IMX335_SetGain(&imx335_object, gain);
}

/**
 * @brief   IMX335获取传感器增益
 * @param   instance: 对象
 * @param   gain: 传感器增益
 * @retval  ISP状态
 */
static ISP_StatusTypeDef imx335_get_sensor_gain_helper(uint32_t instance, int32_t *gain)
{
    UNUSED(instance);

    *gain = imx335_isp_gain;
    return ISP_OK;
}

/**
 * @brief   IMX335设置传感器曝光
 * @param   instance: 对象
 * @param   exposure: 传感器曝光
 * @retval  ISP状态
 */
static ISP_StatusTypeDef imx335_set_sensor_exposure_helper(uint32_t instance, int32_t exposure)
{
    UNUSED(instance);

    imx335_isp_exposure = exposure;
    return (ISP_StatusTypeDef)IMX335_SetExposure(&imx335_object, exposure);
}

/**
 * @brief   IMX335获取传感器曝光
 * @param   instance: 对象
 * @param   exposure: 传感器曝光
 * @retval  ISP状态
 */
static ISP_StatusTypeDef imx335_get_sensor_exposure_helper(uint32_t instance, int32_t *exposure)
{
    UNUSED(instance);

    *exposure = imx335_isp_exposure;
    return ISP_OK;
}
