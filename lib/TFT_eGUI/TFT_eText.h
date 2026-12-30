#pragma once


#if __has_include(<OpenFontRender.h>)
	#include "OpenFontRender.h"
	OpenFontRender ofr;

#endif

void InitFont() {
  #ifdef OPEN_FONT_RENDERER
    ofr.setDrawer(tft);
  #endif
}

void LoadFont(const uint8_t* array, const size_t size)
{
  #if defined(OPEN_FONT_RENDERER)
    if (ofr.loadFont(array, size)) {
      // log_e("Open Font Loaded: Error\n");
      return;
    }
    // log_i("Open Font Loaded: OK\n");
  #else
    tft->loadFont(array);
    //_display->loadFont(NotoSansBold15);
  #endif
}

uint32_t textWidth(const char* text) {
  #if defined(OPEN_FONT_RENDERER)
    return ofr.getTextWidth(text);
  #else
    tft->loadFont(array);
    //_display->loadFont(NotoSansBold15);
    return 0;
  #endif
}

int textWidth(int number) {
  std::string s = std::to_string(number);
  return textWidth(s.c_str());
}

	// void DrawText(int x, int y, int w, int h, const char* text, const TColor& color, const TColor& background = TColor::Black)
	// {
	// #ifdef OPEN_FONT_RENDERER
	// 	ofr.setFontSize(_fontSize);
	// 	ofr.setCursor(x + w/2, y-2);
	// 	ofr.setFontColor((unsigned short)color, (unsigned short)background);
	// 	ofr.cprintf(text);
	// #else
	// 	_display->setTextColor((unsigned short)color, (unsigned short)background);
	// 	_display->drawCentreString(text, x + w/2, y + (h - _display->fontHeight() + 2) / 2);
	// #endif
	// }