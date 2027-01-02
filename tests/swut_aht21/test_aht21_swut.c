/******************************************************************************
 * @file test_aht21_swut.c
 * @brief Host-side SWUT (Software Unit Test) for AHT21 Driver & Handler
 *
 * Demonstrates why Bridge Pattern enables hardware-free TDD/SWUT:
 * Both bsp_aht21_driver.c and bsp_aht21_handler.c compile unmodified on PC
 * with Mock Soft-I2C, Mock Timebase, and Mock OS Queue!
 *****************************************************************************/
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "bsp_aht21_driver.h"
#include "bsp_aht21_handler.h"
#include "swut_unity_mini.h"

/* ======================= Mock Soft-I2C & Clock ======================= */
typedef struct
{
    uint8_t  status_byte;
    uint8_t  busy_polls_left;
    uint8_t  force_nack;
    uint8_t  corrupt_crc;
    uint32_t raw_humi_20b;
    uint32_t raw_temp_20b;

    uint32_t cal_cmd_count;
    uint32_t trig_cmd_count;
    uint32_t tick_ms;

    /* Transaction state */
    uint8_t  rx_buf[8];
    uint32_t rx_len;
    uint32_t rx_idx;
    uint8_t  tx_buf[8];
    uint32_t tx_len;
    uint8_t  in_tx_mode;
} mock_aht21_t;

static mock_aht21_t g_mock;

static void mock_build_7byte_frame(void)
{
    uint8_t s = g_mock.status_byte & (uint8_t)(~AHT21_STATUS_BUSY_MASK);
    g_mock.rx_buf[0] = s;
    g_mock.rx_buf[1] = (uint8_t)((g_mock.raw_humi_20b >> 12U) & 0xFFU);
    g_mock.rx_buf[2] = (uint8_t)((g_mock.raw_humi_20b >> 4U) & 0xFFU);
    g_mock.rx_buf[3] = (uint8_t)(((g_mock.raw_humi_20b & 0x0FU) << 4U) |
                                 ((g_mock.raw_temp_20b >> 16U) & 0x0FU));
    g_mock.rx_buf[4] = (uint8_t)((g_mock.raw_temp_20b >> 8U) & 0xFFU);
    g_mock.rx_buf[5] = (uint8_t)(g_mock.raw_temp_20b & 0xFFU);
    g_mock.rx_buf[6] = aht21_calc_crc8(g_mock.rx_buf, 6U);
    if (g_mock.corrupt_crc)
    {
        g_mock.rx_buf[6] ^= 0xFFU;
    }
    g_mock.rx_len = 7U;
    g_mock.rx_idx = 0U;
}

static aht21_status_t m_iic_init(void)   { return AHT21_OK; }
static aht21_status_t m_iic_deinit(void) { return AHT21_OK; }
static aht21_status_t m_iic_start(void)  { g_mock.tx_len = 0; g_mock.rx_idx = 0; return AHT21_OK; }
static aht21_status_t m_iic_stop(void)
{
    if (g_mock.in_tx_mode && g_mock.tx_len >= 2U)
    {
        if (g_mock.tx_buf[1] == AHT21_CMD_CALIBRATE)
        {
            g_mock.cal_cmd_count++;
            g_mock.status_byte |= AHT21_STATUS_CAL_MASK;
        }
        else if (g_mock.tx_buf[1] == AHT21_CMD_TRIGGER)
        {
            g_mock.trig_cmd_count++;
        }
    }
    return AHT21_OK;
}
static aht21_status_t m_iic_wait_ack(void) { return g_mock.force_nack ? AHT21_ERR_NACK : AHT21_OK; }
static aht21_status_t m_iic_send_ack(void) { return AHT21_OK; }
static aht21_status_t m_iic_send_nack(void) { return AHT21_OK; }

static aht21_status_t m_iic_send_byte(uint8_t b)
{
    if (g_mock.tx_len == 0U)
    {
        if (b == AHT21_I2C_ADDR_READ)
        {
            g_mock.in_tx_mode = 0U;
            if (g_mock.busy_polls_left > 0U)
            {
                g_mock.busy_polls_left--;
                g_mock.rx_buf[0] = g_mock.status_byte | AHT21_STATUS_BUSY_MASK;
                g_mock.rx_len = 1U;
                g_mock.rx_idx = 0U;
            }
            else
            {
                mock_build_7byte_frame();
            }
        }
        else
        {
            g_mock.in_tx_mode = 1U;
        }
    }
    if (g_mock.tx_len < sizeof(g_mock.tx_buf))
    {
        g_mock.tx_buf[g_mock.tx_len++] = b;
    }
    return AHT21_OK;
}

static aht21_status_t m_iic_recv_byte(uint8_t * const p_b)
{
    *p_b = (g_mock.rx_idx < g_mock.rx_len) ? g_mock.rx_buf[g_mock.rx_idx++] : 0xFFU;
    return AHT21_OK;
}

static aht21_status_t m_crit_enter(void) { return AHT21_OK; }
static aht21_status_t m_crit_exit(void)  { return AHT21_OK; }
static aht21_status_t m_get_tick(uint32_t * const p_t) { *p_t = g_mock.tick_ms; return AHT21_OK; }
static aht21_status_t m_yield_ms(uint32_t ms) { g_mock.tick_ms += ms; return AHT21_OK; }

/* ======================= Mock OS Queue ======================= */
typedef struct
{
    aht21_event_t items[8];
    uint32_t head;
    uint32_t tail;
    uint32_t count;
} mock_queue_t;

static mock_queue_t g_mock_q;

static aht21_status_t m_q_create(uint32_t n, uint32_t sz, void ** const pp_q)
{
    (void)n; (void)sz;
    memset(&g_mock_q, 0, sizeof(g_mock_q));
    *pp_q = &g_mock_q;
    return AHT21_OK;
}
static aht21_status_t m_q_put(void * const pq, const void * const item, uint32_t t)
{
    mock_queue_t *q = (mock_queue_t *)pq;
    (void)t;
    if (q->count >= 8U) return AHT21_ERR_TIMEOUT;
    memcpy(&q->items[q->tail], item, sizeof(aht21_event_t));
    q->tail = (q->tail + 1U) % 8U;
    q->count++;
    return AHT21_OK;
}
static aht21_status_t m_q_get(void * const pq, void * const item, uint32_t t)
{
    mock_queue_t *q = (mock_queue_t *)pq;
    (void)t;
    if (q->count == 0U) return AHT21_ERR_TIMEOUT;
    memcpy(item, &q->items[q->head], sizeof(aht21_event_t));
    q->head = (q->head + 1U) % 8U;
    q->count--;
    return AHT21_OK;
}
static aht21_status_t m_q_delete(void * const pq) { (void)pq; return AHT21_OK; }

static const aht21_iic_interface_t      s_mock_iic = {
    m_iic_init, m_iic_deinit, m_iic_start, m_iic_stop, m_iic_wait_ack,
    m_iic_send_ack, m_iic_send_nack, m_iic_send_byte, m_iic_recv_byte,
    m_crit_enter, m_crit_exit
};
static const aht21_timebase_interface_t s_mock_tb  = { m_get_tick };
static const aht21_yield_interface_t    s_mock_yld = { m_yield_ms };
static const aht21_os_queue_t           s_mock_oq  = { m_q_create, m_q_put, m_q_get, m_q_delete };
static const aht21_handler_input_args_t s_mock_args = {
    &s_mock_iic, &s_mock_tb, &s_mock_yld, &s_mock_oq
};

/* Callback capture for Handler tests */
static aht21_status_t g_cb_status;
static float          g_cb_temp;
static float          g_cb_humi;
static uint8_t        g_cb_cached;
static uint32_t       g_cb_calls;

static void test_result_cb(aht21_status_t st, float t, float h, uint8_t cached)
{
    g_cb_status = st;
    g_cb_temp   = t;
    g_cb_humi   = h;
    g_cb_cached = cached;
    g_cb_calls++;
}

static void setUp(void)
{
    memset(&g_mock, 0, sizeof(g_mock));
    g_mock.status_byte  = 0x18U;
    /* 50.0% RH = 524288 (0x80000); 25.0 C = (25+50)/200 * 1048576 = 393216 (0x60000) */
    g_mock.raw_humi_20b = 0x80000U;
    g_mock.raw_temp_20b = 0x60000U;
    g_mock.tick_ms      = 1000U;
    g_cb_status = AHT21_ERR_RESERVED;
    g_cb_temp   = 0.0f;
    g_cb_humi   = 0.0f;
    g_cb_cached = 0U;
    g_cb_calls  = 0U;
}

/* ======================= 12 Unit Test Cases ======================= */
static void test_inst_null_pointer_rejected(void)
{
    bsp_aht21_driver_t drv;
    memset(&drv, 0, sizeof(drv));
    TEST_ASSERT_EQUAL_INT(AHT21_ERR_PARAMETER, aht21_driver_inst(NULL, &s_mock_iic, &s_mock_tb, &s_mock_yld));
    TEST_ASSERT_EQUAL_INT(AHT21_ERR_PARAMETER, aht21_driver_inst(&drv, NULL, &s_mock_tb, &s_mock_yld));
}

static void test_inst_duplicate_rejected(void)
{
    bsp_aht21_driver_t drv;
    memset(&drv, 0, sizeof(drv));
    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_driver_inst(&drv, &s_mock_iic, &s_mock_tb, &s_mock_yld));
    TEST_ASSERT_EQUAL_INT(AHT21_ERR_RESOURCE, aht21_driver_inst(&drv, &s_mock_iic, &s_mock_tb, &s_mock_yld));
}

static void test_read_before_init_rejected(void)
{
    bsp_aht21_driver_t drv;
    float t = 0.0f, h = 0.0f;
    memset(&drv, 0, sizeof(drv));
    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_driver_inst(&drv, &s_mock_iic, &s_mock_tb, &s_mock_yld));
    drv.is_inited = 0U; /* simulate uninitialized state */
    TEST_ASSERT_EQUAL_INT(AHT21_ERR_NOT_INITED, drv.pf_read_temp_humi(&drv, &t, &h));
}

static void test_init_triggers_calibration_when_status_not_0x18(void)
{
    bsp_aht21_driver_t drv;
    memset(&drv, 0, sizeof(drv));
    g_mock.status_byte = 0x00U; /* uncalibrated */
    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_driver_inst(&drv, &s_mock_iic, &s_mock_tb, &s_mock_yld));
    TEST_ASSERT_EQUAL_INT(1, g_mock.cal_cmd_count);
}

static void test_read_normal_25c_50rh_with_valid_crc8(void)
{
    bsp_aht21_driver_t drv;
    float t = 0.0f, h = 0.0f;
    memset(&drv, 0, sizeof(drv));
    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_driver_inst(&drv, &s_mock_iic, &s_mock_tb, &s_mock_yld));
    TEST_ASSERT_EQUAL_INT(AHT21_OK, drv.pf_read_temp_humi(&drv, &t, &h));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 25.0f, t);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 50.0f, h);
}

static void test_read_negative_temperature_minus10c_no_underflow(void)
{
    bsp_aht21_driver_t drv;
    float t = 0.0f, h = 0.0f;
    memset(&drv, 0, sizeof(drv));
    /* -10.0 C = (-10+50)/200 * 1048576 = 209715 (0x33333) */
    g_mock.raw_temp_20b = 209715U;
    g_mock.raw_humi_20b = 314573U; /* ~30.0% RH */
    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_driver_inst(&drv, &s_mock_iic, &s_mock_tb, &s_mock_yld));
    TEST_ASSERT_EQUAL_INT(AHT21_OK, drv.pf_read_temp_humi(&drv, &t, &h));
    TEST_ASSERT_FLOAT_WITHIN(0.02f, -10.0f, t);
    TEST_ASSERT_FLOAT_WITHIN(0.02f, 30.0f, h);
}

static void test_read_crc8_corrupted_rejected(void)
{
    bsp_aht21_driver_t drv;
    float t = 0.0f, h = 0.0f;
    memset(&drv, 0, sizeof(drv));
    g_mock.corrupt_crc = 1U;
    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_driver_inst(&drv, &s_mock_iic, &s_mock_tb, &s_mock_yld));
    TEST_ASSERT_EQUAL_INT(AHT21_ERR_CRC, drv.pf_read_temp_humi(&drv, &t, &h));
}

static void test_read_busy_timeout_rejected(void)
{
    bsp_aht21_driver_t drv;
    float t = 0.0f, h = 0.0f;
    memset(&drv, 0, sizeof(drv));
    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_driver_inst(&drv, &s_mock_iic, &s_mock_tb, &s_mock_yld));
    g_mock.busy_polls_left = 20U; /* exceeds max 10 retries */
    TEST_ASSERT_EQUAL_INT(AHT21_ERR_TIMEOUT, drv.pf_read_temp_humi(&drv, &t, &h));
}

static void test_read_i2c_nack_rejected(void)
{
    bsp_aht21_driver_t drv;
    float t = 0.0f, h = 0.0f;
    memset(&drv, 0, sizeof(drv));
    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_driver_inst(&drv, &s_mock_iic, &s_mock_tb, &s_mock_yld));
    g_mock.force_nack = 1U;
    TEST_ASSERT_EQUAL_INT(AHT21_ERR_NACK, drv.pf_read_temp_humi(&drv, &t, &h));
}

static void test_handler_async_request_and_callback(void)
{
    bsp_aht21_handler_t hdl;
    aht21_event_t evt = { AHT21_REQ_TEMP_HUMI, 2000U, test_result_cb };
    memset(&hdl, 0, sizeof(hdl));

    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_handler_inst(&hdl, &s_mock_args));
    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_handler_request(&hdl, &evt));
    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_handler_process_once(&hdl, 0U));
    TEST_ASSERT_EQUAL_INT(1, g_cb_calls);
    TEST_ASSERT_EQUAL_INT(AHT21_OK, g_cb_status);
    TEST_ASSERT_EQUAL_INT(0, g_cb_cached);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 25.0f, g_cb_temp);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 50.0f, g_cb_humi);
}

static void test_handler_freshness_cache_hit_skips_i2c(void)
{
    bsp_aht21_handler_t hdl;
    aht21_event_t evt = { AHT21_REQ_TEMP_HUMI, 2000U, test_result_cb };
    memset(&hdl, 0, sizeof(hdl));

    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_handler_inst(&hdl, &s_mock_args));
    /* First request triggers hardware I2C sample */
    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_handler_request(&hdl, &evt));
    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_handler_process_once(&hdl, 0U));
    TEST_ASSERT_EQUAL_INT(1, hdl.hw_sample_count);

    /* Second request 500ms later (< 2000ms freshness): must hit cache & skip I2C */
    g_mock.tick_ms += 500U;
    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_handler_request(&hdl, &evt));
    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_handler_process_once(&hdl, 0U));
    TEST_ASSERT_EQUAL_INT(1, hdl.hw_sample_count);
    TEST_ASSERT_EQUAL_INT(1, hdl.cache_hit_count);
    TEST_ASSERT_EQUAL_INT(1, g_cb_cached);
}

static void test_handler_freshness_expired_retriggers_i2c(void)
{
    bsp_aht21_handler_t hdl;
    aht21_event_t evt = { AHT21_REQ_TEMP_HUMI, 2000U, test_result_cb };
    memset(&hdl, 0, sizeof(hdl));

    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_handler_inst(&hdl, &s_mock_args));
    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_handler_request(&hdl, &evt));
    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_handler_process_once(&hdl, 0U));

    /* Advance 2500ms (> 2000ms freshness): must re-sample hardware */
    g_mock.tick_ms += 2500U;
    g_mock.raw_temp_20b = 445645U; /* ~35.0 C */
    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_handler_request(&hdl, &evt));
    TEST_ASSERT_EQUAL_INT(AHT21_OK, aht21_handler_process_once(&hdl, 0U));
    TEST_ASSERT_EQUAL_INT(2, hdl.hw_sample_count);
    TEST_ASSERT_EQUAL_INT(0, g_cb_cached);
    TEST_ASSERT_FLOAT_WITHIN(0.02f, 35.0f, g_cb_temp);
}

int main(void)
{
    printf("=== [T10-02] AHT21 Driver + Handler SWUT ===\n");
    RUN_TEST(test_inst_null_pointer_rejected);
    RUN_TEST(test_inst_duplicate_rejected);
    RUN_TEST(test_read_before_init_rejected);
    RUN_TEST(test_init_triggers_calibration_when_status_not_0x18);
    RUN_TEST(test_read_normal_25c_50rh_with_valid_crc8);
    RUN_TEST(test_read_negative_temperature_minus10c_no_underflow);
    RUN_TEST(test_read_crc8_corrupted_rejected);
    RUN_TEST(test_read_busy_timeout_rejected);
    RUN_TEST(test_read_i2c_nack_rejected);
    RUN_TEST(test_handler_async_request_and_callback);
    RUN_TEST(test_handler_freshness_cache_hit_skips_i2c);
    RUN_TEST(test_handler_freshness_expired_retriggers_i2c);

    printf("--------------------------------------------\n");
    printf("SWUT Summary: %d/%d PASSED, %d FAILED\n",
           g_swut_passed, g_swut_total, g_swut_failed);
    return (g_swut_failed == 0) ? 0 : 1;
}
