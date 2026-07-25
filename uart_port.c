#include "uart_port.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <termios.h>
#include <errno.h>

static int g_fd = -1;

static int set_baudrate(int fd, uint32_t baudrate)
{
    speed_t speed;
    switch (baudrate)
    {
        case 9600:   speed = B9600;   break;
        case 19200:  speed = B19200;  break;
        case 38400:  speed = B38400;  break;
        case 57600:  speed = B57600;  break;
        case 115200: speed = B115200; break;
        case 230400: speed = B230400; break;
        case 460800: speed = B460800; break;
        default:     speed = B115200; break;
    }
    struct termios tty;
    if (tcgetattr(fd, &tty) != 0) return -1;
    cfsetispeed(&tty, speed);
    cfsetospeed(&tty, speed);

    /* 8N1 raw mode */
    tty.c_cflag &= ~PARENB;
    tty.c_cflag &= ~CSTOPB;
    tty.c_cflag &= ~CSIZE;
    tty.c_cflag |= CS8;
    tty.c_cflag |= (CLOCAL | CREAD);

    tty.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);
    tty.c_iflag &= ~(IXON | IXOFF | IXANY | INLCR | ICRNL | IGNCR);
    tty.c_oflag &= ~OPOST;

    tty.c_cc[VTIME] = 1;   /* 0.1s */
    tty.c_cc[VMIN]  = 0;

    if (tcsetattr(fd, TCSANOW, &tty) != 0) return -1;
    return 0;
}

int uart_port_open(const char *dev, uint32_t baudrate)
{
    if (g_fd >= 0) return g_fd;
    if (dev == NULL) dev = "/dev/ttyUSB1";

    g_fd = open(dev, O_RDWR | O_NOCTTY | O_NDELAY);
    if (g_fd < 0)
    {
        fprintf(stderr, "[uart] open %s failed: %s\n", dev, strerror(errno));
        return -1;
    }
    fcntl(g_fd, F_SETFL, 0);   /* 阻塞模式 */

    if (set_baudrate(g_fd, baudrate) != 0)
    {
        fprintf(stderr, "[uart] set baudrate %u failed\n", baudrate);
        close(g_fd);
        g_fd = -1;
        return -1;
    }
    tcflush(g_fd, TCIOFLUSH);
    printf("[uart] %s opened, baud=%u, fd=%d\n", dev, baudrate, g_fd);
    return g_fd;
}

void uart_port_close(void)
{
    if (g_fd >= 0)
    {
        close(g_fd);
        g_fd = -1;
        printf("[uart] closed\n");
    }
}

void uart_send_data(uint8_t *pbuf, uint16_t len)
{
    if (g_fd < 0)
    {
        fprintf(stderr, "[uart] %s: fd not opened\n", __func__);
        return;
    }
    if (pbuf == NULL || len == 0) return;

    ssize_t w = write(g_fd, pbuf, len);
    if (w < 0)
    {
        fprintf(stderr, "[uart] write failed: %s\n", strerror(errno));
        return;
    }
    tcdrain(g_fd);

    /* 调试：打印发送字节 */
    printf("[uart] tx %d bytes:", (int)w);
    for (uint16_t i = 0; i < len; i++) printf(" %02X", pbuf[i]);
    printf("\n");
}
