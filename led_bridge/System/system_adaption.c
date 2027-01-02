/******************************************************************************
 * @file system_adaption.c
 * @brief System integration glue: STM32F411 PC13 LED + FreeRTOS OS adapters
 *****************************************************************************/

#include "system_adaption.h"

/* Place BSP objects into fixed-address section ER_IRAM2 (0x20019000) */
__attribute__((used, section("bsp_target")))
bsp_led_handler_t handler_1 = {INIT_PATTERN_SYSTEM};

__attribute__((used, section("bsp_target")))
bsp_led_driver_t led1 = {INIT_PATTERN_SYSTEM};

__attribute__((used, section("bsp_target")))
bsp_led_driver_t led2 = {INIT_PATTERN_SYSTEM};

/* --- LED_1 Hardware Adapter: WeAct STM32F411 onboard PC13 (active-low) --- */
static led_status_t led1_hw_on(void)
{
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET);
    printf("[Driver] LED_1 (PC13) ON  @ %lu ms\r\n", (unsigned long)HAL_GetTick());
    return LED_OK;
}

static led_status_t led1_hw_off(void)
{
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);
    printf("[Driver] LED_1 (PC13) OFF @ %lu ms\r\n", (unsigned long)HAL_GetTick());
    return LED_OK;
}

static led_operations_t led1_ops = {
    .pf_led_on  = led1_hw_on,
    .pf_led_off = led1_hw_off
};

/* --- LED_2 Virtual Adapter: proves multi-instance decoupling --- */
static led_status_t led2_virt_on(void)
{
    printf("[Driver] LED_2 (VIRT) ON  @ %lu ms\r\n", (unsigned long)HAL_GetTick());
    return LED_OK;
}

static led_status_t led2_virt_off(void)
{
    printf("[Driver] LED_2 (VIRT) OFF @ %lu ms\r\n", (unsigned long)HAL_GetTick());
    return LED_OK;
}

static led_operations_t led2_ops = {
    .pf_led_on  = led2_virt_on,
    .pf_led_off = led2_virt_off
};

/* --- Driver Timebase & OS Delay Adapters --- */
static led_status_t drv_get_time_ms(uint32_t * const time_stamp)
{
    if (NULL == time_stamp)
    {
        return LED_ERRORPARAMETER;
    }
    *time_stamp = HAL_GetTick();
    return LED_OK;
}

static time_base_ms_t drv_time_base = {
    .pf_get_time_ms = drv_get_time_ms
};

static led_status_t drv_os_delay_ms(const uint32_t delay_time)
{
    vTaskDelay(pdMS_TO_TICKS(delay_time));
    return LED_OK;
}

static os_delay_t drv_os_delay = {
    .pf_os_delay_ms = drv_os_delay_ms
};

/* --- Handler OS Adapters (FreeRTOS) --- */
static led_handler_status_t hdl_os_delay_ms(const uint32_t delay_time)
{
    vTaskDelay(pdMS_TO_TICKS(delay_time));
    return HANDLER_OK;
}

static handler_os_delay_t hdl_os_delay = {
    .pf_os_delay_ms = hdl_os_delay_ms
};

static led_handler_status_t hdl_queue_create(uint32_t const item_num,
                                             uint32_t const item_size,
                                             void ** const queue_handler)
{
    QueueHandle_t q;
    if (NULL == queue_handler)
    {
        return HANDLER_ERRORPARAMETER;
    }
    q = xQueueCreate(item_num, item_size);
    if (NULL == q)
    {
        return HANDLER_ERRORRESOURCE;
    }
    *queue_handler = (void *)q;
    return HANDLER_OK;
}

static led_handler_status_t hdl_queue_put(void * const queue_handler,
                                          void * const item,
                                          uint32_t timeout)
{
    if (NULL == queue_handler || NULL == item)
    {
        return HANDLER_ERRORPARAMETER;
    }
    return (pdPASS == xQueueSend((QueueHandle_t)queue_handler, item, (TickType_t)timeout))
               ? HANDLER_OK
               : HANDLER_ERRORNOMEMORY;
}

static led_handler_status_t hdl_queue_get(void * const queue_handler,
                                          void * const msg,
                                          uint32_t timeout)
{
    TickType_t ticks = (0xFFFFFFFFU == timeout) ? portMAX_DELAY : (TickType_t)timeout;
    if (NULL == queue_handler || NULL == msg)
    {
        return HANDLER_ERRORPARAMETER;
    }
    return (pdPASS == xQueueReceive((QueueHandle_t)queue_handler, msg, ticks))
               ? HANDLER_OK
               : HANDLER_ERRORTIMEOUT;
}

static led_handler_status_t hdl_queue_delete(void * const queue_handler)
{
    if (NULL == queue_handler)
    {
        return HANDLER_ERRORPARAMETER;
    }
    vQueueDelete((QueueHandle_t)queue_handler);
    return HANDLER_OK;
}

static handler_os_queue_t hdl_os_queue = {
    .pf_os_queue_create = hdl_queue_create,
    .pf_os_queue_put    = hdl_queue_put,
    .pf_os_queue_get    = hdl_queue_get,
    .pf_os_queue_delete = hdl_queue_delete
};

static led_handler_status_t hdl_critical_enter(void)
{
    vPortEnterCritical();
    return HANDLER_OK;
}

static led_handler_status_t hdl_critical_exit(void)
{
    vPortExitCritical();
    return HANDLER_OK;
}

static handler_os_critical_t hdl_os_critical = {
    .pf_os_critical_enter = hdl_critical_enter,
    .pf_os_critical_exit  = hdl_critical_exit
};

static led_handler_status_t hdl_get_time_ms(uint32_t * const p_os_tick)
{
    if (NULL == p_os_tick)
    {
        return HANDLER_ERRORPARAMETER;
    }
    *p_os_tick = HAL_GetTick();
    return HANDLER_OK;
}

static handler_time_base_ms_t hdl_time_base = {
    .pf_get_time_ms = hdl_get_time_ms
};

static led_handler_status_t hdl_thread_create(void * const task_code,
                                              const char * const task_name,
                                              const uint32_t stack_depth,
                                              void * const parameters,
                                              uint32_t priority,
                                              void ** const task_handler)
{
    BaseType_t ret;
    (void)priority;
    if (NULL == task_code || NULL == task_handler)
    {
        return HANDLER_ERRORPARAMETER;
    }
    ret = xTaskCreate((TaskFunction_t)task_code,
                      (NULL != task_name) ? task_name : "led_hdl",
                      (uint16_t)((stack_depth > 0U) ? stack_depth : 256U),
                      parameters,
                      (UBaseType_t)osPriorityBelowNormal,
                      (TaskHandle_t *)task_handler);
    return (pdPASS == ret) ? HANDLER_OK : HANDLER_ERRORRESOURCE;
}

static led_handler_status_t hdl_thread_delete(void *task_handler)
{
    if (NULL == task_handler)
    {
        return HANDLER_ERRORPARAMETER;
    }
    vTaskDelete((TaskHandle_t)task_handler);
    return HANDLER_OK;
}

static handler_os_thread_t hdl_os_thread = {
    .pf_os_thread_create = hdl_thread_create,
    .pf_os_thread_delete = hdl_thread_delete
};

/* --- System Integration Entry --- */
led_status_t system_init_resources(void)
{
    led_handler_status_t hret;
    led_status_t dret;

    printf("[Sys] bsp_target addrs: handler_1=0x%08lX led1=0x%08lX led2=0x%08lX\r\n",
           (unsigned long)&handler_1, (unsigned long)&led1, (unsigned long)&led2);

    hret = led_handler_inst(&handler_1,
                            &hdl_os_delay,
                            &hdl_os_queue,
                            &hdl_os_critical,
                            &hdl_os_thread,
                            &hdl_time_base);
    printf("[Sys] led_handler_inst ret=%d\r\n", (int)hret);
    if (HANDLER_OK != hret)
    {
        return LED_ERROR;
    }

    dret = led_driver_inst(&led1, &led1_ops, &drv_os_delay, &drv_time_base);
    printf("[Sys] led1 driver_inst ret=%d\r\n", (int)dret);
    if (LED_OK != dret)
    {
        return dret;
    }

    dret = led_driver_inst(&led2, &led2_ops, &drv_os_delay, &drv_time_base);
    printf("[Sys] led2 driver_inst ret=%d\r\n", (int)dret);
    return dret;
}

/* --- APP Layer Demo (async non-blocking control of 2 independent LEDs) --- */
void Test_3(void)
{
    led_handler_status_t ret;
    led_index_t idx1 = LED_NOT_INITIALIZED;
    led_index_t idx2 = LED_NOT_INITIALIZED;
    uint32_t t_start, t_end;

    ret = handler_1.pf_led_register(&handler_1, &led1, &idx1);
    printf("[APP] register led1 -> ret=%d idx=%d\r\n", (int)ret, (int)idx1);

    ret = handler_1.pf_led_register(&handler_1, &led2, &idx2);
    printf("[APP] register led2 -> ret=%d idx=%d\r\n", (int)ret, (int)idx2);

    /* Duplicate init guard verification */
    printf("[APP] dup_init guard ret=%d (expect 3=RESOURCE)\r\n",
           (int)led_driver_inst(&led1, &led1_ops, &drv_os_delay, &drv_time_base));

    /* Post two async events and verify APP returns immediately (<2 ms) */
    t_start = HAL_GetTick();
    ret = handler_1.pf_led_countroler(&handler_1, 300U, 2U, PROPORTIONN_1_1, idx1);
    printf("[APP] post LED_1 (300ms x2, 1:1) ret=%d\r\n", (int)ret);

    ret = handler_1.pf_led_countroler(&handler_1, 300U, 2U, PROPORTIONN_1_2, idx2);
    t_end = HAL_GetTick();
    printf("[APP] post LED_2 (300ms x2, 1:2) ret=%d (async cost=%lu ms)\r\n",
           (int)ret, (unsigned long)(t_end - t_start));
}
