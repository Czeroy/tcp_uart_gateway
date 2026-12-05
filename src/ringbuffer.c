#include <stdio.h>
#include <stdlib.h>
#include "ringbuffer.h"


int rb_init(struct RingBuffer *rb,int size)
{
    if(size<=0)
        return -1;
    rb->size = size;
    rb->read_pos = 0;
    rb->write_pos = 0;
    rb->count = 0;
    rb->buf=malloc(size *sizeof(char));
    if(rb->buf == NULL)
        return -1;
    return 0;
}

void rb_destroy(struct RingBuffer *rb)
{
    if(rb->buf != NULL)
    {
        free(rb->buf);
        rb->buf = NULL;
    }
}

int rb_is_empty(struct RingBuffer *rb)
{
    return rb->count == 0;
}

int rb_is_full(struct RingBuffer *rb)
{
    return rb->count == rb->size;
}

int rb_put(struct RingBuffer *rb, char data)
{
    if(rb_is_full(rb))
    {
        return -1;
    }
    rb->buf[rb->write_pos] = data;
    rb->write_pos = (rb->write_pos+1) % rb->size;
    rb->count ++;
    return 0;
}

int rb_get(struct RingBuffer *rb,char *data)
{
    if(rb_is_empty(rb))
    {
        return -1;
    }
    *data = rb->buf[rb->read_pos];
    rb->read_pos = (rb->read_pos+1)%rb->size;
    rb ->count --;
    return 0;
}

int rb_write(struct RingBuffer *rb,const unsigned char *buf, int len)//写入数据
{ 
    int success = 0;
        for(int i=0;i<len;i++)
        {
            if(rb_is_full(rb))
            {
                break;
            }
            rb->buf[rb->write_pos] = buf[i];
            rb->write_pos = (rb->write_pos+1)%rb->size;
            rb->count++;
            success ++;
        }
        return success;
}


int rb_read(struct RingBuffer *rb,char *buf,int len)//复制并读取数据
{
    int success = 0;
        for(int i=0;i<len;i++)
        {
            if(rb_is_empty(rb))
            {
                break;
            }
            buf[i]=rb->buf[rb->read_pos];
            rb->read_pos = (rb->read_pos+1)%rb->size;
            rb->count--;
            success ++;
        }
    return success;
    
}

int rb_peek(struct RingBuffer *rb, int offset, char *data)//查看指定位置数据
{
    if(rb ==NULL || data == NULL || rb->buf == NULL || offset < 0 || rb->count==0 || offset >= rb->count ||rb->size <= 0)
        return -1;
    int i = (rb->read_pos + offset) % rb->size;
    *data = rb->buf[i];
    return 0 ;
}

int rb_free_space(const struct RingBuffer *rb)
{
    if(rb == NULL|| rb->buf == NULL)
        return -1;
    int freespace = rb->size - rb ->count;
    return freespace;
}

int rb_consume(struct RingBuffer *rb, int len)//消费指定位置数据
{
    if(rb == NULL || len >rb->count || len <0 || rb->size <=0)
        return -1;
    rb->read_pos = (rb->read_pos+ len)%rb->size;
    rb->count = rb->count -len;
    return 0;
}

int rb_get_readable_region(const struct RingBuffer *rb,const char **data,int *len)//获得连续可读区域
{
    if(rb == NULL || rb -> buf == NULL || len == NULL || data == NULL||rb->size <=0 ||rb->read_pos < 0 || rb->read_pos >= rb->size ||rb->count < 0 || rb->count > rb->size||rb->size<=0)
        return -1;
    int Alen = rb->size - rb->read_pos;
    int Blen = rb->count;
    *len = (Alen < Blen) ? Alen : Blen;
    *data = rb->buf + rb->read_pos;
    return 0;
}
