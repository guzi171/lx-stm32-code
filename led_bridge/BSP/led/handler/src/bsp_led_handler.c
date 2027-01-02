/******************************************************************************
 * @file bsp_led_handler.c
 * @brief LED Handler layer implementation (OS-decoupled async event dispatcher)
 *****************************************************************************/

#include "bsp_led_handler.h"

typedef struct
{
    uint32_t     Cycle_time;
    uint32_t     blink_times;
    proportion_t proportion_on_off;
    led_index_t  index;
} led_event_t;

static led_handler_status_t led_blink_handler(bsp_led_driver_t * const self)
{
    uint32_t cycle_time_local;
    uint32_t blink_times_local;
    proportion_t proportion_local;
    uint32_t on_ms;
    uint32_t off_ms;

    if (NULL == self || NOT_INITED == self->is_inited)
    {
        return HANDLER_ERRORPARAMETER;
    }

    cycle_time_local  = self->cycle_time_ms;
    blink_times_local = self->blink_times;
    proportion_local  = self->proportion_on_off;

    if (PROPORTIONN_1_1 == proportion_local)
    {
        on_ms = cycle_time_local / 2U;
    }
    else if (PROPORTIONN_1_2 == proportion_local)
    {
        on_ms = cycle_time_local / 3U;
    }
    else if (PROPORTIONN_1_3 == proportion_local)
    {
        on_ms = cycle_time_local / 4U;
    }
    else
    {
        return HANDLER_ERRORPARAMETER;
    }

    off_ms = cycle_time_local - on_ms;
    for (uint32_t i = 0; i < blink_times_local; i++)
    {
        self->p_led_opes_inst->pf_led_on();
        self->p_os_time_delay->pf_os_delay_ms(on_ms);
        self->p_led_opes_inst->pf_led_off();
        self->p_os_time_delay->pf_os_delay_ms(off_ms);
    }

    return HANDLER_OK;
}

static led_handler_status_t __event_process(bsp_led_handler_t * const self,
                                            led_event_t msg)
{
    bsp_led_driver_t *target = NULL;
    led_handler_status_t ret = HANDLER_OK;

    if (NULL == self || msg.index >= MAX_INSTANCE_NUMBER)
    {
        return HANDLER_ERRORRESOURCE;
    }

    target = self->instances.led_instance_group[msg.index];
    if (NULL == target || INIT_PATTERN == target)
    {
        return HANDLER_ERRORRESOURCE;
    }

    target->cycle_time_ms     = msg.Cycle_time;
    target->blink_times       = msg.blink_times;
    target->proportion_on_off = msg.proportion_on_off;

    ret = led_blink_handler(target);
    if (HANDLER_OK != ret)
    {
        return HANDLER_ERROR;
    }

    return HANDLER_OK;
}

static led_handler_status_t __array_init(bsp_led_driver_t *array[],
                                         uint32_t array_size)
{
    if (NULL == array)
    {
        return HANDLER_ERRORPARAMETER;
    }

    for (uint32_t i = 0; i < array_size; i++)
    {
        array[i] = INIT_PATTERN;
    }

    return HANDLER_OK;
}

static void handler_thread(void *argument)
{
    bsp_led_handler_t *p_led_handler = (bsp_led_handler_t *)argument;
    led_event_t msg;

    if (NULL == p_led_handler)
    {
        return;
    }

    for (;;)
    {
        if (HANDLER_OK == p_led_handler->p_os_queue_interface->pf_os_queue_get(
                              p_led_handler->queue_handler, &msg, 0xFFFFFFFFU))
        {
            printf("[Handler] Event recv: LED_%d cycle=%lums times=%lu prop=%d\r\n",
                   (int)(msg.index + 1),
                   (unsigned long)msg.Cycle_time,
                   (unsigned long)msg.blink_times,
                   (int)msg.proportion_on_off);
            if (HANDLER_OK == __event_process(p_led_handler, msg))
            {
                printf("[Handler] Event done: LED_%d\r\n", (int)(msg.index + 1));
            }
            else
            {
                printf("[Handler] Event err:  LED_%d\r\n", (int)(msg.index + 1));
            }
        }
        else
        {
            p_led_handler->p_os_time_delay->pf_os_delay_ms(10U);
        }
    }
}

static led_handler_status_t handler_led_control(
    bsp_led_handler_t * const self,
    uint32_t Cycle_time,
    uint32_t blink_times,
    proportion_t proportion_on_off,
    led_index_t const index)
{
    led_event_t led_event;

    if (NULL == self || INITED != self->is_inited)
    {
        return HANDLER_ERRORRESOURCE;
    }

    if (0U == Cycle_time || Cycle_time >= 10000U ||
        0U == blink_times || blink_times >= 1000U ||
        proportion_on_off > PROPORTIONN_1_1 ||
        index >= MAX_INSTANCE_NUMBER)
    {
        return HANDLER_ERRORPARAMETER;
    }

    led_event.Cycle_time        = Cycle_time;
    led_event.blink_times       = blink_times;
    led_event.proportion_on_off = proportion_on_off;
    led_event.index             = index;

    return self->p_os_queue_interface->pf_os_queue_put(
        self->queue_handler, &led_event, 0U);
}

static led_handler_status_t led_register(bsp_led_handler_t * const self,
                                         bsp_led_driver_t  * const led_driver,
                                         led_index_t       * const index)
{
    led_handler_status_t ret = HANDLER_OK;

    if (NULL == self || NULL == led_driver || NULL == index)
    {
        return HANDLER_ERRORPARAMETER;
    }

    if (INITED != self->is_inited || INITED != led_driver->is_inited)
    {
        return HANDLER_ERRORRESOURCE;
    }

#ifdef OS_SUPPORTING
    self->p_os_critical->pf_os_critical_enter();
#endif

    if (self->instances.led_instance_num < MAX_INSTANCE_NUMBER)
    {
        self->instances.led_instance_group[self->instances.led_instance_num] = led_driver;
        *index = (led_index_t)self->instances.led_instance_num;
        self->instances.led_instance_num++;
    }
    else
    {
        ret = HANDLER_ERRORRESOURCE;
    }

#ifdef OS_SUPPORTING
    self->p_os_critical->pf_os_critical_exit();
#endif

    return ret;
}

led_handler_status_t led_handler_inst(
    bsp_led_handler_t      * const self,
#ifdef OS_SUPPORTING
    handler_os_delay_t     * const os_delay,
    handler_os_queue_t     * const os_queue,
    handler_os_critical_t  * const os_critical,
    handler_os_thread_t    * const os_thread,
#endif
    handler_time_base_ms_t * const time_base)
{
    led_handler_status_t ret = HANDLER_OK;

    if (NULL == self ||
#ifdef OS_SUPPORTING
        NULL == os_delay || NULL == os_delay->pf_os_delay_ms ||
        NULL == os_queue || NULL == os_queue->pf_os_queue_create ||
        NULL == os_queue->pf_os_queue_put || NULL == os_queue->pf_os_queue_get ||
        NULL == os_queue->pf_os_queue_delete ||
        NULL == os_critical || NULL == os_critical->pf_os_critical_enter ||
        NULL == os_critical->pf_os_critical_exit ||
        NULL == os_thread || NULL == os_thread->pf_os_thread_create ||
        NULL == os_thread->pf_os_thread_delete ||
#endif
        NULL == time_base || NULL == time_base->pf_get_time_ms)
    {
        return HANDLER_ERRORPARAMETER;
    }

    if (INITED == self->is_inited)
    {
        return HANDLER_ERRORRESOURCE;
    }

    /* 1. Mount external interfaces */
    self->p_time_base_ms       = time_base;
#ifdef OS_SUPPORTING
    self->p_os_time_delay      = os_delay;
    self->p_os_queue_interface = os_queue;
    self->p_os_critical        = os_critical;
    self->p_os_thread          = os_thread;
#endif

    /* 2. Mount public APIs */
    self->pf_led_countroler = handler_led_control;
    self->pf_led_register   = led_register;

    /* 3. Init instance table & create queue BEFORE spawning worker thread */
    self->instances.led_instance_num = 0;
    ret = __array_init(self->instances.led_instance_group, MAX_INSTANCE_NUMBER);
    if (HANDLER_OK != ret)
    {
        return ret;
    }

    ret = self->p_os_queue_interface->pf_os_queue_create(
        10U, sizeof(led_event_t), &(self->queue_handler));
    if (HANDLER_OK != ret)
    {
        return ret;
    }

    ret = self->p_os_thread->pf_os_thread_create(
        (void *)handler_thread, "led_handler", 256U, self, 0U, &self->thread_handler);
    if (HANDLER_OK != ret)
    {
        self->p_os_queue_interface->pf_os_queue_delete(self->queue_handler);
        self->queue_handler = NULL;
        return ret;
    }

    self->is_inited = INITED;
    return HANDLER_OK;
}
