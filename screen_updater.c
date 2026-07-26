#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <gps.h>

#include "screen_display.h"
#include "uart_port.h"

static volatile int g_run = 1;
static void sig_handler(int sig) { (void)sig; g_run = 0; }

/* ── PRN → GNSS 系统判断 ── */
#define IS_GPS(prn)     ((prn) >= 1  && (prn) <= 32)
#define IS_SBAS(prn)    ((prn) >= 33 && (prn) <= 64)
#define IS_GLO(prn)     ((prn) >= 65 && (prn) <= 96)
#define IS_BDS(prn)     ((prn) >= 201 && (prn) <= 236)
#define IS_GAL(prn)     ((prn) >= 301 && (prn) <= 336)

/* ── chronyd 同步状态 ── */
static int is_chrony_locked(void)
{
    FILE *fp = popen("chronyc -c tracking 2>/dev/null", "r");
    if (!fp) return 0;

    char line[256];
    if (!fgets(line, sizeof(line), fp))
    {
        pclose(fp);
        return 0;
    }
    pclose(fp);

    /* 逗号分隔，最后一个字段 = Leap status */
    char *s = line, *last = NULL;
    while ((s = strtok(s, ",")) != NULL)
    {
        last = s;
        s = NULL;
    }
    if (!last) return 0;
    /* 去掉末尾换行符 */
    size_t len = strlen(last);
    while (len > 0 && (last[len-1] == '\n' || last[len-1] == '\r'))
        last[--len] = '\0';
    return (strcmp(last, "Normal") == 0);
}

/* ── 更新四大卫星系统数量 ── */
static void update_sat_systems(const struct gps_data_t *gpsdata)
{
    int gps_v = 0, gps_u = 0;
    int glo_v = 0, glo_u = 0;
    int bds_v = 0, bds_u = 0;
    int gal_v = 0, gal_u = 0;

    for (int i = 0; i < gpsdata->satellites_visible; i++)
    {
        int prn = gpsdata->skyview[i].PRN;
        int used = gpsdata->skyview[i].used ? 1 : 0;
        double ss = gpsdata->skyview[i].ss;

        if (ss < 0.0) continue;  /* 无信号 */

        if      (IS_GPS(prn)) { gps_v++; gps_u += used; }
        else if (IS_GLO(prn)) { glo_v++; glo_u += used; }
        else if (IS_BDS(prn)) { bds_v++; bds_u += used; }
        else if (IS_GAL(prn)) { gal_v++; gal_u += used; }
    }

    char buf[8];
    snprintf(buf, sizeof(buf), "%d/%d", gps_v, gps_u);
    set_text(GPS_TEXT, buf);
    snprintf(buf, sizeof(buf), "%d/%d", bds_v, bds_u);
    set_text(BDS_TEXT, buf);
    snprintf(buf, sizeof(buf), "%d/%d", glo_v, glo_u);
    set_text(GLO_TEXT, buf);
    snprintf(buf, sizeof(buf), "%d/%d", gal_v, gal_u);
    set_text(GAL_TEXT, buf);
}

/* ── 更新总星数 / 使用星数 ── */
static void update_counts(const struct gps_data_t *gpsdata)
{
    char buf[4];
    snprintf(buf, sizeof(buf), "%d", gpsdata->satellites_visible);
    set_text(SAT_TOTAL_COUNT, buf);
    snprintf(buf, sizeof(buf), "%d", gpsdata->satellites_used);
    set_text(SAT_USED_COUNT, buf);
}

/* ── 更新状态文字 + 图标 ── */
static void update_status(const struct gps_data_t *gpsdata)
{
    int gps_locked = (gpsdata->fix.mode >= MODE_2D);
    int time_locked = is_chrony_locked();

    if (gps_locked && time_locked)
    {
        set_text(SAT_STATUS_TEXT, "\xCB\xF8\xB6\xA8");    /* 锁定 */
        set_color(SAT_STATUS_TEXT, COLOR_GREEN);
        set_sat_icon(0);  /* 绿色 */
    }
    else if (gps_locked && !time_locked)
    {
        set_text(SAT_STATUS_TEXT, "\xCE\xB4\xCB\xF8\xB6\xA8");  /* 未锁定 */
        set_color(SAT_STATUS_TEXT, COLOR_YELLOW);
        set_sat_icon(1);  /* 红色 */
    }
    else
    {
        set_text(SAT_STATUS_TEXT, "\xCE\xB4\xCB\xF8\xB6\xA8");  /* 未锁定 */
        set_color(SAT_STATUS_TEXT, COLOR_RED);
        set_sat_icon(1);  /* 红色 */
    }
}

/* ── 同步 RTC（系统时间） ── */
static void update_rtc(void)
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
    set_rtc(&rtc);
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

    /* 连接 gpsd（可选） */
    struct gps_data_t gpsdata;
    int gpsd_ok = (gps_open("localhost", DEFAULT_GPSD_PORT, &gpsdata) == 0);
    if (gpsd_ok)
    {
        gps_stream(&gpsdata, WATCH_ENABLE | WATCH_JSON, NULL);
        printf("[gpsd] connected\n");
    }
    else
    {
        printf("[gpsd] not available (no GPS module), chrony+RTC only\n");
    }

    /* 首次更新 */
    {
        int locked = is_chrony_locked();
        if (locked)
        {
            set_text(SAT_STATUS_TEXT, "\xCB\xF8\xB6\xA8");    /* 锁定 */
            set_color(SAT_STATUS_TEXT, COLOR_GREEN);
            set_sat_icon(0);
        }
        else
        {
            set_text(SAT_STATUS_TEXT, "\xCE\xB4\xCB\xF8\xB6\xA8");  /* 未锁定 */
            set_color(SAT_STATUS_TEXT, COLOR_RED);
            set_sat_icon(1);
        }
    }
    update_rtc();
    usleep(100000);

    while (g_run)
    {
        if (gpsd_ok)
        {
            if (!gps_waiting(&gpsdata, 2000000)) continue;
            if (gps_read(&gpsdata, NULL, 0) == -1)
            {
                fprintf(stderr, "gpsd 读取错误\n");
                break;
            }

            if (gpsdata.set & SATELLITE_SET)
            {
                update_sat_systems(&gpsdata);
                update_counts(&gpsdata);
                usleep(100000);
            }

            if (gpsdata.set & (MODE_SET | ONLINE_SET))
            {
                update_status(&gpsdata);
                update_rtc();
                usleep(100000);
            }
        }
        else
        {
            /* 无 gpsd，只更新 chronyd 状态 + RTC，每 10s 轮询 */
            int locked = is_chrony_locked();
            if (locked)
            {
                set_text(SAT_STATUS_TEXT, "\xCB\xF8\xB6\xA8");    /* 锁定 */
                set_color(SAT_STATUS_TEXT, COLOR_GREEN);
                set_sat_icon(0);
            }
            else
            {
                set_text(SAT_STATUS_TEXT, "\xCE\xB4\xCB\xF8\xB6\xA8");  /* 未锁定 */
                set_color(SAT_STATUS_TEXT, COLOR_RED);
                set_sat_icon(1);
            }
            update_rtc();
            sleep(10);
        }
    }

    if (gpsd_ok)
    {
        gps_stream(&gpsdata, WATCH_DISABLE, NULL);
        gps_close(&gpsdata);
    }
    uart_port_close();
    printf("\n[updater] done\n");
    return 0;
}
