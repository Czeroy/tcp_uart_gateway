#include "tcp_server.h"
#include "serial_config.h"
#include "ringbuffer.h"
#include "tool.h"
#include "serial_rw.h"

#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <poll.h>
#include <errno.h>
#include <string.h>

static int set_nonblocking(int fd)  //设置非阻塞模式
{
    int flags = fcntl(fd,F_GETFL,0);
    if (flags<0) return -1;
    if(fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) return -1;
    return 0;
}


int main(int argc, char *argv[])
{
    
    if (argc != 2)
    {
        fprintf(stderr, "Usage: %s <serial_device>\n", argv[0]);
        return 1;
    }

    int listen_fd = -1;
    int client_fd = -1;
    int serial_fd = -1;
    int exit_code = 0;

    unsigned char TCP_recv_buffer[256];
    unsigned char UART_recv_buffer[256];
    struct RingBuffer tcp_to_uart_rb ={0};
    struct RingBuffer uart_to_tcp_rb = {0};

    if (rb_init(&tcp_to_uart_rb, 8192) == -1)
    {
        fprintf(stderr, "TCP -> UART RingBuffer 初始化失败\n");
        exit_code = 1;
        goto cleanup;
    }

    if (rb_init(&uart_to_tcp_rb, 8192) == -1)
    {
        fprintf(stderr, "UART -> TCP RingBuffer 初始化失败\n");
        exit_code = 1;
        goto cleanup;
    }

    // 1. 创建监听 Socket
    listen_fd = tcp_server_listen(8080, 5);// 调用 tcp_server_listen
    if (listen_fd < 0) 
    {
        exit_code = 1;
        goto cleanup;
    }

    if (set_nonblocking(listen_fd) < 0){
        perror("set_nonblocking listen_fd");
        exit_code = 1;
        goto cleanup;
    }

    // 打开串口
    serial_fd = open(argv[1], O_RDWR | O_NOCTTY |O_NONBLOCK);
    if (serial_fd == -1)
    {
        perror("open");
        exit_code = 1;
        goto cleanup;
    }

    printf("串口打开成功: %s\n", argv[1]);

    // 配置串口
    if (serial_config(serial_fd) == -1)
    {
        exit_code = 1;
        goto cleanup;
    }

    printf("串口配置成功，等待接收数据...\n");

    struct pollfd fds[3] = {
        {.fd = listen_fd, .events = POLLIN, .revents = 0},
        {.fd = -1,        .events = 0,      .revents = 0},
        {.fd = serial_fd, .events = 0,      .revents = 0}
    };

while (1)
{
    int ret = poll(fds, 3, -1);

    if (ret < 0){//检查 poll() 是否发生错误
        if (errno == EINTR) continue;//errno == EINTR，重新等待
        perror("poll");
        exit_code =1;
        goto cleanup;
    }
    if(ret ==0) continue;

    if (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL)){//检查 POLLERR、POLLHUP、POLLNVAL
        fprintf(stderr, "listen_fd poll 异常: revents=0x%x\n", fds[0].revents);
        exit_code =1;
        goto cleanup;
    }

    if (fds[0].revents & POLLIN){ //检查POLLIN
        struct sockaddr_in client_addr = {0};//准备客户端地址结构体
        socklen_t client_addr_len = sizeof(client_addr);
        client_fd = accept(listen_fd,(struct sockaddr *)&client_addr, &client_addr_len);//使用 accept() 接受客户端连接

        if(client_fd <0){//判断连接是否成功
            if (errno == EAGAIN || errno == EWOULDBLOCK) continue;// EAGAIN / EWOULDBLOCK 时重新等待
            if (errno == EINTR) continue;
            perror("accept");
            exit_code = 1;
            goto cleanup;
        }
        if (set_nonblocking(client_fd) < 0){
            perror("set_nonblocking");
            exit_code = 1;
            goto cleanup;
        }
    
        fds[1].fd = client_fd;
        fds[1].events = POLLIN;
        fds[1].revents = 0;
        fds[0].events = 0;
        fds[2].events = POLLIN;
        fds[2].revents = 0;
    }

    int client_closed = 0;
    if (client_fd >= 0 && fds[1].revents & POLLNVAL){
        fprintf(stderr, "client_fd 无效 (POLLNVAL)，关闭连接\n");
        client_closed = 1;
    }
    else if (client_fd >= 0 && !client_closed &&(fds[1].revents & POLLIN)) {
        int free_space = rb_free_space(&tcp_to_uart_rb);//检查空间
        if (free_space < 0) 
        {
            fprintf(stderr, "RingBuffer 空间异常\n");
            exit_code = 1;
            goto cleanup;
        }
        if (free_space == 0) 
        {
            fprintf(stderr, "TCP接收缓冲区已满，无法继续接收\n");
            fds[1].events &= ~POLLIN;
        }
        else
        {
            size_t read_size = sizeof(TCP_recv_buffer);
            if ((size_t)free_space < read_size) read_size = (size_t)free_space;

            ssize_t n = recv(client_fd,TCP_recv_buffer,read_size,0);//recv
            if (n > 0)
            {
                int recv_written = rb_write(&tcp_to_uart_rb, TCP_recv_buffer, (int)n);
                if (recv_written != n)
                {
                    fprintf(stderr, "RingBuffer 空间不足\n");
                    exit_code = 1;
                    goto cleanup;
                }
                fds[2].events |= POLLOUT;
            }
            else if (n == 0)
            {
                if (tcp_to_uart_rb.count > 0)
                {
                    fprintf(stderr,"连接关闭，存在未完成消息，剩余 %d 字节\n",tcp_to_uart_rb.count);
                }
                else
                {
                    printf("服务器正常断开连接\n");
                }
                client_closed = 1;
            }
            else
            {
                if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK){
                    perror("recv");
                    client_closed = 1;
                }
            }
        }
        
    }
    if (client_fd >= 0 && !client_closed &&(fds[1].revents & POLLOUT))
    {
        int ret = rb_send_pending(client_fd,&uart_to_tcp_rb);
        if (ret == -1)
        {
            fprintf(stderr, "发送数据到客户端失败，关闭当前连接\n");
            client_closed = 1;
        }
        else if (ret == 1)
        {
            fds[1].events &= ~POLLOUT;
        }
        if (!client_closed)
        {
            int free_space = rb_free_space(&uart_to_tcp_rb);
            if (free_space < 0)
            {
                fprintf(stderr, "RingBuffer 空间异常\n");
                exit_code = 1;
                goto cleanup;
            }
            else if (free_space > 0)
            {
                fds[2].events |= POLLIN;
            }
        }
    }
    if (client_fd >= 0 && !client_closed &&!(fds[1].revents & POLLIN) &&(fds[1].revents & POLLERR))
    {
        int socket_error = 0;
        socklen_t len = sizeof(socket_error);
        if (getsockopt(client_fd, SOL_SOCKET, SO_ERROR, &socket_error, &len) == 0 && socket_error != 0)
        {
            fprintf(stderr, "client_fd 错误: %s\n", strerror(socket_error));
        }
        else
        {
            fprintf(stderr, "client_fd 发生 POLLERR\n");
        }
        client_closed = 1;
    }

    if (client_fd >= 0 && !client_closed &&!(fds[1].revents & POLLIN) &&(fds[1].revents & POLLHUP))
    {
        printf("客户端挂起 (POLLHUP)\n");
        client_closed = 1;
    }
    if (client_closed)
    {
        close(client_fd);
        client_fd = -1;
        fds[1].fd = -1;
        fds[1].events = 0;
        fds[1].revents = 0;
        fds[0].events = POLLIN;
        fds[2].events = 0;
        fds[2].revents = 0;
        rb_consume(&tcp_to_uart_rb, tcp_to_uart_rb.count);
        rb_consume(&uart_to_tcp_rb, uart_to_tcp_rb.count);
    }
    //   UART    //
    if(fds[2].revents & POLLNVAL){//无效描述符处理
        fprintf(stderr,"POLLNAVL\n");
        exit_code = 1;
        goto cleanup;
    }

    if (client_fd >= 0 && (fds[2].revents & POLLIN)){
        int free_space = rb_free_space(&uart_to_tcp_rb);//检查 RingBuffer 剩余空间
            if (free_space < 0)//如果没有剩余空间，暂停 UART POLLIN
            {
                fprintf(stderr, "RingBuffer 空间不足\n");
                exit_code = 1;
                goto cleanup;
            }
            if (free_space == 0) 
            {
                fprintf(stderr, "UART接收缓冲区已满，无法继续接收\n");
                fds[2].events &= ~POLLIN;
            }
            else
            {
                size_t read_size = sizeof(UART_recv_buffer);
                if ((size_t)free_space < read_size) read_size = (size_t)free_space;

                ssize_t n = serial_recv(serial_fd, UART_recv_buffer, read_size);//调用 serial_recv(serial_fd, ...)
                if (n >0){ //判断 serial_recv() 返回值
                    int recv_written = rb_write(&uart_to_tcp_rb, UART_recv_buffer, (int)n); //将收到的数据写入 uart_to_tcp_rb
                    if (recv_written != n){
                        fprintf(stderr, "RingBuffer 空间不足\n");
                        exit_code = 1;
                        goto cleanup;
                    }
                    fds[1].events |= POLLOUT;
                }
                else if  (n == 0){
                    // 本次没有读取到数据，等待下一次事件
                }
                else {
                    if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK){
                    perror("serial_recv");
                    exit_code = 1;
                    goto cleanup;
                }
            }
        }
    }
    if (fds[2].revents & POLLOUT)
    {
        int ret = serial_write_pending(serial_fd, &tcp_to_uart_rb);
        if (ret == -1)
        {
            fprintf(stderr, "UART 发送失败\n");
            exit_code = 1;
            goto cleanup;
        }
        else if (ret == 1)
        {
            fds[2].events &= ~POLLOUT;
        }
        int free_space = rb_free_space(&tcp_to_uart_rb);
        if (free_space < 0)
        {
            fprintf(stderr, "RingBuffer 空间异常\n");
            exit_code = 1;
            goto cleanup;
        }
        else if (free_space > 0)
        {
            fds[1].events |= POLLIN;
        }
    }
    int fatal_io = 0;
    if (fds[2].revents & POLLERR)
    {
        fprintf(stderr, "串口发生底层I/O错误\n");
        fatal_io = 1;
    }
    if (fds[2].revents & POLLHUP)
    {
        if (!(fds[2].revents & POLLIN))
        {
            fprintf(stderr, "串口设备发生挂断\n");
            fatal_io = 1;
        }
    }
    if (fatal_io)
    {
        exit_code =1 ;
        goto cleanup;
    }
}

cleanup:
    rb_destroy(&tcp_to_uart_rb);
    rb_destroy(&uart_to_tcp_rb);
    if (client_fd >= 0) {
        close(client_fd);
        client_fd = -1;
    }
    if (listen_fd >= 0) {
        close(listen_fd);
        listen_fd = -1;
    }
    if (serial_fd >= 0) {
        close(serial_fd);
        serial_fd = -1;
    }//统一关闭 

    return exit_code;
}
