/**
 * lv_conf.h — LVGL 8.3.x 项目配置
 * 针对 ESP32-S3 + ST7735 128x160 屏幕优化
 * 
 * 重要：必须保留文件头的 #if 1 才能使此文件生效
 */

#if 1 /* 设置为 1 以启用此文件内容 */

#ifndef LV_CONF_H
#define LV_CONF_H

#include <stdint.h>

/*====================
   颜色配置
 *====================*/

/* 颜色深度: 16 位（RGB565，与 ST7735 匹配） */
#define LV_COLOR_DEPTH 16

/**
 * 字节序交换：
 * LVGL 在 ESP32（小端）上以 little-endian 存储 16bit 颜色，
 * TFT_eSPI 的 pushColors 期望 big-endian（高字节在前）。
 * 设置为 1 可让 LVGL 自动交换字节，flush 函数中传 false 即可。
 */
#define LV_COLOR_16_SWAP 1

/* 透明度（alpha）通道支持 */
#define LV_COLOR_SCREEN_TRANSP 0

/* 背景色（默认黑色） */
#define LV_COLOR_MIX_ROUNDED_OFS 0

/*====================
   内存配置
 *====================*/

/* LVGL 内部堆大小（字节）。48KB 对于此 UI 足够。*/
#define LV_MEM_SIZE (48 * 1024U)

/* 内存对齐（ESP32 推荐 4 字节） */
#define LV_MEM_POOL_INCLUDE <stdlib.h>
#define LV_MEM_POOL_ALLOC   malloc
#define LV_MEM_POOL_FREE    free
#define LV_MEM_CUSTOM 0

/*====================
   HAL 配置
 *====================*/

/* 默认显示刷新周期 (ms)。LVGL 任务以此为基准。 */
#define LV_DISP_DEF_REFR_PERIOD 20

/* 输入设备读取周期 (ms) */
#define LV_INDEV_DEF_READ_PERIOD 30

/* 使用自定义 tick 源（我们在 loop() 里手动调用 lv_tick_inc）*/
#define LV_TICK_CUSTOM 1
#define LV_TICK_CUSTOM_INCLUDE <Arduino.h>
#define LV_TICK_CUSTOM_SYS_TIME_EXPR ((uint32_t)millis())

/*====================
   DPI / 显示尺寸参考
 *====================*/
/* 用于内部计算，设与屏幕 DPI 接近的值 */
#define LV_DPI_DEF 130

/*====================
   特性开关
 *====================*/

/* 动画 */
#define LV_USE_ANIMATION 1

/* 阴影效果（关闭以节省资源） */
#define LV_DRAW_COMPLEX 1
#define LV_SHADOW_CACHE_SIZE 0

/* 图层缓存 */
#define LV_IMG_CACHE_DEF_SIZE 0

/* 渐变 */
#define LV_GRADIENT_MAX_STOPS 2

/* 旋转缓冲（不旋转屏幕时设为 0）*/
#define LV_USE_GPU_STM32_DMA2D 0
#define LV_USE_GPU_NXP_PXP 0
#define LV_USE_GPU_NXP_VG_LITE 0
#define LV_USE_GPU_SDL 0

/*====================
   日志
 *====================*/

/* 调试时开启（正式版本建议关闭以节省资源） */
#define LV_USE_LOG 0
#if LV_USE_LOG
    #define LV_LOG_LEVEL LV_LOG_LEVEL_WARN
    #define LV_LOG_PRINTF 1
#endif

/*====================
   断言
 *====================*/
#define LV_USE_ASSERT_NULL          1
#define LV_USE_ASSERT_MALLOC        1
#define LV_USE_ASSERT_STYLE         0
#define LV_USE_ASSERT_MEM_INTEGRITY 0
#define LV_USE_ASSERT_OBJ           0

/*====================
   字体配置
 *====================*/

/* 内置 Montserrat 字体（数字越大字体越大，消耗 Flash 越多）*/
#define LV_FONT_MONTSERRAT_8  0
#define LV_FONT_MONTSERRAT_10 0
#define LV_FONT_MONTSERRAT_12 1   /* 小字体：副标签用 */
#define LV_FONT_MONTSERRAT_14 1   /* 默认字体 */
#define LV_FONT_MONTSERRAT_16 1   /* 温湿度数值显示用 */
#define LV_FONT_MONTSERRAT_18 0
#define LV_FONT_MONTSERRAT_20 1   /* 图标标题用 */
#define LV_FONT_MONTSERRAT_22 0
#define LV_FONT_MONTSERRAT_24 1   /* 大数据显示用 */
#define LV_FONT_MONTSERRAT_26 0
#define LV_FONT_MONTSERRAT_28 0
#define LV_FONT_MONTSERRAT_30 0
#define LV_FONT_MONTSERRAT_32 0
#define LV_FONT_MONTSERRAT_34 0
#define LV_FONT_MONTSERRAT_36 0
#define LV_FONT_MONTSERRAT_38 0
#define LV_FONT_MONTSERRAT_40 0
#define LV_FONT_MONTSERRAT_42 0
#define LV_FONT_MONTSERRAT_44 0
#define LV_FONT_MONTSERRAT_46 0
#define LV_FONT_MONTSERRAT_48 0

/* 特殊字体 */
#define LV_FONT_MONTSERRAT_12_SUBPX      0
#define LV_FONT_MONTSERRAT_28_COMPRESSED 0
#define LV_FONT_DEJAVU_16_PERSIAN_HEBREW 0
#define LV_FONT_SIMSUN_16_CJK            0

/* 内置符号字体（LVGL 图标集，如电源/风扇/设置图标）*/
#define LV_FONT_UNSCII_8  0
#define LV_FONT_UNSCII_16 0

/* 自定义字体（留空） */
#define LV_FONT_CUSTOM_DECLARE

/* 默认字体（用于 lv_label 未指定字体时） */
#define LV_FONT_DEFAULT &lv_font_montserrat_14

/* 启用 FreeType 字体（不需要，设为 0）*/
#define LV_USE_FONT_SUBPX 1
#if LV_USE_FONT_SUBPX
    #define LV_FONT_SUBPX_BGR 0
#endif

/*====================
   文字渲染
 *====================*/
#define LV_USE_BIDI     0   /* 双向文字（阿拉伯语/希伯来语，不需要）*/
#define LV_USE_ARABIC_PERSIAN_CHARS 0

/*====================
   Widget 组件开关
 *====================*/

/* 基础组件 */
#define LV_USE_ARC        1   /* 圆弧（备用）*/
#define LV_USE_BAR        1   /* 进度条 */
#define LV_USE_BTN        1   /* 按钮（通过样式而非专用对象）*/
#define LV_USE_BTNMATRIX  0
#define LV_USE_CANVAS     0
#define LV_USE_CHECKBOX   0
#define LV_USE_DROPDOWN   0
#define LV_USE_IMG        1   /* 图片（LVGL 图标用）*/
#define LV_USE_LABEL      1   /* 文本标签（温湿度/状态显示核心）*/
    #if LV_USE_LABEL
        #define LV_LABEL_TEXT_SELECTION 0
        #define LV_LABEL_DEF_SCROLL_SPEED 3
        #define LV_LABEL_WAIT_CHAR_COUNT 3
        #define LV_LABEL_LONG_TXT_HINT 0
    #endif
#define LV_USE_LINE       0
#define LV_USE_ROLLER     0
#define LV_USE_SLIDER     0
#define LV_USE_SWITCH     1   /* 开关组件（备用）*/
#define LV_USE_TEXTAREA   0
#define LV_USE_TABLE      0

/* 扩展组件 */
#define LV_USE_ANALOGCLOCK 0
#define LV_USE_CALENDAR    0
#define LV_USE_CHART       0
#define LV_USE_COLORWHEEL  0
#define LV_USE_IMGBTN      0
#define LV_USE_KEYBOARD    0
#define LV_USE_LED         1   /* LED 状态指示灯（用于 ON/OFF 视觉反馈）*/
#define LV_USE_LIST        0
#define LV_USE_MENU        0
#define LV_USE_METER       0
#define LV_USE_MSGBOX      0
#define LV_USE_SPAN        0
#define LV_USE_SPINBOX     0
#define LV_USE_SPINNER     1   /* 加载动画（连接中使用）*/
#define LV_USE_TABVIEW     0
#define LV_USE_TILEVIEW    0
#define LV_USE_WIN         0

/*====================
   主题
 *====================*/

/* 默认主题（简洁，适合小屏幕） */
#define LV_USE_THEME_DEFAULT 1
    #if LV_USE_THEME_DEFAULT
        #define LV_THEME_DEFAULT_DARK 1      /* 深色主题，适合 TFT */
        #define LV_THEME_DEFAULT_GROW 0
        #define LV_THEME_DEFAULT_TRANSITION_TIME 80
    #endif

/* 简洁主题 */
#define LV_USE_THEME_BASIC 1

/* 空主题（自定义用）*/
#define LV_USE_THEME_MONO  0

/*====================
   布局
 *====================*/
#define LV_USE_FLEX  1   /* Flex 布局（用于子容器对齐）*/
#define LV_USE_GRID  0

/*====================
   第三方库
 *====================*/
#define LV_USE_FATFS  0
#define LV_USE_LODEPNG 0
#define LV_USE_SJPG   0
#define LV_USE_GIF    0
#define LV_USE_QRCODE 0
#define LV_USE_FREETYPE 0
#define LV_USE_RLOTTIE 0
#define LV_USE_FFMPEG 0

/*====================
   调试工具（关闭以节省资源）
 *====================*/
#define LV_USE_PERF_MONITOR 0
#define LV_USE_MEM_MONITOR  0
#define LV_USE_REFR_DEBUG   0
#define LV_USE_DEMO_WIDGETS 0
#define LV_USE_DEMO_KEYPAD_AND_ENCODER 0
#define LV_USE_DEMO_BENCHMARK 0
#define LV_USE_DEMO_STRESS   0
#define LV_USE_DEMO_MUSIC    0

#endif /* LV_CONF_H */
#endif /* 文件末尾 */
