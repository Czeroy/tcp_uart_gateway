#ifndef TCP_SERVER_H
#define TCP_SERVER_H

#include <stdint.h>

int tcp_server_listen(uint16_t port,int backlog);


#endif