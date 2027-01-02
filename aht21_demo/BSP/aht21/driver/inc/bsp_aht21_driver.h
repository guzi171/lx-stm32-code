/******************************************************************************
 * @file bsp_aht21_driver.h
 * @brief AHT21 HAL Driver Layer Header (Bridge Pattern - Implementor)
 *****************************************************************************/
#ifndef __BSP_AHT21_DRIVER_H__
#define __BSP_AHT21_DRIVER_H__

#include <stdint.h>
#include <stddef.h>

#ifndef OS_SUPPORTING
#define OS_SUPPORTING
#endif

#define AHT21_I2C_ADDR_WRITE   (0x70U)
#define AHT21_I2C_ADDR_READ    (0x71U)
#define AHT21_CMD_CALIBRATE    (0xBEU)
#define AHT21_CMD_TRIGGER      (0xACU)
#define AHT21_CMD_SOFT_RESET   (0xBAU)
#define AHT21_STATUS_CAL_MASK  (0x18U)
#define AHT21_STATUS_BUSY_MASK (0x80U)

typedef enum
{
    AHT21_OK             = 0,
    AHT21_ERROR          = 1,
    AHT21_ERR_TIMEOUT    = 2,
    AHT21_ERR_RESOURCE   = 3,
    AHT21_ERR_PARAMETER  = 4,
    AHT21_ERR_CRC        = 5,
    AHT21_ERR_NOT_INITED = 6,
    AHT21_ERR_NACK       = 7,
    AHT21_ERR_RESERVED   = 0xFF
} aht21_status_t;

typedef struct
{
    aht21_status_t (*pf_iic_init)(void);
    aht21_status_t (*pf_iic_deinit)(void);
    aht21_status_t (*pf_iic_start)(void);
    aht21_status_t (*pf_iic_stop)(void);
    aht21_status_t (*pf_iic_wait_ack)(void);
    aht21_status_t (*pf_iic_send_ack)(void);
    aht21_status_t (*pf_iic_send_nack)(void);
    aht21_status_t (*pf_iic_send_byte)(uint8_t byte);
    aht21_status_t (*pf_iic_recv_byte)(uint8_t * const p_byte);
    aht21_status_t (*pf_critical_enter)(void);
    aht21_status_t (*pf_critical_exit)(void);
} aht21_iic_interface_t;

typedef struct
{
    aht21_status_t (*pf_get_tick_ms)(uint32_t * const p_tick_ms);
} aht21_timebase_interface_t;

#ifdef OS_SUPPORTING
typedef struct
{
    aht21_status_t (*pf_rtos_yield_ms)(uint32_t ms);
} aht21_yield_interface_t;
#else
typedef struct
{
    aht21_status_t (*pf_delay_ms)(uint32_t ms);
} aht21_delay_interface_t;
#endif

typedef struct bsp_aht21_driver bsp_aht21_driver_t;

struct bsp_aht21_driver
{
    uint8_t is_inited;
    uint8_t is_busy;

    const aht21_iic_interface_t      *p_iic_drv;
    const aht21_timebase_interface_t *p_timebase;
#ifdef OS_SUPPORTING
    const aht21_yield_interface_t    *p_yield;
#else
    const aht21_delay_interface_t    *p_delay;
#endif

    aht21_status_t (*pf_deinit)(bsp_aht21_driver_t * const self);
    aht21_status_t (*pf_read_id_status)(bsp_aht21_driver_t * const self,
                                        uint8_t * const p_status);
    aht21_status_t (*pf_read_temp_humi)(bsp_aht21_driver_t * const self,
                                        float * const p_temp_c,
                                        float * const p_humi_rh);
    aht21_status_t (*pf_soft_reset)(bsp_aht21_driver_t * const self);
};

aht21_status_t aht21_driver_inst(
    bsp_aht21_driver_t               * const self,
    const aht21_iic_interface_t      * const p_iic_drv,
    const aht21_timebase_interface_t * const p_timebase,
#ifdef OS_SUPPORTING
    const aht21_yield_interface_t    * const p_yield
#else
    const aht21_delay_interface_t    * const p_delay
#endif
);

uint8_t aht21_calc_crc8(const uint8_t * const data, uint32_t len);

#endif
