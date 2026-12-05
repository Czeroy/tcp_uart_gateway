#ifndef TOOL_H
#define TOOL_H

#include <stddef.h>
#include <sys/types.h>

struct RingBuffer;

int send_all(int fd, const void *buf, size_t len);
ssize_t recv_line(int fd,void *buffer,size_t len);
int extract_line(char *buffer,size_t *recv_len,char *line_buffer,size_t line_capacity);
int extract_line_rb(struct RingBuffer *rb,char *line_buffer,size_t line_capacity);
int rb_send_pending(int fd, struct RingBuffer *rb);

#endif