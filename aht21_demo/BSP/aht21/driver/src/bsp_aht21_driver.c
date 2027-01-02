/******************************************************************************
 * @file bsp_aht21_driver.c
 * @brief AHT21 HAL Driver Layer Implementation (Lesson 10-4)
 *****************************************************************************/

#include "bsp_aht21_driver.h"

#define AHT21_NOT_INITED        (0U)
#define AHT21_INITED            (1U)
#define AHT21_POWER_ON_DELAY_MS (40U)
#define AHT21_CAL_DELAY_MS      (10U)
#define AHT21_MEAS_DELAY_MS     (80U)
#define AHT21_POLL_STEP_MS      (5U)
#define AHT21_POLL_MAX_RETRY    (10U)
#define AHT21_RESET_DELAY_MS    (20U)

static aht21_status_t aht21_wait_ms(const bsp_aht21_driver_t * const self,
                                    uint32_t ms)
{
#ifdef OS_SUPPORTING
    return self->p_yield->pf_rtos_yield_ms(ms);
#else
    return self->p_delay->pf_delay_ms(ms);
#endif
}

static void aht21_lock(const bsp_aht21_driver_t * const self)
{
    if (NULL != self->p_iic_drv->pf_critical_enter)
    {
        (void)self->p_iic_drv->pf_critical_enter();
    }
}

static void aht21_unlock(const bsp_aht21_driver_t * const self)
{
    if (NULL != self->p_iic_drv->pf_critical_exit)
    {
        (void)self->p_iic_drv->pf_critical_exit();
    }
}

uint8_t aht21_calc_crc8(const uint8_t * const data, uint32_t len)
{
    uint8_t crc = 0xFFU;
    uint32_t i;
    uint8_t bit;

    if (NULL == data)
    {
        return 0xFFU;
    }

    for (i = 0; i < len; i++)
    {
        crc ^= data[i];
        for (bit = 0; bit < 8U; bit++)
        {
            if (0U != (crc & 0x80U))
            {
                crc = (uint8_t)((crc << 1U) ^ 0x31U);
            }
            else
            {
                crc = (uint8_t)(crc << 1U);
            }
        }
    }
    return crc;
}

static aht21_status_t aht21_iic_write_bytes(const bsp_aht21_driver_t * const self,
                                            uint8_t addr_w,
                                            const uint8_t * const buf,
                                            uint32_t len)
{
    aht21_status_t ret = AHT21_OK;
    uint32_t i;

    aht21_lock(self);

    ret = self->p_iic_drv->pf_iic_start();
    if (AHT21_OK == ret)
    {
        ret = self->p_iic_drv->pf_iic_send_byte(addr_w);
    }
    if (AHT21_OK == ret)
    {
        ret = self->p_iic_drv->pf_iic_wait_ack();
    }
    for (i = 0; (AHT21_OK == ret) && (i < len); i++)
    {
        ret = self->p_iic_drv->pf_iic_send_byte(buf[i]);
        if (AHT21_OK == ret)
        {
            ret = self->p_iic_drv->pf_iic_wait_ack();
        }
    }
    (void)self->p_iic_drv->pf_iic_stop();

    aht21_unlock(self);
    return ret;
}

static aht21_status_t aht21_iic_read_bytes(const bsp_aht21_driver_t * const self,
                                           uint8_t addr_r,
                                           uint8_t * const buf,
                                           uint32_t len)
{
    aht21_status_t ret = AHT21_OK;
    uint32_t i;

    aht21_lock(self);

    ret = self->p_iic_drv->pf_iic_start();
    if (AHT21_OK == ret)
    {
        ret = self->p_iic_drv->pf_iic_send_byte(addr_r);
    }
    if (AHT21_OK == ret)
    {
        ret = self->p_iic_drv->pf_iic_wait_ack();
    }
    for (i = 0; (AHT21_OK == ret) && (i < len); i++)
    {
        ret = self->p_iic_drv->pf_iic_recv_byte(&buf[i]);
        if (AHT21_OK == ret)
        {
            if (i + 1U < len)
            {
                ret = self->p_iic_drv->pf_iic_send_ack();
            }
            else
            {
                ret = self->p_iic_drv->pf_iic_send_nack();
            }
        }
    }
    (void)self->p_iic_drv->pf_iic_stop();

    aht21_unlock(self);
    return ret;
}

static aht21_status_t aht21_read_status_internal(const bsp_aht21_driver_t * const self,
                                                 uint8_t * const p_status)
{
    return aht21_iic_read_bytes(self, AHT21_I2C_ADDR_READ, p_status, 1U);
}

static aht21_status_t aht21_read_id_status(bsp_aht21_driver_t * const self,
                                           uint8_t * const p_status)
{
    if (NULL == self || NULL == p_status)
    {
        return AHT21_ERR_PARAMETER;
    }
    if (AHT21_INITED != self->is_inited)
    {
        return AHT21_ERR_NOT_INITED;
    }
    return aht21_read_status_internal(self, p_status);
}

static aht21_status_t aht21_soft_reset(bsp_aht21_driver_t * const self)
{
    const uint8_t cmd = AHT21_CMD_SOFT_RESET;
    aht21_status_t ret;

    if (NULL == self)
    {
        return AHT21_ERR_PARAMETER;
    }
    if (AHT21_INITED != self->is_inited)
    {
        return AHT21_ERR_NOT_INITED;
    }

    ret = aht21_iic_write_bytes(self, AHT21_I2C_ADDR_WRITE, &cmd, 1U);
    if (AHT21_OK == ret)
    {
        ret = aht21_wait_ms(self, AHT21_RESET_DELAY_MS);
    }
    return ret;
}

static aht21_status_t aht21_init_internal(bsp_aht21_driver_t * const self)
{
    uint8_t status = 0U;
    aht21_status_t ret;

    ret = self->p_iic_drv->pf_iic_init();
    if (AHT21_OK != ret)
    {
        return ret;
    }

    ret = aht21_wait_ms(self, AHT21_POWER_ON_DELAY_MS);
    if (AHT21_OK != ret)
    {
        return ret;
    }

    ret = aht21_read_status_internal(self, &status);
    if (AHT21_OK != ret)
    {
        return ret;
    }

    if ((status & AHT21_STATUS_CAL_MASK) != AHT21_STATUS_CAL_MASK)
    {
        const uint8_t cal_cmd[3] = { AHT21_CMD_CALIBRATE, 0x08U, 0x00U };
        ret = aht21_iic_write_bytes(self, AHT21_I2C_ADDR_WRITE, cal_cmd, 3U);
        if (AHT21_OK != ret)
        {
            return ret;
        }
        ret = aht21_wait_ms(self, AHT21_CAL_DELAY_MS);
        if (AHT21_OK != ret)
        {
            return ret;
        }
    }

    return AHT21_OK;
}

static aht21_status_t aht21_read_temp_humi(bsp_aht21_driver_t * const self,
                                           float * const p_temp_c,
                                           float * const p_humi_rh)
{
    const uint8_t trig_cmd[3] = { AHT21_CMD_TRIGGER, 0x33U, 0x00U };
    uint8_t raw[7] = { 0 };
    uint8_t status = 0U;
    uint32_t retry;
    uint32_t raw_humi;
    uint32_t raw_temp;
    uint8_t calc_crc;
    aht21_status_t ret;

    if (NULL == self || NULL == p_temp_c || NULL == p_humi_rh)
    {
        return AHT21_ERR_PARAMETER;
    }
    if (AHT21_INITED != self->is_inited)
    {
        return AHT21_ERR_NOT_INITED;
    }
    if (0U != self->is_busy)
    {
        return AHT21_ERR_RESOURCE;
    }

    self->is_busy = 1U;

    ret = aht21_iic_write_bytes(self, AHT21_I2C_ADDR_WRITE, trig_cmd, 3U);
    if (AHT21_OK != ret)
    {
        self->is_busy = 0U;
        return ret;
    }

    ret = aht21_wait_ms(self, AHT21_MEAS_DELAY_MS);
    if (AHT21_OK != ret)
    {
        self->is_busy = 0U;
        return ret;
    }

    for (retry = 0; retry < AHT21_POLL_MAX_RETRY; retry++)
    {
        ret = aht21_read_status_internal(self, &status);
        if (AHT21_OK != ret)
        {
            self->is_busy = 0U;
            return ret;
        }
        if ((status & AHT21_STATUS_BUSY_MASK) == 0U)
        {
            break;
        }
        (void)aht21_wait_ms(self, AHT21_POLL_STEP_MS);
    }

    if (retry >= AHT21_POLL_MAX_RETRY)
    {
        self->is_busy = 0U;
        return AHT21_ERR_TIMEOUT;
    }

    ret = aht21_iic_read_bytes(self, AHT21_I2C_ADDR_READ, raw, 7U);
    self->is_busy = 0U;
    if (AHT21_OK != ret)
    {
        return ret;
    }

    calc_crc = aht21_calc_crc8(raw, 6U);
    if (calc_crc != raw[6])
    {
        return AHT21_ERR_CRC;
    }

    raw_humi = ((uint32_t)raw[1] << 12U) |
               ((uint32_t)raw[2] << 4U)  |
               ((uint32_t)raw[3] >> 4U);

    raw_temp = (((uint32_t)raw[3] & 0x0FU) << 16U) |
               ((uint32_t)raw[4] << 8U)            |
               ((uint32_t)raw[5]);

    *p_humi_rh = ((float)raw_humi * 100.0f) / 1048576.0f;
    *p_temp_c  = (((float)raw_temp * 200.0f) / 1048576.0f) - 50.0f;

    return AHT21_OK;
}

static aht21_status_t aht21_deinit(bsp_aht21_driver_t * const self)
{
    if (NULL == self)
    {
        return AHT21_ERR_PARAMETER;
    }
    if (AHT21_INITED != self->is_inited)
    {
        return AHT21_ERR_NOT_INITED;
    }

    if (NULL != self->p_iic_drv && NULL != self->p_iic_drv->pf_iic_deinit)
    {
        (void)self->p_iic_drv->pf_iic_deinit();
    }

    self->is_inited         = AHT21_NOT_INITED;
    self->is_busy           = 0U;
    self->p_iic_drv         = NULL;
    self->p_timebase        = NULL;
#ifdef OS_SUPPORTING
    self->p_yield           = NULL;
#else
    self->p_delay           = NULL;
#endif
    self->pf_deinit         = NULL;
    self->pf_read_id_status = NULL;
    self->pf_read_temp_humi = NULL;
    self->pf_soft_reset     = NULL;

    return AHT21_OK;
}

aht21_status_t aht21_driver_inst(
    bsp_aht21_driver_t               * const self,
    const aht21_iic_interface_t      * const p_iic_drv,
    const aht21_timebase_interface_t * const p_timebase,
#ifdef OS_SUPPORTING
    const aht21_yield_interface_t    * const p_yield
#else
    const aht21_delay_interface_t    * const p_delay
#endif
)
{
    aht21_status_t ret;

    if (NULL == self || NULL == p_iic_drv || NULL == p_timebase ||
        NULL == p_iic_drv->pf_iic_init ||
        NULL == p_iic_drv->pf_iic_start ||
        NULL == p_iic_drv->pf_iic_stop ||
        NULL == p_iic_drv->pf_iic_wait_ack ||
        NULL == p_iic_drv->pf_iic_send_ack ||
        NULL == p_iic_drv->pf_iic_send_nack ||
        NULL == p_iic_drv->pf_iic_send_byte ||
        NULL == p_iic_drv->pf_iic_recv_byte ||
        NULL == p_timebase->pf_get_tick_ms ||
#ifdef OS_SUPPORTING
        NULL == p_yield || NULL == p_yield->pf_rtos_yield_ms
#else
        NULL == p_delay || NULL == p_delay->pf_delay_ms
#endif
    )
    {
        return AHT21_ERR_PARAMETER;
    }

    if (AHT21_INITED == self->is_inited)
    {
        return AHT21_ERR_RESOURCE;
    }

    self->p_iic_drv  = p_iic_drv;
    self->p_timebase = p_timebase;
#ifdef OS_SUPPORTING
    self->p_yield    = p_yield;
#else
    self->p_delay    = p_delay;
#endif
    self->is_busy    = 0U;

    ret = aht21_init_internal(self);
    if (AHT21_OK != ret)
    {
        self->p_iic_drv  = NULL;
        self->p_timebase = NULL;
#ifdef OS_SUPPORTING
        self->p_yield    = NULL;
#else
        self->p_delay    = NULL;
#endif
        return ret;
    }

    self->pf_deinit         = aht21_deinit;
    self->pf_read_id_status = aht21_read_id_status;
    self->pf_read_temp_humi = aht21_read_temp_humi;
    self->pf_soft_reset     = aht21_soft_reset;
    self->is_inited         = AHT21_INITED;

    return AHT21_OK;
}
