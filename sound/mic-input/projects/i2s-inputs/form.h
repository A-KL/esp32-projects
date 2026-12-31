#pragma once

#include <Lcd.h>
#include <TFT_eGUI.h>

#include "TrueType/NotoSans_Bold.h"

#if (TFT_HEIGHT > 320)
    #include "GFXfont/Orbitron_Bold_12.h"
#else
    #include "VLW/NotoSansBold15.h"
#endif

#include "VLW/NotoSansBold15.h"
#include "VLW/NotoSansMonoSCB20.h"

const static TFT_eGradientBrush GreenGradientBrush(TFT_GREENYELLOW, TFT_GREEN, true);
const static TFT_eGradientBrush RedGradientBrush(TFT_RED, TFT_DARK_RED_12, true);
const static TFT_eChevronBrush YellowChevronBrush(TFT_YELLOW, TFT_DARK_DARK_GRAY);

const static TFT_eProgressBar_SimpleValueStyle lime_gradient_pb_style(GreenGradientBrush);
const static TFT_eProgressBar_SimpleValueStyle red_gradient_pb_style(RedGradientBrush);
const static TFT_eProgressBar_SimpleValueStyle chevron_pb_style(YellowChevronBrush);
const static TFT_eProgressBar_SegmentedValueStyle lime_segmented_pb_style(&GreenBrush, &RedBrush, &DarkGreenBrush, &DarkRedBrush, 3, 32);

const static TFT_eProgressBar_SegmentedValueStyle lime_segmented_vertical_style(
    { {0, &YellowBrush}, {1, &GreenBrush}, {10, &YellowBrush}, {11, &GreenBrush}},
    { {0, &DarkGreenBrush} },
    3, 
    60);

TFT_eLed main_led(&tft);
TFT_eLed second_led(&tft);

TFT_ePanel main_panel(&tft, &YellowChevronBrush, 0, 100, TFT_HEIGHT, 20);

TFT_eLabel adc_label(&tft, "ADC", 4, TFT_DARK_DARK_GRAY);
TFT_eLabel i2s_label(&tft, "I2S", 4, TFT_GREEN);
TFT_eLabel disabled_label(&tft, "OPT", 4, TFT_DARK_DARK_GRAY);
TFT_eLabel ovr_label(&tft, "OVR", 4, TFT_DARK_DARK_GRAY);

// Screen areas (landscape: TFT_HEIGHT x TFT_WIDTH, e.g. 480 x 320):
// header (empty for now), main section with the meter, footer with the labels
constexpr int GUI_SCREEN_W = TFT_HEIGHT;
constexpr int GUI_SCREEN_H = TFT_WIDTH;
constexpr int GUI_HEADER_H = 32;
constexpr int GUI_FOOTER_H = 32;
constexpr int GUI_MAIN_TOP = GUI_HEADER_H;
constexpr int GUI_FOOTER_TOP = GUI_SCREEN_H - GUI_FOOTER_H;
constexpr int GUI_MAIN_H = GUI_FOOTER_TOP - GUI_MAIN_TOP;
const static int GUI_DIVIDER_COLOR = TFT_DARK_DARK_GRAY;

// The meter, upright and centred in the main section:
// scale (65) | 5 | left_pb (20) | 10 | right_pb (20) = 120 px wide.
// Progress bars and the scale taller than wide are drawn vertically.
// A progress bar taller than wide is drawn vertically, filling from the bottom.
constexpr int GUI_METER_W = 120;
constexpr int GUI_METER_LEFT = 10;

TFT_eScale scale(&tft, {0, -6, -12, -18, -24, -30, -36, -42}, 40, GUI_MAIN_H, GUI_METER_LEFT, GUI_MAIN_TOP);

TFT_eProgressBar left_pb(&tft, &lime_segmented_pb_style, GUI_METER_LEFT + 70, GUI_MAIN_TOP + 5, 20, GUI_MAIN_H - 10);
TFT_eProgressBar right_pb(&tft, &lime_segmented_pb_style, GUI_METER_LEFT + 100, GUI_MAIN_TOP + 5, 20, GUI_MAIN_H - 10);

void gui_set_input(int input)
{
    adc_label.foreground_color = TFT_DARK_DARK_GRAY;
    i2s_label.foreground_color = TFT_DARK_DARK_GRAY;
    disabled_label.foreground_color = TFT_DARK_DARK_GRAY;

    switch (input)
    {
    case 0:
        adc_label.foreground_color = TFT_CYAN;
        break;
     case 1:
        i2s_label.foreground_color = TFT_GREEN;
        break;
    case 2:
        disabled_label.foreground_color = TFT_YELLOW;
        break;
    }

    adc_label.update();
    i2s_label.update();
    disabled_label.update();
}

void gui_led_init() 
{
    main_led.top = 130;
    main_led.left = 15;
    main_led.padding = 4;
    main_led.checked = true;

    second_led.top = 130;
    second_led.left = 40;
    second_led.padding = 4;
    second_led.checked = false;
    second_led.round = false;
    second_led.on_color = TFT_RED;
    second_led.on_color_to = TFT_DARK_RED_12;
    second_led.off_color = TFT_DARK_RED_8;

    main_led.init();
    second_led.init();

    main_led.begin();
    second_led.begin();
}

void gui_notify_init() 
{
    main_panel.init();
    main_panel.begin();
}

void gui_meter_init() 
{
    // Left progress bar
    left_pb.max = 1200;
    left_pb.background_color = TFT_BLACK;

    // Scale: 3 at the top, -20 at the bottom
    scale.load_font(NotoSansBold15);
    scale.interval_layout = Bottom;     // vertical scale: marks on the right side only, next to the bars
    scale.show_labels = true;
    scale.horizontal_labels = true;     // upright text

    // Right progress bar
    right_pb.max = 1200;
    right_pb.background_color = TFT_BLACK;

    // right_pb.borders_thickness[0] = 1;
    // right_pb.borders_thickness[1] = 1;
    // right_pb.borders_thickness[2] = 1;
    // right_pb.borders_thickness[3] = 1; 

    left_pb.init();
    right_pb.init();

    left_pb.begin();
    right_pb.begin();

    scale.init();
    scale.begin();
}

void gui_header_init()
{
    // empty for now: only the divider to the main section
    tft.drawFastHLine(0, GUI_HEADER_H - 1, GUI_SCREEN_W, GUI_DIVIDER_COLOR);
}

/// Places a label in the footer, vertically centred (its height is known after init())
void gui_footer_label_init(TFT_eLabel& label, int left)
{
    label.load_font(NotoSansMonoSCB20);
    label.init();
    label.left = left;
    label.top = GUI_FOOTER_TOP + (GUI_FOOTER_H - label.height) / 2;
    label.begin();
}

void gui_footer_init()
{
    tft.drawFastHLine(0, GUI_FOOTER_TOP, GUI_SCREEN_W, GUI_DIVIDER_COLOR);

    gui_footer_label_init(adc_label, 15);
    gui_footer_label_init(i2s_label, adc_label.left + adc_label.width + 5);
    gui_footer_label_init(disabled_label, i2s_label.left + i2s_label.width + 5);
    gui_footer_label_init(ovr_label, disabled_label.left + disabled_label.width + 5);
}

void gui_progress_bars_update()
{
    ovr_label.foreground_color = right_pb.value > 1000 ? TFT_RED : TFT_DARK_DARK_GRAY;

    left_pb.update();
    right_pb.update();

    // ovr_label.update();

    // if (last_update_ms - millis() > 100) {
    //     last_update_ms = millis();

    //     if (YellowChevronBrush.left > 200) {
    //         YellowChevronBrush.left = -10;
    //     } else{
    //         YellowChevronBrush.left--;
    //     }
    //     gui_panel_update(main_panel);
    // } 
}

void gui_init() 
{
    tft.init();
    tft.setRotation(TFT_ROTATE);
    tft.setSwapBytes(true);
    tft.fillScreen(TFT_BLACK);

    InitFont();

    gui_header_init();
    gui_meter_init();
    gui_footer_init();

    //gui_notify_init();
    //gui_init_spectrum();
}

void gui_update()
{
    // if (gui_cpu_get_cores() > 1) {
    //     return;
    // }
    gui_progress_bars_update();
}