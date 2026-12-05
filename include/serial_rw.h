#ifndef SERIAL_RW_H
#define SERIAL_RW_H

#include <stddef.h>
#include <sys/types.h>

struct RingBuffer;


ssize_t serial_recv(int fd, void *buf, size_t len);
int serial_write_pending(int fd, struct RingBuffer *rb);

#endif