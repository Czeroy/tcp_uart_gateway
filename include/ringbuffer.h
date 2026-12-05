#ifndef ringbuffer
#define ringbuffer

struct RingBuffer
{
    int size;
    char *buf;
    int read_pos;
    int write_pos;
    int count;
};

int rb_init(struct RingBuffer *rb,int size);
void rb_destroy(struct RingBuffer *rb);
int rb_is_empty(struct RingBuffer *rb);
int rb_put(struct RingBuffer *rb, char data);
int rb_get(struct RingBuffer *rb,char *data);
int rb_write(struct RingBuffer *rb,const unsigned char *buf, int len);
int rb_read(struct RingBuffer *rb,char *buf,int len);
int rb_is_full(struct RingBuffer *rb);
int rb_peek(struct RingBuffer *rb, int offset, char *data);
int rb_free_space(const struct RingBuffer *rb);
int rb_consume(struct RingBuffer *rb, int len);
int rb_get_readable_region(const struct RingBuffer *rb,const char **data,int *len);

#endif