#include "serial_rw.h"
#include "ringbuffer.h"

#include <unistd.h>
#include <stddef.h>
#include <errno.h>
#include <stdio.h>


ssize_t serial_recv(int fd, void *buf, size_t len)
{
    if (fd < 0 || (buf == NULL && len > 0))
        return -1;
    if(len == 0) return 0;
    ssize_t n = read(fd,buf,len);
    return n;
}

/*
 * 将 RingBuffer 中待发送的数据通过非阻塞 write() 写向串口 fd。
 * 参数：
 *   fd - 串口文件描述符
 *   rb - 待发送数据的环形缓冲区（如 tcp_to_uart_rb）
 * 返回值：
 *   1  - 缓冲区已全部写入串口
 *   0  - 遇到 EAGAIN/EWOULDBLOCK，暂时写不动，仍有残留数据
 *  -1  - 发生错误或缓冲区状态异常
 */

int serial_write_pending(int fd, struct RingBuffer *rb)
{
    const char *data = NULL;
    int len = 0;
    int status = 0;
    if (fd < 0 || rb == NULL) return -1;

    while (1) 
    {
        if (rb_get_readable_region(rb, &data, &len) != 0) { // 找一块连续可读的数据
            status = -1;
            break;
        }
        if (len == 0) { // 缓冲区里已经没有待写数据
            status = 1;
            break;
        }
        ssize_t n = write(fd, data, (size_t)len); // 调 write() 往串口写
        if (n > 0) {
            if (rb_consume(rb, (int)n) == -1) {
                status = -1;
                break;
            }
        } 
        else if (n == -1) 
        {
            if (errno == EINTR) continue;
            else if (errno == EAGAIN || errno == EWOULDBLOCK) {
                status = 0;
                break;
            } 
            else{
                perror("write");
                status = -1;
                break;
            }
        }
        else { // n == 0，非阻塞串口 write 未取得任何进展
            fprintf(stderr, "serial write 没有取得进展\n");
            status = -1;
            break;
        }
        
    }
    return status;
}