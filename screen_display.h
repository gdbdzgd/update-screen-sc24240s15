#ifndef __SCREEN_DISPLAY_H
#define __SCREEN_DISPLAY_H

#include <stdint.h>
#include <string.h>

/****************************************************************************
 * 一、控件ID宏定义
 ***************************************************************************/
#define SAT_ICON_LOGO       0x02
#define SAT_STATUS_TEXT     0x04
#define SAT_TOTAL_COUNT     0x07
#define SAT_USED_COUNT      0x08

#define GPS_TEXT            0x13
#define BDS_TEXT            0x14
#define GLO_TEXT            0x15
#define GAL_TEXT            0x16

/****************************************************************************
 * 二、颜色RGB565宏（协议：EE B1 19... 指令使用2字节RGB565）
 ***************************************************************************/
#define COLOR_WHITE     0xFFFF  // 255,255,255 → RRRRR GGGGGG BBBBB
#define COLOR_BLACK     0x0000
#define COLOR_RED       0xF800  // 255,  0,  0
#define COLOR_GREEN     0x07E0  //   0,255,  0
#define COLOR_BLUE      0x001F  //   0,  0,255
#define COLOR_YELLOW    0xFFE0  // 255,255,  0

/****************************************************************************
 * 三、RTC时间结构体
 ***************************************************************************/
typedef struct
{
    uint8_t sec;
    uint8_t min;
    uint8_t hour;
    uint8_t day;
    uint8_t month;
    uint8_t year;
} RTC_TIME_t;

/****************************************************************************
 * 四、底层串口发送声明（外部工程实现）
 ***************************************************************************/
extern void uart_send_data(uint8_t *pbuf, uint16_t len);

/****************************************************************************
 * 五、全部函数直接写在头文件
 ***************************************************************************/

static inline void screen_send_package(uint8_t *buf, uint16_t len)
{
    uart_send_data(buf, len);
}

static inline void set_text(uint8_t ctrl_id, const char *str)
{
    uint8_t frame[64] = {0};
    uint16_t idx = 0;
    uint16_t str_len = strlen(str);

    frame[idx++] = 0xEE;
    frame[idx++] = 0xB1;
    frame[idx++] = 0x10;
    frame[idx++] = 0x00;
    frame[idx++] = 0x00;
    frame[idx++] = 0x00;
    frame[idx++] = ctrl_id;

    for (uint16_t i = 0; i < str_len; i++)
        frame[idx++] = (uint8_t)str[i];

    frame[idx++] = 0xFF;
    frame[idx++] = 0xFC;
    frame[idx++] = 0xFF;
    frame[idx++] = 0xFF;

    screen_send_package(frame, idx);
}

static inline void set_color(uint8_t ctrl_id, uint16_t rgb565)
{
    uint8_t frame[] = {
        0xEE, 0xB1, 0x19,
        0x00, 0x00, 0x00,
        ctrl_id,
        (uint8_t)(rgb565 >> 8),   /* RGB565高字节 */
        (uint8_t)(rgb565 & 0xFF), /* RGB565低字节 */
        0xFF, 0xFC, 0xFF, 0xFF
    };
    screen_send_package(frame, sizeof(frame));
}

static inline uint8_t dec2bcd(uint8_t dec)
{
    return ((dec / 10) << 4) | (dec % 10);
}

/* Sakamoto's algorithm: return 0=Sun, 1=Mon ... 6=Sat */
static inline uint8_t calc_weekday(uint8_t yy, uint8_t mm, uint8_t dd)
{
    const uint8_t t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    uint16_t y = 2000 + yy;
    if (mm < 3) y -= 1;
    return (y + y/4 - y/100 + y/400 + t[mm - 1] + dd) % 7;
}

static inline void set_rtc(const RTC_TIME_t *time)
{
    if (NULL == time) return;
    uint8_t wd = calc_weekday(time->year, time->month, time->day);
    wd = (wd == 0) ? 7 : wd;   /* 1=Mon ... 7=Sun */
    uint8_t frame[] = {
        0xEE, 0x81,
        dec2bcd(time->sec),
        dec2bcd(time->min),
        dec2bcd(time->hour),
        dec2bcd(time->day),
        wd,                      /* 星期 */
        dec2bcd(time->month),
        dec2bcd(time->year),
        0xFF, 0xFC, 0xFF, 0xFF
    };
    screen_send_package(frame, sizeof(frame));
}

static inline void set_sat_icon(uint8_t is_alarm)
{
    uint8_t frame[] = {
        0xEE, 0xB1, 0x10,
        0x00, 0x00, 0x00,
        SAT_ICON_LOGO,
        is_alarm ? 0x01 : 0x00,
        0xFF, 0xFC, 0xFF, 0xFF
    };
    screen_send_package(frame, sizeof(frame));
}

static inline uint8_t sat_decid_to_hex(uint8_t dec_id)
{
    switch (dec_id)
    {
        case 19: return GPS_TEXT;
        case 20: return BDS_TEXT;
        case 21: return GLO_TEXT;
        case 22: return GAL_TEXT;
        default: return GPS_TEXT;
    }
}

#endif
