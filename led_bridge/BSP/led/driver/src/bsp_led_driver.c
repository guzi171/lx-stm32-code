/******************************************************************************
 * @file bsp_led_driver.c
 * @brief LED Driver layer implementation (Bridge Pattern - Implementor side)
 *****************************************************************************/

#include "bsp_led_driver.h"

#ifndef OS_SUPPORTING
static led_status_t led_blink(bsp_led_driver_t * const self)
{
    uint32_t on_ms = 0;
    uint32_t off_ms = 0;

    if (NULL == self || NOT_INITED == self->is_inited)
    {
        return LED_ERRORPARAMETER;
    }

    if (PROPORTIONN_1_1 == self->proportion_on_off)
    {
        on_ms = self->cycle_time_ms / 2U;
    }
    else if (PROPORTIONN_1_2 == self->proportion_on_off)
    {
        on_ms = self->cycle_time_ms / 3U;
    }
    else if (PROPORTIONN_1_3 == self->proportion_on_off)
    {
        on_ms = self->cycle_time_ms / 4U;
    }
    else
    {
        return LED_ERRORPARAMETER;
    }

    off_ms = self->cycle_time_ms - on_ms;
    for (uint32_t i = 0; i < self->blink_times; i++)
    {
        uint32_t t0 = 0;
        uint32_t now = 0;
        self->p_led_opes_inst->pf_led_on();
        self->p_time_base_ms->pf_get_time_ms(&t0);
        do { self->p_time_base_ms->pf_get_time_ms(&now); } while ((now - t0) < on_ms);

        self->p_led_opes_inst->pf_led_off();
        self->p_time_base_ms->pf_get_time_ms(&t0);
        do { self->p_time_base_ms->pf_get_time_ms(&now); } while ((now - t0) < off_ms);
    }

    return LED_OK;
}

static led_status_t led_control(bsp_led_driver_t * const self,
                                uint32_t cycle_time,
                                uint32_t blink_times,
                                proportion_t proportion)
{
    if (NULL == self || NOT_INITED == self->is_inited)
    {
        return LED_ERRORPARAMETER;
    }

    if (0U == cycle_time || cycle_time >= 10000U ||
        0U == blink_times || blink_times >= 1000U ||
        proportion > PROPORTIONN_1_1)
    {
        return LED_ERRORPARAMETER;
    }

    self->cycle_time_ms     = cycle_time;
    self->blink_times       = blink_times;
    self->proportion_on_off = proportion;

    return led_blink(self);
}
#endif

static led_status_t led_driver_init(bsp_led_driver_t * const self)
{
    uint32_t time_stamp = 0;
    led_status_t ret = LED_OK;

    if (NULL == self)
    {
        return LED_ERRORPARAMETER;
    }

    ret = self->p_led_opes_inst->pf_led_off();
    if (LED_OK != ret)
    {
        return ret;
    }

    ret = self->p_time_base_ms->pf_get_time_ms(&time_stamp);
    return ret;
}

led_status_t led_driver_inst(bsp_led_driver_t * const self,
                             led_operations_t * const led_ops,
#ifdef OS_SUPPORTING
                             os_delay_t       * const os_delay,
#endif
                             time_base_ms_t   * const time_base)
{
    led_status_t ret = LED_OK;

    /* 1. Validate instance and injected interface structs + function pointers */
    if (NULL == self ||
        NULL == led_ops || NULL == led_ops->pf_led_on || NULL == led_ops->pf_led_off ||
#ifdef OS_SUPPORTING
        NULL == os_delay || NULL == os_delay->pf_os_delay_ms ||
#endif
        NULL == time_base || NULL == time_base->pf_get_time_ms)
    {
        return LED_ERRORPARAMETER;
    }

    /* 2. Prevent duplicate instantiation (must NOT depend on DEBUG macro) */
    if (INITED == self->is_inited)
    {
        return LED_ERRORRESOURCE;
    }

    /* 3. Mount injected interfaces */
    self->p_led_opes_inst = led_ops;
#ifdef OS_SUPPORTING
    self->p_os_time_delay = os_delay;
#endif
    self->p_time_base_ms  = time_base;

#ifndef OS_SUPPORTING
    self->pf_led_countroler = led_control;
#else
    self->pf_led_countroler = NULL;
#endif

    /* 4. Initialize internal properties & hardware state */
    self->blink_times       = 0;
    self->cycle_time_ms     = 0;
    self->proportion_on_off = PROPORTIONN_x_x;

    ret = led_driver_init(self);
    if (LED_OK != ret)
    {
        self->p_led_opes_inst = NULL;
#ifdef OS_SUPPORTING
        self->p_os_time_delay = NULL;
#endif
        self->p_time_base_ms  = NULL;
        return ret;
    }

    self->is_inited = INITED;
    return LED_OK;
}
