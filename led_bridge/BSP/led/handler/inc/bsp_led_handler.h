/******************************************************************************
 * @file bsp_led_handler.h
 * @brief LED Handler layer interface (Bridge Pattern - Abstraction side)
 *****************************************************************************/
#ifndef __BSP_LED_HANDLER_H__
#define __BSP_LED_HANDLER_H__

#include "bsp_led_driver.h"
#include <stdio.h>
#include <stdint.h>

#ifndef OS_SUPPORTING
#define OS_SUPPORTING
#endif

#ifndef DEBUG
#define DEBUG
#endif

#ifndef DEBUG_OUT
#define DEBUG_OUT(X)   printf(X)
#endif

#define INIT_PATTERN  ((bsp_led_driver_t *)(0xA6A6A6A6U))

typedef enum
{
    HANDLER_NOT_INITED = 1,
    HANDLER_INITED     = 0,
} led_handler_init_t;

typedef enum
{
    LED_1 = 0,
    LED_2,
    LED_3,
    LED_4,
    LED_5,
    LED_6,
    LED_7,
    LED_8,
    LED_9,
    LED_10,
    MAX_INSTANCE_NUMBER,
    LED_NOT_INITIALIZED = 0xFFFF
} led_index_t;

typedef enum
{
    HANDLER_OK             = 0,
    HANDLER_ERROR          = 1,
    HANDLER_ERRORTIMEOUT   = 2,
    HANDLER_ERRORRESOURCE  = 3,
    HANDLER_ERRORPARAMETER = 4,
    HANDLER_ERRORNOMEMORY  = 5,
    HANDLER_ERRORISR       = 6,
    HANDLER_RESERVED       = 0xFF,
} led_handler_status_t;

typedef struct
{
    led_handler_status_t (*pf_get_time_ms)(uint32_t * const);
} handler_time_base_ms_t;

#ifdef OS_SUPPORTING
typedef struct
{
    led_handler_status_t (*pf_os_delay_ms)(const uint32_t);
} handler_os_delay_t;

typedef struct
{
    led_handler_status_t (*pf_os_queue_create)(uint32_t const item_num,
                                               uint32_t const item_size,
                                               void ** const queue_handler);
    led_handler_status_t (*pf_os_queue_put)(void * const queue_handler,
                                            void * const item,
                                            uint32_t timeout);
    led_handler_status_t (*pf_os_queue_get)(void * const queue_handler,
                                            void * const msg,
                                            uint32_t timeout);
    led_handler_status_t (*pf_os_queue_delete)(void * const queue_handler);
} handler_os_queue_t;

typedef struct
{
    led_handler_status_t (*pf_os_critical_enter)(void);
    led_handler_status_t (*pf_os_critical_exit)(void);
} handler_os_critical_t;

typedef struct
{
    led_handler_status_t (*pf_os_thread_create)(void * const task_code,
                                                const char * const task_name,
                                                const uint32_t stack_depth,
                                                void * const parameters,
                                                uint32_t priority,
                                                void ** const task_handler);
    led_handler_status_t (*pf_os_thread_delete)(void *);
} handler_os_thread_t;
#endif

typedef struct bsp_led_handler bsp_led_handler_t;

typedef led_handler_status_t (*pf_handler_led_control_t)(
    bsp_led_handler_t * const self,
    uint32_t cycle_time,
    uint32_t blink_times,
    proportion_t proportion_on_off,
    led_index_t const index);

typedef led_handler_status_t (*pf_handler_led_register_t)(
    bsp_led_handler_t * const self,
    bsp_led_driver_t  * const led_driver,
    led_index_t       * const index);

typedef struct
{
    uint32_t          led_instance_num;
    bsp_led_driver_t *led_instance_group[MAX_INSTANCE_NUMBER];
} instance_registered_t;

typedef struct bsp_led_handler
{
    uint8_t                 is_inited;
    instance_registered_t   instances;
    void                   *queue_handler;
    void                   *thread_handler;

    handler_time_base_ms_t *p_time_base_ms;
#ifdef OS_SUPPORTING
    handler_os_delay_t     *p_os_time_delay;
    handler_os_queue_t     *p_os_queue_interface;
    handler_os_critical_t  *p_os_critical;
    handler_os_thread_t    *p_os_thread;
#endif

    pf_handler_led_control_t  pf_led_countroler;
    pf_handler_led_register_t pf_led_register;
} bsp_led_handler_t;

led_handler_status_t led_handler_inst(
    bsp_led_handler_t      * const self,
#ifdef OS_SUPPORTING
    handler_os_delay_t     * const os_delay,
    handler_os_queue_t     * const os_queue,
    handler_os_critical_t  * const os_critical,
    handler_os_thread_t    * const os_thread,
#endif
    handler_time_base_ms_t * const time_base);

#endif
