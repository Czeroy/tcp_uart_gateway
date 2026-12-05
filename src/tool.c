#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <string.h>
#include <sys/types.h>
#include <signal.h>
#include <errno.h>
#include "tool.h"
#include "ringbuffer.h"

#define MAX_LINE_LEN 1024

int send_all(int fd, const void *buf, size_t len)
{
    size_t total_sent = 0;
    const char *p = (const char*)buf;
    while (total_sent<len)
    {
        ssize_t bytes_sent=send(fd,p+total_sent,len-total_sent,0);
        if(bytes_sent ==-1)
        {
            perror("send\n");
            return -1;
        }
        else if (bytes_sent ==0)
        {
            return -1;
        }
        total_sent +=bytes_sent;
    }
    return 0;
}

ssize_t recv_line(int fd,void *buf,size_t maxlen)
{
    size_t total_recv = 0;
    char *p = (char*)buf;
    if(p ==NULL||maxlen <2)
        return -1;
    while (total_recv<maxlen-1)
    {
        ssize_t bytes_recv = recv(fd,p+total_recv,1,0);
        if (bytes_recv == -1) 
        {
            perror("recv\n");
            return -1;
        } 
        else if (bytes_recv == 0) 
        {
            printf("断开连接\n");
            break; 
        }
        if (p[total_recv] == '\n') 
        {
            total_recv++;
            break;
        }
        total_recv += bytes_recv;
    }
    p[total_recv] = '\0';
    return total_recv;
}

/*
 * 从普通线性缓冲区 buffer 中按 '\n' 提取一行数据，写入 line_buffer（末尾补 '\0'），
 * 并将 buffer 中剩余未处理数据向前移动、更新 *recv_len。
 * 参数：
 *   buffer        - 线性接收缓冲区首地址
 *   recv_len      - 指向当前 buffer 中有效字节数的指针
 *   line_buffer   - 存放提取出的一整行字符串的缓冲区
 *   line_capacity - line_buffer 的总容量（字节数，需留出 '\0' 位置）
 * 返回值：
 *   1  - 成功提取出一整行
 *   0  - 尚未遇到 '\n' 且未超容量，需等待更多数据
 *  -1  - 参数非法、无换行但已满或行内容超出 line_capacity
 */
int extract_line(char *buffer,size_t *recv_len,char *line_buffer,size_t line_capacity)
{   
   if (buffer == NULL || recv_len == NULL || line_buffer == NULL || line_capacity == 0)
        return -1;
    char *p = memchr(buffer,'\n',*recv_len);
    if (p == NULL)
    {
        if (*recv_len >= line_capacity)
            return -1;
        return 0;
    }
    size_t content_len = (size_t)(p-buffer);
    if(content_len >=line_capacity)
        return -1;
    memcpy(line_buffer,buffer,content_len);
    line_buffer[content_len]='\0';
    size_t consumed_len = content_len + 1;
    size_t remaining_len = *recv_len - consumed_len;
    memmove(buffer,buffer+consumed_len,remaining_len);
    *recv_len = remaining_len;    
    return 1;
}

/*
 * 从环形缓冲区 rb 中按 '\n' 提取一行数据，写入 line_buffer（末尾自动补 '\0'），
 * 并消费掉该行内容及 '\n' 分隔符。
 * 参数：
 *   rb            - 目标环形缓冲区
 *   line_buffer   - 存放提取出的一整行字符串的缓冲区
 *   line_capacity - line_buffer 的总容量（字节数，需留出 '\0' 位置）
 * 返回值：
 *   1  - 成功提取出一整行
 *   0  - 尚未遇到 '\n' 且未超最大行长，需等待更多数据
 *  -1  - 参数非法、行过长超出限制或缓冲区容量不足
 */
int extract_line_rb(struct RingBuffer *rb,char *line_buffer,size_t line_capacity)
{
    if( rb == NULL || line_buffer == NULL || line_capacity == 0)
        return -1;
    int offset=-1;
    char data ='\0';
    for(int i = 0;i<rb->count;i++)
    {
        if (rb_peek(rb, i, &data) == -1)
            return -1;

        if (data == '\n')
        {
            offset = i;
            break;
        }
    }
    if (offset == -1)
    {
        if (rb->count > MAX_LINE_LEN)
            return -1;
        return 0;
    }
    if (offset > MAX_LINE_LEN)
        return -1;
    if ((size_t)offset >= line_capacity) 
        return -1;
    rb_read(rb,line_buffer,offset);
    line_buffer[offset] = '\0';
    char delimiter;
    rb_read(rb, &delimiter, 1);
    return 1;
}

/*
 * 将 RingBuffer 中待发送的数据通过非阻塞 send() 写向 fd。
 * 返回值：
 *   1  - 缓冲区已全部发送完毕
 *   0  - 遇到 EAGAIN/EWOULDBLOCK，暂时发送不动，仍有残留数据
 *  -1  - 发生错误或对端异常
 */

int rb_send_pending(int fd, struct RingBuffer *rb)
{
    const char *data =NULL; 
    int len ;
    int status = 0;
    while (1)
    {
        if(rb_get_readable_region(rb,&data,&len)!=0)//找一块连续可读的数据
        {
            status =-1;
            break;
        }
        if(len ==0)
        {
            status =1;
            break;
        }
        ssize_t n = send(fd, data, len, MSG_NOSIGNAL);//调 send() 往外发
        if(n >0)
        {
            if (rb_consume(rb, (int)n) == -1)
            {
                status = -1;
                break;
            }
        }
        else if (n ==-1)
        {
            if(errno == EINTR)
                continue;
            else if(errno == EAGAIN ||errno == EWOULDBLOCK)
            {
                status = 0;
                break;
            }
            else
            {
                perror("send");
                status =-1;
                break;
            }
        }
        else if (n == 0)
        {
            fprintf(stderr, "send 没有取得进展\n");
            status = -1;
            break;
        }
    }    
    return status;
}