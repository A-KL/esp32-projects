#pragma once

#include <Lcd.h>

#define INDICATOR_WIDTH   15
#define INDICATOR_PADDING 40

struct ui_progress_t {
  int16_t x = 0;
  int16_t y = 0; 
  int32_t w = 40;
  int32_t h = 15;
  bool center_mark = true;

  int16_t value = 0;
  int16_t actual_value = 0;
  bool stop = false;

  bool inline changed() const { 
    return (value != actual_value);
  }
};

static ui_progress_t left  { 5, 5,                     TFT_HEIGHT - 5 * 2, INDICATOR_WIDTH };
static ui_progress_t right { 5, 5 + INDICATOR_PADDING, TFT_HEIGHT - 5 * 2, INDICATOR_WIDTH };

void ui_draw_progress_background(TFT_eSPI &tft, const ui_progress_t& context)
{
  const auto b = 1;

  tft.drawRect(context.x, context.y,  context.w, context.h, Color::White);

 if (context.center_mark) {
    tft.drawLine(
      context.x + context.w/2,
      context.y + b + 1, 
      
      context.x + context.w/2, 
      context.y + context.h - b - 2,

      Color::White);
  }
}

void ui_draw_progress_value(TFT_eSPI &tft, ui_progress_t& context)
{
  const auto b = 1;
  const auto diff = static_cast<int>(context.actual_value) - context.value;
  
  if (diff == 0 || context.w <= 2 || context.h <= 2) {
    return;
  }

  const int old_value = context.actual_value;
  const int new_value = context.value;
  const int center = context.x + context.w / 2;
  const int y = context.y + 1;
  const int h = context.h - 2;
  const int max_left = center - (context.x + 1);
  const int max_right = context.x + context.w - 2 - center;

  const auto extent = [](const int value, const int available) {
    const int magnitude = value < 0 ? -value : value;
    const int clamped_magnitude = magnitude > 255 ? 255 : magnitude;
    return clamped_magnitude * available / 255;
  };

  const auto draw_segment = [&](const bool negative, const int offset, const int width, const Color& color) {
    if (width <= 0) {
      return;
    }

    const int x = negative ? center - offset - width : center + 1 + offset;
    tft.fillRect(x, y+b, width, h-b*2, color);
  };

  const bool old_negative = old_value < 0;
  const bool new_negative = new_value < 0;
  
  const int old_width = extent(old_value, old_negative ? max_left : max_right);
  const int new_width = extent(new_value, new_negative ? max_left : max_right);

  if (old_negative != new_negative) {
    draw_segment(old_negative, 0, old_width, Color::Black);
    draw_segment(new_negative, 0, new_width, Color::White);
  } else if (new_width > old_width) {
    draw_segment(new_negative, old_width, new_width - old_width, Color::White);
  } else if (new_width < old_width) {
    draw_segment(new_negative, new_width, old_width - new_width, Color::Black);
  }

  context.actual_value = context.value;
}

// Public

void ui_draw_background(TFT_eSPI &tft)
{
  ui_draw_progress_background(tft, left);
  ui_draw_progress_background(tft, right);

  tft.drawCentreString("100%", tft.width()/2, tft.height()/2-2);
}

void ui_draw_values(TFT_eSPI &tft, int16_t left_value = 0, int16_t right_value = 0)
{
  left.value = left_value;
  right.value = right_value;

  ui_draw_progress_value(tft, left);
  ui_draw_progress_value(tft, right);
}