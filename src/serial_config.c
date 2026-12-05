#include <termios.h>
#include <stdio.h>
#include "serial_config.h"

int serial_config(int fd)
{
    struct termios tty;
    if (tcgetattr(fd, &tty) == -1)//获取串口配置
    {
        perror("tcgetattr");
        return -1;
    }
    cfmakeraw(&tty);//设置原始模式
    if(cfsetispeed (&tty,B115200)== -1)//设置输入波特率
    {
        perror("cfsetispeed");
        return -1;
    }
    if(cfsetospeed (&tty,B115200)== -1)//设置输出波特率
    {
        perror("cfsetospeed");
        return -1;
    }
    tty.c_cflag &=~CSIZE;
    tty.c_cflag |= CS8; //设置数据位为8
    tty.c_cflag &=~PARENB; //关闭校验位
    tty.c_cflag &=~CSTOPB;//设置一个停止位
    tty.c_cflag |= CREAD;//启用串口接收器
    tty.c_cflag |= CLOCAL;//忽略调制解调器控制线
    #ifdef CRTSCTS
    tty.c_cflag &= ~CRTSCTS;//关闭硬件流控
    #endif
    tty.c_cc[VMIN] = 1;// 设置读取条件
    tty.c_cc[VTIME] = 0;
    if (tcsetattr(fd, TCSANOW, &tty) == -1)//应用配置
    {
        perror("tcsetattr");
        return -1;
    }
    return 0;
}