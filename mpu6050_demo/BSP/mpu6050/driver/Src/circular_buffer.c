/******************************************************************************
 * @file circular_buffer.c
 * @brief Fixed-slot circular buffer for 14-byte MPU6050 DMA packets
 *****************************************************************************/
#include "circular_buffer.h"
#include <string.h>
#include <stdlib.h>

circular_buffer_t circular_buf;

uint8_t *get_wbuffer_addr(circular_buffer_t *buffer)
{
    if (NULL == buffer || NULL == buffer->buffer || 0U == buffer->size)
    {
        return NULL;
    }
    return buffer->buffer + ((uint32_t)buffer->wflag * MPU6050_DATA_PACKET_SIZE);
}

uint8_t *get_rbuffer_addr(circular_buffer_t *buffer)
{
    if (NULL == buffer || NULL == buffer->buffer || 0U == buffer->size)
    {
        return NULL;
    }
    return buffer->buffer + ((uint32_t)buffer->rflag * MPU6050_DATA_PACKET_SIZE);
}

void data_writed(circular_buffer_t *buffer)
{
    if (NULL == buffer || 0U == buffer->size)
    {
        return;
    }
    buffer->wflag = (uint8_t)((buffer->wflag + 1U) % buffer->size);
}

void data_readed(circular_buffer_t *buffer)
{
    if (NULL == buffer || 0U == buffer->size)
    {
        return;
    }
    buffer->rflag = (uint8_t)((buffer->rflag + 1U) % buffer->size);
}

void buffer_init(circular_buffer_t *buffer, uint8_t size)
{
    if (NULL == buffer || 0U == size)
    {
        return;
    }

    buffer->size = size;
    buffer->rflag = 0;
    buffer->wflag = 0;

    buffer->buffer = (uint8_t *)malloc((size_t)size * MPU6050_DATA_PACKET_SIZE);
    if (NULL == buffer->buffer)
    {
        buffer->size = 0;
        return;
    }

    buffer->pfget_rbuffer_addr = get_rbuffer_addr;
    buffer->pfget_wbuffer_addr = get_wbuffer_addr;
    buffer->pfdata_readed      = data_readed;
    buffer->pfdata_writed      = data_writed;
}
