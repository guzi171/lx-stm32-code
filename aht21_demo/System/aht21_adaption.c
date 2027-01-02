/******************************************************************************
 * @file aht21_adaption.c
 * @brief System adaption glue: STM32F411 Soft-I2C + FreeRTOS -> AHT21 Handler
 *****************************************************************************/

#include "aht21_adaption.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "iic_hal.h"
#include "delay.h"

bsp_aht21_handler_t g_aht21_handler = {0};

static iic_bus_t s_aht21_bus = {
    .IIC_SDA_PORT = GPIOB,
    .IIC_SCL_PORT = GPIOB,
    .IIC_SDA_PIN  = GPIO_PIN_13,
    .IIC_SCL_PIN  = GPIO_PIN_14
};

static aht21_status_t port_iic_init(void)
{
    __HAL_RCC_GPIOB_CLK_ENABLE();
    IICInit(&s_aht21_bus);
    return AHT21_OK;
}

static aht21_status_t port_iic_deinit(void)
{
    return AHT21_OK;
}

static aht21_status_t port_iic_start(void)
{
    IICStart(&s_aht21_bus);
    return AHT21_OK;
}

static aht21_status_t port_iic_stop(void)
{
    IICStop(&s_aht21_bus);
    return AHT21_OK;
}

static aht21_status_t port_iic_wait_ack(void)
{
    return (0U == IICWaitAck(&s_aht21_bus)) ? AHT21_OK : AHT21_ERR_NACK;
}

static aht21_status_t port_iic_send_ack(void)
{
    IICSendAck(&s_aht21_bus);
    return AHT21_OK;
}

static aht21_status_t port_iic_send_nack(void)
{
    IICSendNotAck(&s_aht21_bus);
    return AHT21_OK;
}

static aht21_status_t port_iic_send_byte(uint8_t byte)
{
    IICSendByte(&s_aht21_bus, byte);
    return AHT21_OK;
}

static aht21_status_t port_iic_recv_byte(uint8_t * const p_byte)
{
    if (NULL == p_byte)
    {
        return AHT21_ERR_PARAMETER;
    }
    *p_byte = IICReceiveByte(&s_aht21_bus);
    return AHT21_OK;
}

static aht21_status_t port_critical_enter(void)
{
    taskENTER_CRITICAL();
    return AHT21_OK;
}

static aht21_status_t port_critical_exit(void)
{
    taskEXIT_CRITICAL();
    return AHT21_OK;
}

static aht21_status_t port_get_tick_ms(uint32_t * const p_tick_ms)
{
    if (NULL == p_tick_ms)
    {
        return AHT21_ERR_PARAMETER;
    }
    *p_tick_ms = HAL_GetTick();
    return AHT21_OK;
}

static aht21_status_t port_rtos_yield_ms(uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
    return AHT21_OK;
}

static aht21_status_t port_queue_create(uint32_t item_num,
                                        uint32_t item_size,
                                        void ** const pp_queue)
{
    QueueHandle_t q;
    if (NULL == pp_queue)
    {
        return AHT21_ERR_PARAMETER;
    }
    q = xQueueCreate(item_num, item_size);
    if (NULL == q)
    {
        return AHT21_ERR_RESOURCE;
    }
    *pp_queue = (void *)q;
    return AHT21_OK;
}

static aht21_status_t port_queue_put(void * const p_queue,
                                     const void * const p_item,
                                     uint32_t timeout_ms)
{
    if (NULL == p_queue || NULL == p_item)
    {
        return AHT21_ERR_PARAMETER;
    }
    return (pdPASS == xQueueSend((QueueHandle_t)p_queue, p_item, pdMS_TO_TICKS(timeout_ms)))
               ? AHT21_OK
               : AHT21_ERR_TIMEOUT;
}

static aht21_status_t port_queue_get(void * const p_queue,
                                     void * const p_item,
                                     uint32_t timeout_ms)
{
    TickType_t ticks = (0xFFFFFFFFU == timeout_ms) ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms);
    if (NULL == p_queue || NULL == p_item)
    {
        return AHT21_ERR_PARAMETER;
    }
    return (pdPASS == xQueueReceive((QueueHandle_t)p_queue, p_item, ticks))
               ? AHT21_OK
               : AHT21_ERR_TIMEOUT;
}

static aht21_status_t port_queue_delete(void * const p_queue)
{
    if (NULL == p_queue)
    {
        return AHT21_ERR_PARAMETER;
    }
    vQueueDelete((QueueHandle_t)p_queue);
    return AHT21_OK;
}

static const aht21_iic_interface_t s_iic_if = {
    .pf_iic_init       = port_iic_init,
    .pf_iic_deinit     = port_iic_deinit,
    .pf_iic_start      = port_iic_start,
    .pf_iic_stop       = port_iic_stop,
    .pf_iic_wait_ack   = port_iic_wait_ack,
    .pf_iic_send_ack   = port_iic_send_ack,
    .pf_iic_send_nack  = port_iic_send_nack,
    .pf_iic_send_byte  = port_iic_send_byte,
    .pf_iic_recv_byte  = port_iic_recv_byte,
    .pf_critical_enter = port_critical_enter,
    .pf_critical_exit  = port_critical_exit
};

static const aht21_timebase_interface_t s_timebase_if = {
    .pf_get_tick_ms = port_get_tick_ms
};

static const aht21_yield_interface_t s_yield_if = {
    .pf_rtos_yield_ms = port_rtos_yield_ms
};

static const aht21_os_queue_t s_os_queue_if = {
    .pf_queue_create = port_queue_create,
    .pf_queue_put    = port_queue_put,
    .pf_queue_get    = port_queue_get,
    .pf_queue_delete = port_queue_delete
};

static const aht21_handler_input_args_t s_hdl_args = {
    .p_iic_drv  = &s_iic_if,
    .p_timebase = &s_timebase_if,
    .p_yield    = &s_yield_if,
    .p_os_queue = &s_os_queue_if
};

aht21_status_t aht21_system_init(void)
{
    return aht21_handler_inst(&g_aht21_handler, &s_hdl_args);
}
