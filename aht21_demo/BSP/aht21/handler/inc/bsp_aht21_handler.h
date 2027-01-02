/******************************************************************************
 * @file bsp_aht21_handler.h
 * @brief AHT21 Handler Layer Header (Lesson 10-5)
 *****************************************************************************/
#ifndef __BSP_AHT21_HANDLER_H__
#define __BSP_AHT21_HANDLER_H__

#include "bsp_aht21_driver.h"

typedef enum
{
    AHT21_REQ_TEMP_ONLY = 0,
    AHT21_REQ_HUMI_ONLY = 1,
    AHT21_REQ_TEMP_HUMI = 2
} aht21_req_type_t;

typedef void (*aht21_result_cb_t)(aht21_status_t status,
                                  float temp_c,
                                  float humi_rh,
                                  uint8_t from_cache);

typedef struct
{
    aht21_req_type_t  req_type;
    uint32_t          max_age_ms;
    aht21_result_cb_t pf_callback;
} aht21_event_t;

typedef struct
{
    aht21_status_t (*pf_queue_create)(uint32_t item_num,
                                      uint32_t item_size,
                                      void ** const pp_queue);
    aht21_status_t (*pf_queue_put)(void * const p_queue,
                                   const void * const p_item,
                                   uint32_t timeout_ms);
    aht21_status_t (*pf_queue_get)(void * const p_queue,
                                   void * const p_item,
                                   uint32_t timeout_ms);
    aht21_status_t (*pf_queue_delete)(void * const p_queue);
} aht21_os_queue_t;

typedef struct
{
    const aht21_iic_interface_t      *p_iic_drv;
    const aht21_timebase_interface_t *p_timebase;
#ifdef OS_SUPPORTING
    const aht21_yield_interface_t    *p_yield;
#else
    const aht21_delay_interface_t    *p_delay;
#endif
    const aht21_os_queue_t           *p_os_queue;
} aht21_handler_input_args_t;

typedef struct bsp_aht21_handler
{
    uint8_t                           is_inited;
    bsp_aht21_driver_t                driver;
    const aht21_handler_input_args_t *p_input_args;
    void                             *p_event_queue;

    uint8_t                           cache_valid;
    uint32_t                          last_sample_tick_ms;
    float                             last_temp_c;
    float                             last_humi_rh;
    uint32_t                          hw_sample_count;
    uint32_t                          cache_hit_count;
} bsp_aht21_handler_t;

aht21_status_t aht21_handler_inst(
    bsp_aht21_handler_t              * const self,
    const aht21_handler_input_args_t * const p_args);

aht21_status_t aht21_handler_request(
    bsp_aht21_handler_t * const self,
    const aht21_event_t * const p_event);

aht21_status_t aht21_handler_process_once(
    bsp_aht21_handler_t * const self,
    uint32_t timeout_ms);

void aht21_handler_thread(void *argument);

#endif
