
#include "tcp_server.h"

#include <stdio.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

int tcp_server_listen(uint16_t port, int backlog) 
{
    int listen_fd = socket(AF_INET,SOCK_STREAM,0);  //创建TCP Socket 
    if (listen_fd == -1)
    {
        perror("socket");
        return -1;
    }

    int opt = 1;
    if (setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) //设置SO_REUSEADDR
    {
        perror("setsockopt");
        close(listen_fd);
        return -1;
    }   

    struct sockaddr_in addr = {0};//初始化服务器地址结构体
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);


    if (bind(listen_fd, (struct sockaddr *)&addr,sizeof(addr)) == -1)//bind() 绑定地址和端口
    {
        perror("bind");
        close(listen_fd);
        return -1;
    }
    printf("成功绑定到 0.0.0.0:%u\n", (unsigned)port);
    if(listen(listen_fd,backlog)==-1)//listen() 开始监听
    {
        perror("listen");
        close(listen_fd);
        return -1;
    }
    return listen_fd;

}
