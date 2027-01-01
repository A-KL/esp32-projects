#pragma once

#include <vector>
#include "TFT_eText.h"

class TFT_eLabel : public TFT_eWidget
{
    public:
        TFT_eLabel(TFT_eSPI* tft, const char* text, int16_t border = 0, int16_t color = TFT_DARKGREY, int16_t top = 0, int16_t left = 0, const int16_t width = -1, const int16_t height = -1) 
        : TFT_eWidget(tft, width, height, top, left), _text_updated(text), borders_thickness{border, border, border, border}, foreground_color(color)
        { }

        int foreground_color = TFT_DARKGREY;
        int background_color = TFT_BLACK;

        int borders_thickness[4] = {0, 0, 0, 0};

        void init() 
        {
            // signed: height and width default to -1
            const int text_h = (int)fontHeight(_canvas);
            height = text_h > height ? text_h : height;
            height += borders_thickness[1];
            height += borders_thickness[3];
            height += default_padding_h;

            const int text_w = (int)textWidth(_canvas, _text_updated);
            width = text_w > width ? text_w : width;
            width += borders_thickness[0];
            width += borders_thickness[2];
            width += default_padding_w;

            _canvas.deleteSprite();
            _canvas.setColorDepth(16);
            _canvas.createSprite(width, height);
            _canvas.setSwapBytes(true);

            create(width, height, background_color);
        }

        void update()
        {
            if (_text_updated == _text) {
                return;
            }

            _text = _text_updated;

            _canvas.fillSprite(background_color);

            if (borders_thickness[0] > 0) {
                _canvas.drawWideLine(0, 0, 0, 0 + height, 
                    borders_thickness[0], 
                    foreground_color);
            }

            if (borders_thickness[1] > 0) {
                _canvas.drawWideLine(0, 0, 0 + width, 0, 
                    borders_thickness[1], 
                    foreground_color);
            }

            if (borders_thickness[2] > 0) {
                _canvas.drawWideLine(0 + width - 1, 0, 0 + width - 1, 0 + height, 
                    borders_thickness[2], 
                    foreground_color);
            }

            if (borders_thickness[3] > 0) {
                _canvas.drawWideLine(0, 0 + height - 1, 1 + width, 0 + height - 1, 
                    borders_thickness[3], 
                    foreground_color);
            }

           // auto text_string = String(_text);
            //_canvas.setTextColor(foreground_color);
            //_canvas.drawCentreString(_text, width/2,  , 1);

            drawCentreString(_canvas, width/2, height/2, _text, _fontSize, foreground_color, background_color);

            _canvas.pushSprite(left, top);
        }

        inline void setText(const char* text)
        {
            _text_updated = text;
        }

        inline void setFontSize(const uint8_t fontSize)
        {
            _fontSize = fontSize;
        }

    private:
        const char* _text = nullptr;
        const char* _text_updated;
        uint8_t _fontSize = 12;

        const int default_padding_w = 2;
        const int default_padding_h = 2;
};