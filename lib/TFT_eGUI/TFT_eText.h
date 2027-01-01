#pragma once

#if __has_include(<OpenFontRender.h>)
	#include "OpenFontRender.h"
	OpenFontRender ofr;
#endif

#ifdef OPEN_FONT_RENDERER
  #ifndef TFT_ETEXT_DEFAULT_SIZE
    #define TFT_ETEXT_DEFAULT_SIZE 12
  #endif

/// OpenFontRender size that textWidth() and fontHeight() measure with:
/// the size of the last text drawn, TFT_ETEXT_DEFAULT_SIZE before any.
inline unsigned int& textSize() {
  static unsigned int size = TFT_ETEXT_DEFAULT_SIZE;
  return size;
}

/// Vertical metrics of the font at a size, in pixels.
struct TextMetrics {
  int ascender;   // baseline below the top of the line
  int descender;  // bottom of the line below the baseline
  int width;      // width of the glyphs
};

/// OpenFontRender's bounding box starts at the top of the line box but ends
/// at baseline + descender (descender is negative), so the two alignments
/// give ascender - descender and ascender + descender; the metrics follow.
inline TextMetrics textMetrics(const char* text, const unsigned int size) {
  const FT_BBox top = ofr.calculateBoundingBox(0, 0, size, Align::TopLeft, Layout::Horizontal, text);
  const FT_BBox bottom = ofr.calculateBoundingBox(0, 0, size, Align::BottomLeft, Layout::Horizontal, text);
  const int line_h = -bottom.yMin;            // ascender - descender
  const int short_h = top.yMax - top.yMin;    // ascender + descender
  return { (line_h + short_h) / 2, (line_h - short_h) / 2, (int)(top.xMax - top.xMin) };
}
#endif

template<typename TCanvas>
inline void setOutput(TCanvas& canvas) {
  #ifdef OPEN_FONT_RENDERER
    ofr.setDrawer(canvas);
  #endif
}

template<typename TCanvas>
inline void setTextColor(
  TCanvas& canvas, 
  const uint16_t fcolor, const uint16_t bcolor) 
{
  #if defined(OPEN_FONT_RENDERER)
    ofr.setFontColor(fcolor, bcolor);
  #else
    canvas.setTextColor(fcolor, bcolor); 
  #endif
}

template<typename TCanvas>
inline bool loadFont(
  TCanvas& canvas, 
  const uint8_t* array, const size_t size)
{
  #if defined(OPEN_FONT_RENDERER)
    if (ofr.loadFont(array, size)) {
      log_e("Open Font Loaded: Error\n");
      return false;
    }
    log_i("Open Font Loaded: OK\n");
    return true;
  #endif
    return canvas.loadFont(array);
}

template<typename TCanvas>
inline uint32_t textWidth(
  TCanvas& canvas, 
  const char* text) 
{
  #if defined(OPEN_FONT_RENDERER)
    return textMetrics(text, textSize()).width;
  #endif
  return (uint32_t)canvas.textWidth(text);
}

template<typename TCanvas>
uint32_t textWidth(
  TCanvas& canvas, 
  const int value) 
{
  std::string s = std::to_string(value);
  return textWidth(canvas, s.c_str());
}

template<typename TCanvas>
uint32_t fontHeight(TCanvas& canvas)
{
  #if defined(OPEN_FONT_RENDERER)
    const auto m = textMetrics("0", textSize());
    return m.ascender + m.descender;
  #endif
    return canvas.fontHeight();
}

#ifdef OPEN_FONT_RENDERER
/// Draws text so that the point (x, y) is at the fractions (dx, dy) of the
/// box of its glyphs: 0, 0 is the top-left corner, 0.5, 0.5 the middle.
/// The box goes from the top of the digits and capitals to the baseline.
template<typename TCanvas>
inline void drawAligned(
  TCanvas& canvas,
  const int x, const int y,
  const char* text,
  const uint8_t size,
  const uint16_t fcolor, const uint16_t bcolor,
  const float dx, const float dy)
{
  textSize() = size;
  const FT_BBox box = ofr.calculateBoundingBox(0, 0, size, Align::TopLeft, Layout::Horizontal, text);
  const auto m = textMetrics(text, size);
  const int glyphs_w = box.xMax - box.xMin;
  const int glyphs_h = m.ascender - m.descender;    // top of the digits to the baseline
  const int glyphs_top = m.descender;               // below the top of the line box

  const Align align = ofr.getAlignment();
  ofr.setDrawer(canvas);
  ofr.setFontSize(size);
  ofr.setAlignment(Align::TopLeft);
  ofr.setFontColor(fcolor);
  ofr.setBackgroundColor(bcolor);
  ofr.drawString(text,
    x - box.xMin - (int)(glyphs_w * dx + 0.5f),
    y - glyphs_top - (int)(glyphs_h * dy + 0.5f),
    fcolor, bcolor);
  ofr.setAlignment(align);
}
#endif

/// Draws text with its middle on (x, y).
template<typename TCanvas>
bool drawCenteredString(
  TCanvas& canvas,
  const int x, const int y, 
  const char* text, 
  const uint8_t size, 
  const uint16_t fcolor, const uint16_t bcolor)
{
#ifdef OPEN_FONT_RENDERER
  drawAligned(canvas, x, y, text, size, fcolor, bcolor, 0.5f, 0.5f);
#else
  canvas.setTextColor(fcolor, bcolor);
  canvas.setTextDatum(MC_DATUM);
  canvas.drawString(text, x, y);
  canvas.setTextDatum(TL_DATUM);
#endif
  return true;
}

/// Draws text with its top-left corner on (x, y).
template<typename TCanvas>
bool drawString(
  TCanvas& canvas,
  const int x, const int y, 
  const char* text, 
  const uint8_t size, 
  const uint16_t fcolor, const uint16_t bcolor)
{
#ifdef OPEN_FONT_RENDERER
  drawAligned(canvas, x, y, text, size, fcolor, bcolor, 0.0f, 0.0f);
#else
  canvas.setTextColor(fcolor, bcolor);
  canvas.setTextDatum(TL_DATUM);
  canvas.drawString(text, x, y);
#endif
  return true;
}
