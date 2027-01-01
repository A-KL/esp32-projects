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

// Screen areas (landscape: TFT_HEIGHT x TFT_WIDTH, e.g. 480 x 320):
// header (empty for now), main section with the meter, footer with the labels
constexpr int GUI_SCREEN_W = TFT_HEIGHT;
constexpr int GUI_SCREEN_H = TFT_WIDTH;
constexpr int GUI_HEADER_H = 30;
constexpr int GUI_FOOTER_H = 30;
constexpr int GUI_MAIN_TOP = GUI_HEADER_H;
constexpr int GUI_FOOTER_TOP = GUI_SCREEN_H - GUI_FOOTER_H;
constexpr int GUI_MAIN_H = GUI_FOOTER_TOP - GUI_MAIN_TOP;
const static int GUI_DIVIDER_COLOR = TFT_DARK_DARK_GRAY;

// The meter in the main section: a scale on the left and on the right, in
// between 8 upright progress bars (7.1 surround) in 4 pairs, with the channel
// names below. The layout is symmetric.
// Progress bars and the scale taller than wide are drawn vertically.
constexpr int GUI_METER_LEFT = 10;
constexpr int GUI_SCALE_W = 40;
constexpr int GUI_SCALE_PADDING = 10;               // TFT_eScale::start_padding
constexpr int GUI_CHANNELS = 8;
constexpr int GUI_BAR_W = 16;
constexpr int GUI_CHANNEL_LABEL_H = 20;
constexpr int GUI_BAR_TOP = GUI_MAIN_TOP + GUI_SCALE_PADDING;
// Bar height: exactly whole segments (level_pb_style: 32 segments,
// 3 px apart) plus the bar's 1 px inner margin at top and bottom,
// so all segments have the same height and the bar ends at the scale marks.
constexpr int GUI_SEGMENTS = 32;
constexpr int GUI_SEGMENT_GAP = 3;
constexpr int GUI_BAR_MAX_H = GUI_MAIN_H - GUI_SCALE_PADDING - GUI_CHANNEL_LABEL_H - 3;
constexpr int GUI_SEGMENT_H = (GUI_BAR_MAX_H - 2 - GUI_SEGMENT_GAP * (GUI_SEGMENTS - 1)) / GUI_SEGMENTS;
constexpr int GUI_BAR_H = GUI_SEGMENTS * GUI_SEGMENT_H + GUI_SEGMENT_GAP * (GUI_SEGMENTS - 1) + 2;

// Level bars: green, red in the top 10 %, switched off segments dark gray
const static TFT_eSolidBrush OffSegmentBrush(TFT_DARK_DARK_GRAY);
const static TFT_eProgressBar_SegmentedValueStyle level_pb_style(
    &GreenBrush, &RedBrush, &OffSegmentBrush, &OffSegmentBrush, GUI_SEGMENT_GAP, GUI_SEGMENTS);
constexpr int GUI_SCALE_RIGHT_LEFT = GUI_SCREEN_W - GUI_METER_LEFT - GUI_SCALE_W;   // mirror of scale_left
constexpr int GUI_BARS_LEFT = GUI_METER_LEFT + GUI_SCALE_W + 10;
constexpr int GUI_BARS_RIGHT = GUI_SCALE_RIGHT_LEFT - 10;
constexpr int GUI_PAIRS = GUI_CHANNELS / 2;
constexpr int GUI_PAIR_GAP = 10;                    // between the two bars of a pair
constexpr int GUI_PAIR_W = 2 * GUI_BAR_W + GUI_PAIR_GAP;
constexpr int GUI_PAIR_PITCH = (GUI_BARS_RIGHT - GUI_BARS_LEFT) / GUI_PAIRS;

/// Pairs are spread evenly, the two bars of a pair stand close together
constexpr int gui_bar_left(int channel)
{
    return GUI_BARS_LEFT + (channel / 2) * GUI_PAIR_PITCH + (GUI_PAIR_PITCH - GUI_PAIR_W) / 2
        + (channel % 2) * (GUI_BAR_W + GUI_PAIR_GAP);
}

// Channel order of the bars (index into channel_pb)
enum gui_channel_t {
    FRONT_LEFT = 0, 
    FRONT_RIGHT, 
    CENTER, LFE,
    SIDE_LEFT, 
    SIDE_RIGHT, 
    REAR_LEFT, 
    REAR_RIGHT
};

TFT_eLed main_led(&tft);
TFT_eLed second_led(&tft);

TFT_eLabel bps_label(&tft, "32 bps", 2, TFT_DARK_DARK_GRAY);
TFT_eLabel freq_label(&tft, "44K Hz", 2, TFT_GREEN);

TFT_ePanel main_panel(&tft, &YellowChevronBrush, 0, 100, TFT_HEIGHT, 20);

// the first and last mark of the scale at the top and bottom of the bars
TFT_eScale scale_left(&tft, 
    {0, -6, -12, -18, -24, -30, -36, -42}, 
    GUI_SCALE_W,
    GUI_BAR_H + 5 * 2,
    GUI_METER_LEFT, 
    GUI_BAR_TOP - 5);

// the same scale on the right side of the screen
TFT_eScale scale_right(&tft, 
    {0, -6, -12, -18, -24, -30, -36, -42}, 
    GUI_SCALE_W,
    GUI_BAR_H + 5 * 2,
    GUI_SCALE_RIGHT_LEFT, 
    GUI_BAR_TOP - 5);

TFT_eProgressBar channel_pb[GUI_CHANNELS] = {
    { &tft, &level_pb_style, gui_bar_left(0), GUI_BAR_TOP, GUI_BAR_W, GUI_BAR_H },   // left, top, width, height
    { &tft, &level_pb_style, gui_bar_left(1), GUI_BAR_TOP, GUI_BAR_W, GUI_BAR_H },
    { &tft, &level_pb_style, gui_bar_left(2), GUI_BAR_TOP, GUI_BAR_W, GUI_BAR_H },
    { &tft, &level_pb_style, gui_bar_left(3), GUI_BAR_TOP, GUI_BAR_W, GUI_BAR_H },
    { &tft, &level_pb_style, gui_bar_left(4), GUI_BAR_TOP, GUI_BAR_W, GUI_BAR_H },
    { &tft, &level_pb_style, gui_bar_left(5), GUI_BAR_TOP, GUI_BAR_W, GUI_BAR_H },
    { &tft, &level_pb_style, gui_bar_left(6), GUI_BAR_TOP, GUI_BAR_W, GUI_BAR_H },
    { &tft, &level_pb_style, gui_bar_left(7), GUI_BAR_TOP, GUI_BAR_W, GUI_BAR_H },
};

// the stereo input drives the front pair
TFT_eProgressBar& left_pb = channel_pb[FRONT_LEFT];
TFT_eProgressBar& right_pb = channel_pb[FRONT_RIGHT];

TFT_eLabel channel_label[GUI_CHANNELS] = {
    { &tft, "FL" }, { &tft, "FR" }, { &tft, "C" }, { &tft, "LFE" },
    { &tft, "SL" }, { &tft, "SR" }, { &tft, "RL" }, { &tft, "RR" },
};

void gui_set_input(int input)
{
    bps_label.foreground_color = TFT_DARK_DARK_GRAY;
    freq_label.foreground_color = TFT_DARK_DARK_GRAY;

    // switch (input)
    // {
    // case 0:
    //     adc_label.foreground_color = TFT_CYAN;
    //     break;
    //  case 1:
    //     i2s_label.foreground_color = TFT_GREEN;
    //     break;
    // case 2:
    //     disabled_label.foreground_color = TFT_YELLOW;
    //     break;
    // }

    bps_label.update();
    freq_label.update();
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
    // scale_left.load_font(NotoSansBold15);
    scale_left.start_padding = GUI_SCALE_PADDING;
    scale_left.interval_layout = Bottom;     // vertical scale: marks on the right side only, next to the bars
    scale_left.show_labels = true;
    scale_left.horizontal_labels = true;     // upright text
    scale_left.fontSize(10);
    // scale.background_color = TFT_RED;

    scale_left.init();
    scale_left.begin();

    // scale_right.load_font(NotoSansBold15);
    scale_right.start_padding = GUI_SCALE_PADDING;
    scale_right.interval_layout = Top;      // vertical scale: marks on the left side only, next to the bars
    scale_right.show_labels = true;
    scale_right.horizontal_labels = true;   // upright text
    scale_right.fontSize(10);

    scale_right.init();
    scale_right.begin();

    // Progress bars with the channel names below
    for (int i = 0; i < GUI_CHANNELS; i++) {
        auto& pb = channel_pb[i];
        pb.max = 1200;
        pb.value = 1200;                   // TFT_eProgressBar starts at 50
        pb.background_color = TFT_BLACK;
        pb.init();
        pb.begin();

        auto& label = channel_label[i];
        label.foreground_color = TFT_LIGHTGREY;
        label.load_font(NotoSansBold15);
        label.init();                   // size from the text
        label.left = gui_bar_left(i) + GUI_BAR_W / 2 - label.width / 2;
        label.top = GUI_BAR_TOP + GUI_BAR_H + 3 + (GUI_CHANNEL_LABEL_H - label.height) / 2;
        label.begin();
    }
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

    gui_footer_label_init(bps_label, 15);
    gui_footer_label_init(freq_label, bps_label.left + bps_label.width + 5);
}

void gui_progress_bars_update()
{
    for (auto& pb : channel_pb) {
        pb.update();
    }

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

    loadFont(tft, NotoSans_Bold, sizeof(NotoSans_Bold));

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