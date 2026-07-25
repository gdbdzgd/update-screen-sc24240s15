#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>

#include "uart_port.h"
#include "screen_display.h"

static volatile int g_run = 1;
static void sig_handler(int sig) { (void)sig; g_run = 0; }

static int read_toggle_flag(void)
{
    int flag = 0;
    FILE *f = fopen("/tmp/sat_icon_flag", "r");
    if (f) { int r = fscanf(f, "%d", &flag); (void)r; fclose(f); }
    flag = !flag;
    f = fopen("/tmp/sat_icon_flag", "w");
    if (f) { fprintf(f, "%d", flag); fclose(f); }
    return flag;
}

static void test_all(void)
{
    printf("\n== 1. 四大系统数量（验证显示更新）==\n");
    set_text(GPS_TEXT, "1/2");
    set_text(BDS_TEXT, "3/4");
    set_text(GLO_TEXT, "5/6");
    set_text(GAL_TEXT, "7/8");
    usleep(200000);

    printf("\n== 2. 总星数 / 使用星数 ==\n");
    set_text(SAT_TOTAL_COUNT, "31");
    set_text(SAT_USED_COUNT, "24");
    usleep(200000);

    printf("\n== 3. 状态 + 图标同步（每次执行取反）==\n");
    {
        int toggle = read_toggle_flag();
        if (toggle)
        {
            /* 未锁定 + 红色图标 */
            printf("[status] 未锁定 + red icon\n");
            set_text(SAT_STATUS_TEXT, "\xCE\xB4\xCB\xF8\xB6\xA8");  /* GBK "未锁定" */
            set_color(SAT_STATUS_TEXT, COLOR_RED);
            set_sat_icon(1);
        }
        else
        {
            /* 锁定 + 绿色图标 */
            printf("[status] 锁定 + green icon\n");
            set_text(SAT_STATUS_TEXT, "\xCB\xF8\xB6\xA8");          /* GBK "锁定" */
            set_color(SAT_STATUS_TEXT, COLOR_GREEN);
            set_sat_icon(0);
        }
    }
    usleep(200000);

    printf("\n== 4. RTC 校准（同步本机时间）==\n");
    {
        time_t t = time(NULL);
        struct tm *lt = localtime(&t);
        RTC_TIME_t rtc = {
            .sec   = (uint8_t)lt->tm_sec,
            .min   = (uint8_t)lt->tm_min,
            .hour  = (uint8_t)lt->tm_hour,
            .day   = (uint8_t)lt->tm_mday,
            .month = (uint8_t)(lt->tm_mon + 1),
            .year  = (uint8_t)(lt->tm_year % 100),
        };
        printf("[rtc] %04d-%02d-%02d %02d:%02d:%02d\n",
               2000 + rtc.year, rtc.month, rtc.day,
               rtc.hour, rtc.min, rtc.sec);
        set_rtc(&rtc);
    }
    usleep(200000);
}

int main(int argc, char **argv)
{
    const char *dev = (argc > 1) ? argv[1] : "/dev/ttyUSB1";
    uint32_t baud = (argc > 2) ? (uint32_t)atoi(argv[2]) : 9600;

    signal(SIGINT, sig_handler);

    if (uart_port_open(dev, baud) < 0)
    {
        fprintf(stderr, "open %s failed\n", dev);
        return 1;
    }

    test_all();

    uart_port_close();
    printf("\n[test] done\n");
    return 0;
}
