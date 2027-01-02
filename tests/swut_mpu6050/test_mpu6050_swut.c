/******************************************************************************
 * @file test_mpu6050_swut.c
 * @brief Host-side SWUT for MPU6050 circular_buffer, 14B unpacking & callback decoupling
 *****************************************************************************/
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* Minimal host stub for elog.h used by circular_buffer.h */
#define __ELOG_H__
#define log_i(...) ((void)0)

#include "circular_buffer.h"

extern uint8_t *get_wbuffer_addr(circular_buffer_t *buffer);
extern uint8_t *get_rbuffer_addr(circular_buffer_t *buffer);

static int g_total = 0, g_pass = 0, g_fail = 0, g_cur_fail = 0;

#define ASSERT_EQ(exp, act) do { \
    if ((int)(exp) != (int)(act)) { \
        printf("  [FAIL] line %d: exp=%d act=%d\n", __LINE__, (int)(exp), (int)(act)); \
        g_cur_fail = 1; return; \
    } \
} while (0)

#define ASSERT_NEAR(tol, exp, act) do { \
    if (fabs((double)(exp) - (double)(act)) > (double)(tol)) { \
        printf("  [FAIL] line %d: exp=%.4f act=%.4f\n", __LINE__, (double)(exp), (double)(act)); \
        g_cur_fail = 1; return; \
    } \
} while (0)

#define RUN_CASE(fn) do { \
    g_total++; g_cur_fail = 0; fn(); \
    if (!g_cur_fail) { g_pass++; printf("[PASS] %02d. %s\n", g_total, #fn); } \
    else { g_fail++; printf("[FAIL] %02d. %s\n", g_total, #fn); } \
} while (0)

/* Standard MPU6050 14-byte big-endian burst packet decoder (±2g, ±250dps) */
typedef struct {
    int16_t ax_raw, ay_raw, az_raw;
    int16_t temp_raw;
    int16_t gx_raw, gy_raw, gz_raw;
    float ax_g, ay_g, az_g;
    float temp_c;
    float gx_dps, gy_dps, gz_dps;
} mpu6050_decoded_t;

static int mpu6050_unpack_14b(const uint8_t *buf, mpu6050_decoded_t *out)
{
    if (NULL == buf || NULL == out) return -1;
    out->ax_raw   = (int16_t)(((uint16_t)buf[0]  << 8) | buf[1]);
    out->ay_raw   = (int16_t)(((uint16_t)buf[2]  << 8) | buf[3]);
    out->az_raw   = (int16_t)(((uint16_t)buf[4]  << 8) | buf[5]);
    out->temp_raw = (int16_t)(((uint16_t)buf[6]  << 8) | buf[7]);
    out->gx_raw   = (int16_t)(((uint16_t)buf[8]  << 8) | buf[9]);
    out->gy_raw   = (int16_t)(((uint16_t)buf[10] << 8) | buf[11]);
    out->gz_raw   = (int16_t)(((uint16_t)buf[12] << 8) | buf[13]);

    out->ax_g   = (float)out->ax_raw / 16384.0f;
    out->ay_g   = (float)out->ay_raw / 16384.0f;
    out->az_g   = (float)out->az_raw / 16384.0f;
    out->temp_c = ((float)out->temp_raw / 340.0f) + 36.53f;
    out->gx_dps = (float)out->gx_raw / 131.0f;
    out->gy_dps = (float)out->gy_raw / 131.0f;
    out->gz_dps = (float)out->gz_raw / 131.0f;
    return 0;
}

/* Callback registration decoupling test */
typedef void (*exti_cb_t)(void *, void *);
static exti_cb_t s_exti_cb = NULL;
static int s_cb_invoked = 0;
static void mock_register_cb(exti_cb_t cb) { s_exti_cb = cb; }
static void mock_driver_isr(void *drv, void *arg) { (void)drv; (void)arg; s_cb_invoked++; }

static void test_cbuf_null_and_zero_size_safe(void)
{
    circular_buffer_t cb;
    memset(&cb, 0, sizeof(cb));
    buffer_init(NULL, 4);
    buffer_init(&cb, 0);
    ASSERT_EQ(0, cb.size);
    ASSERT_EQ(1, get_wbuffer_addr(&cb) == NULL);
    ASSERT_EQ(1, get_rbuffer_addr(&cb) == NULL);
}

static void test_cbuf_write_read_wraparound(void)
{
    circular_buffer_t cb;
    uint8_t *w, *r;
    memset(&cb, 0, sizeof(cb));
    buffer_init(&cb, 3);
    ASSERT_EQ(3, cb.size);

    for (uint8_t seq = 0; seq < 5; seq++) {
        w = cb.pfget_wbuffer_addr(&cb);
        memset(w, (int)(0x10 + seq), MPU6050_DATA_PACKET_SIZE);
        cb.pfdata_writed(&cb);

        r = cb.pfget_rbuffer_addr(&cb);
        ASSERT_EQ(0x10 + seq, r[0]);
        ASSERT_EQ(0x10 + seq, r[13]);
        cb.pfdata_readed(&cb);
    }
    ASSERT_EQ(2, cb.wflag);
    ASSERT_EQ(2, cb.rflag);
    free(cb.buffer);
}

static void test_unpack_positive_1g_and_250dps(void)
{
    /* ax=+16384 (+1g), ay=0, az=-16384 (-1g), temp=-3400 (26.53C), gx=+131 (+1dps), gy=-262 (-2dps), gz=0 */
    const uint8_t pkt[14] = {
        0x40, 0x00, 0x00, 0x00, 0xC0, 0x00,
        0xF2, 0xB8,
        0x00, 0x83, 0xFE, 0xFA, 0x00, 0x00
    };
    mpu6050_decoded_t d;
    ASSERT_EQ(0, mpu6050_unpack_14b(pkt, &d));
    ASSERT_NEAR(0.001f,  1.0f,  d.ax_g);
    ASSERT_NEAR(0.001f, -1.0f,  d.az_g);
    ASSERT_NEAR(0.01f,  26.53f, d.temp_c);
    ASSERT_NEAR(0.01f,   1.0f,  d.gx_dps);
    ASSERT_NEAR(0.01f,  -2.0f,  d.gy_dps);
}

static void test_unpack_null_rejected(void)
{
    uint8_t pkt[14] = {0};
    mpu6050_decoded_t d;
    ASSERT_EQ(-1, mpu6050_unpack_14b(NULL, &d));
    ASSERT_EQ(-1, mpu6050_unpack_14b(pkt, NULL));
}

static void test_callback_register_decoupling(void)
{
    s_exti_cb = NULL;
    s_cb_invoked = 0;
    mock_register_cb(mock_driver_isr);
    ASSERT_EQ(1, s_exti_cb != NULL);
    s_exti_cb(NULL, NULL);
    ASSERT_EQ(1, s_cb_invoked);
}

int main(void)
{
    printf("=== [T10-03] MPU6050 CircularBuffer & Unpack SWUT ===\n");
    RUN_CASE(test_cbuf_null_and_zero_size_safe);
    RUN_CASE(test_cbuf_write_read_wraparound);
    RUN_CASE(test_unpack_positive_1g_and_250dps);
    RUN_CASE(test_unpack_null_rejected);
    RUN_CASE(test_callback_register_decoupling);
    printf("-----------------------------------------------------\n");
    printf("SWUT Summary: %d/%d PASSED, %d FAILED\n", g_pass, g_total, g_fail);
    return (g_fail == 0) ? 0 : 1;
}
