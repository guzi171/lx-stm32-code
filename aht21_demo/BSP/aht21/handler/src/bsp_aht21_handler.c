/******************************************************************************
 * @file bsp_aht21_handler.c
 * @brief AHT21 Handler Layer Implementation (Lesson 10-7)
 *****************************************************************************/

#include "bsp_aht21_handler.h"

#define AHT21_HDL_NOT_INITED (0U)
#define AHT21_HDL_INITED     (1U)
#define AHT21_EVENT_Q_DEPTH  (8U)

aht21_status_t aht21_handler_inst(
    bsp_aht21_handler_t              * const self,
    const aht21_handler_input_args_t * const p_args)
{
    aht21_status_t ret;

    if (NULL == self || NULL == p_args ||
        NULL == p_args->p_iic_drv ||
        NULL == p_args->p_timebase ||
        NULL == p_args->p_os_queue ||
        NULL == p_args->p_os_queue->pf_queue_create ||
        NULL == p_args->p_os_queue->pf_queue_put ||
        NULL == p_args->p_os_queue->pf_queue_get ||
        NULL == p_args->p_os_queue->pf_queue_delete)
    {
        return AHT21_ERR_PARAMETER;
    }

    if (AHT21_HDL_INITED == self->is_inited)
    {
        return AHT21_ERR_RESOURCE;
    }

    self->driver.is_inited = 0U;
    ret = aht21_driver_inst(&self->driver,
                            p_args->p_iic_drv,
                            p_args->p_timebase,
#ifdef OS_SUPPORTING
                            p_args->p_yield
#else
                            p_args->p_delay
#endif
    );
    if (AHT21_OK != ret)
    {
        return ret;
    }

    ret = p_args->p_os_queue->pf_queue_create(
        AHT21_EVENT_Q_DEPTH, sizeof(aht21_event_t), &self->p_event_queue);
    if (AHT21_OK != ret)
    {
        (void)self->driver.pf_deinit(&self->driver);
        return ret;
    }

    self->p_input_args        = p_args;
    self->cache_valid         = 0U;
    self->last_sample_tick_ms = 0U;
    self->last_temp_c         = 0.0f;
    self->last_humi_rh        = 0.0f;
    self->hw_sample_count     = 0U;
    self->cache_hit_count     = 0U;
    self->is_inited           = AHT21_HDL_INITED;

    return AHT21_OK;
}

aht21_status_t aht21_handler_request(
    bsp_aht21_handler_t * const self,
    const aht21_event_t * const p_event)
{
    if (NULL == self || NULL == p_event || NULL == p_event->pf_callback)
    {
        return AHT21_ERR_PARAMETER;
    }
    if (AHT21_HDL_INITED != self->is_inited)
    {
        return AHT21_ERR_NOT_INITED;
    }

    return self->p_input_args->p_os_queue->pf_queue_put(
        self->p_event_queue, p_event, 0U);
}

aht21_status_t aht21_handler_process_once(
    bsp_aht21_handler_t * const self,
    uint32_t timeout_ms)
{
    aht21_event_t evt;
    uint32_t now_ms = 0U;
    float temp_c = 0.0f;
    float humi_rh = 0.0f;
    aht21_status_t ret;

    if (NULL == self)
    {
        return AHT21_ERR_PARAMETER;
    }
    if (AHT21_HDL_INITED != self->is_inited)
    {
        return AHT21_ERR_NOT_INITED;
    }

    ret = self->p_input_args->p_os_queue->pf_queue_get(
        self->p_event_queue, &evt, timeout_ms);
    if (AHT21_OK != ret)
    {
        return ret;
    }

    ret = self->p_input_args->p_timebase->pf_get_tick_ms(&now_ms);
    if (AHT21_OK != ret)
    {
        evt.pf_callback(ret, 0.0f, 0.0f, 0U);
        return ret;
    }

    if ((0U != self->cache_valid) &&
        (evt.max_age_ms > 0U) &&
        ((now_ms - self->last_sample_tick_ms) <= evt.max_age_ms))
    {
        self->cache_hit_count++;
        evt.pf_callback(AHT21_OK, self->last_temp_c, self->last_humi_rh, 1U);
        return AHT21_OK;
    }

    ret = self->driver.pf_read_temp_humi(&self->driver, &temp_c, &humi_rh);
    if (AHT21_OK == ret)
    {
        (void)self->p_input_args->p_timebase->pf_get_tick_ms(&self->last_sample_tick_ms);
        self->last_temp_c = temp_c;
        self->last_humi_rh = humi_rh;
        self->cache_valid = 1U;
        self->hw_sample_count++;
        evt.pf_callback(AHT21_OK, temp_c, humi_rh, 0U);
    }
    else
    {
        evt.pf_callback(ret, 0.0f, 0.0f, 0U);
    }

    return ret;
}

void aht21_handler_thread(void *argument)
{
    bsp_aht21_handler_t *self = (bsp_aht21_handler_t *)argument;

    if (NULL == self)
    {
        return;
    }

    for (;;)
    {
        (void)aht21_handler_process_once(self, 0xFFFFFFFFU);
    }
}
