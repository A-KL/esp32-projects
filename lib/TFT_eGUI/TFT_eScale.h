#pragma once

#include <vector>
#include "TFT_eSPI_Ex.h"
#include "TFT_eWidget.h"
#include "TFT_eText.h"

enum TFT_eScale_Indicators {
    None = 0,
    Top = 1,
    Bottom = 2,
    Both = 3
};

class TFT_eScale : public TFT_eWidget
{
    public:
        TFT_eScale(TFT_eSPI *tft, const std::vector<int>& values, const int16_t width, const int16_t height, int16_t top = 0, int16_t left = 0) 
            : TFT_eWidget(tft, width, height, top, left), _values(values.begin(), values.end()), _text_rotation(tft)
        {
        }

        int start_padding = 15;
        int interval_width = 2;

        int background_color = TFT_BLACK;
        int foreground_color = TFT_DARKGREY;

        TFT_eScale_Indicators interval_layout = Top;

        bool show_labels = true;
        bool show_intervals = true;
        bool show_sub_intervals = true;

        bool horizontal_labels = true;

        void init()
        {
            create(width, height, background_color);
        }

        void load_font(const uint8_t array[])
        {
            TFT_eWidget::load_font(array);
            _text_rotation.loadFont(array);
        }

        void fontSize(uint8_t size) {
            _fontSize = size;
        }

        void update() {}

        void begin() 
        {
            // a scale taller than wide is drawn vertically
            if (height > width) {
                begin_vertical();
                return;
            }

            auto mark_w = interval_width;
            auto marks_count = _values.size();

            auto long_marks_interval = get_indicator_interval();
            auto long_marks_length = get_indicator_length_horizontal();

            auto long_start_padding = start_padding;
            auto short_start_padding = long_start_padding + long_marks_interval / 2;

            if (long_marks_length > 0 && show_intervals) 
            {
                for (auto i = 0; i < marks_count; i++)
                {
                    if (interval_layout == Top || interval_layout == Both)
                    {
                        _canvas.drawWideLine(
                            long_start_padding + long_marks_interval*i - mark_w/2, 0, 
                            long_start_padding + long_marks_interval*i - mark_w/2, long_marks_length,
                            mark_w,
                            foreground_color);
                    }

                    if (interval_layout == Bottom || interval_layout == Both)
                    {
                        _canvas.drawWideLine(
                            long_start_padding + long_marks_interval*i - mark_w/2, height - long_marks_length, 
                            long_start_padding + long_marks_interval*i - mark_w/2, height,
                            mark_w,
                            foreground_color);
                    }
                }
            }

            if (show_labels) 
            {
                //_canvas.setTextColor(foreground_color, background_color);
                
                auto text_center = get_text_center();
                auto text_h = fontHeight(_canvas) + 1;

                for (auto i = 0; i < marks_count; i++)
                {
                    auto label = std::to_string(_values[marks_count - i - 1]).c_str();

                    if (!horizontal_labels)
                    {
                        auto text_w = textWidth(_canvas, label) + 1;

                        _text_rotation.setColorDepth(16);
                        _text_rotation.createSprite(text_w, text_h);
                        _text_rotation.setSwapBytes(true);

                        // _text_rotation.setTextColor(foreground_color, background_color);
                        // _text_rotation.drawString(label, 0, 0);

                        drawCenteredString(_text_rotation, 
                                0,0, 
                                label, _fontSize, 
                                foreground_color, background_color);

                        
                        _canvas.setPivot(start_padding + long_marks_interval * i - mark_w/2, text_center); //long_marks_length + text_h

                        _text_rotation.pushRotated(&_canvas, 90, background_color);
                        _text_rotation.deleteSprite();
                    }
                    else
                    {
                        // _canvas.drawCentreString(
                        //     label, 
                        //     start_padding + long_marks_interval * i - mark_w/2, 
                        //     text_center - text_h / 2, 
                        //     1);

                        drawCenteredString(_canvas, 
                                start_padding + long_marks_interval * i - mark_w/2, 
                                text_center - text_h / 2,
                                label,
                                12,
                                foreground_color, background_color);
                    }
                }
            }

            if (long_marks_length > 1 && show_sub_intervals) 
            {
                for (auto i = 0; i < marks_count - 1; i++)
                {
                    if (interval_layout == Top || interval_layout == Both)
                    {
                        _canvas.drawWideLine(
                            short_start_padding + long_marks_interval * i - mark_w/2, 0, 
                            short_start_padding + long_marks_interval * i - mark_w/2, long_marks_length / 2,
                            mark_w,
                            foreground_color);
                    }
                    if (interval_layout == Bottom || interval_layout == Both)
                    {
                        _canvas.drawWideLine(
                            short_start_padding + long_marks_interval * i - mark_w/2, height - long_marks_length / 2, 
                            short_start_padding + long_marks_interval * i - mark_w/2, height,
                            mark_w,
                            foreground_color);
                    }
                }
            }

            push(left, top);
        }

    private:
        std::vector<int> _values;
        TFT_eSprite _text_rotation;

        uint8_t _fontSize = 12;

        /// Vertical scale: the first value at the top, the last at the bottom.
        /// interval_layout Top puts the marks on the left side, Bottom on the
        /// right side, Both on both sides; the labels are in between.
        /// horizontal_labels: true for upright text, false for text turned 90 degrees.
        void begin_vertical()
        {
            const int marks_count = _values.size();
            if (marks_count < 2) {
                push(left, top);
                return;
            }

            const int mark_w = interval_width;
            const bool left_marks = show_intervals && (interval_layout == Top || interval_layout == Both);
            const bool right_marks = show_intervals && (interval_layout == Bottom || interval_layout == Both);

            // marks get the width that is left next to the widest label
            int text_w = 0;
            if (show_labels) {
                for (auto value : _values) {
                    auto text_width = textWidth(_canvas, std::to_string(value).c_str()) + 1;
                    if (!horizontal_labels) text_width = fontHeight(_canvas) + 1;
                    if (text_w < text_width) text_w = text_width;
                }
            }
            const int sides = (left_marks ? 1 : 0) + (right_marks ? 1 : 0);
            const int marks_length = sides > 0 ? (width - text_w - 8) / sides : 0;

            // marks from start_padding at the top to start_padding above the bottom
            const float interval = (float)(height - 2 * start_padding) / (marks_count - 1);
            auto mark_y = [&](float i) { return start_padding + (int)(i * interval); };

            for (auto i = 0; i < marks_count; i++)
            {
                const int y = mark_y(i);

                if (marks_length > 0) {
                    if (left_marks) {
                        _canvas.fillRect(0, y - mark_w / 2, marks_length, mark_w, foreground_color);
                    }
                    if (right_marks) {
                        _canvas.fillRect(width - marks_length, y - mark_w / 2, marks_length, mark_w, foreground_color);
                    }

                    if (show_sub_intervals && i + 1 < marks_count) {
                        const int sub_y = mark_y(i + 0.5f);
                        if (left_marks) {
                            _canvas.fillRect(0, sub_y - mark_w / 2, marks_length / 2, mark_w, foreground_color);
                        }
                        if (right_marks) {
                            _canvas.fillRect(width - marks_length / 2, sub_y - mark_w / 2, marks_length / 2, mark_w, foreground_color);
                        }
                    }
                }

                if (show_labels)
                {
                    // middle of the space between the marks
                    const int text_left = left_marks ? marks_length : 0;
                    const int text_right = right_marks ? width - marks_length : width;
                    const int text_x = (text_left + text_right) / 2;
                    const auto label = std::to_string(_values[i]);

                    if (horizontal_labels)
                    {
                        // _canvas.setTextColor(foreground_color, background_color);
                        // _canvas.setTextDatum(MC_DATUM);     // centred on the mark
                        // _canvas.drawString(label.c_str(), text_x, y);
                        // _canvas.setTextDatum(TL_DATUM);

                        // setTextColor(_canvas, foreground_color, background_color);
                        drawCenteredString(_canvas, 
                            text_x, y, 
                            label.c_str(), _fontSize, 
                            foreground_color, background_color);
                    }
                    else
                    {
                        auto label_w = textWidth(_canvas, label.c_str()) + 1;
                        auto label_h = fontHeight(_canvas) + 1;

                        _text_rotation.setColorDepth(16);
                        _text_rotation.createSprite(label_w, label_h);
                        _text_rotation.setSwapBytes(true);
                        // _text_rotation.setTextColor(foreground_color, background_color);
                        // _text_rotation.drawString(label.c_str(), 0, 0);

                        drawCenteredString(_text_rotation, 
                            0, 0, 
                            label.c_str(), _fontSize,
                            foreground_color, background_color);

                        _canvas.setPivot(text_x, y);
                        _text_rotation.pushRotated(&_canvas, 90, background_color);
                        _text_rotation.deleteSprite();
                    }
                }
            }

            push(left, top);
        }

        int get_indicator_length_horizontal() 
        {
            switch (interval_layout) {
                case Top:
                case Bottom:
                    return height - fontHeight(_canvas) - 12;
                case Both:
                    return (height - fontHeight(_canvas))/ 2 - 12;
                default:
                    break;
            }
            return 0;
        }

        int get_text_max_width(int text_index) 
        {
            auto result = -1;
            for(const int &i : _values) {
                auto text_width = textWidth(_canvas, std::to_string(_values[i]).c_str()) + 1;
                if (result < text_width) {
                    result = text_width;
                }
            }
            return result;
        }

        int get_text_center()
        {
            if (!show_intervals) {
                return height / 2;
            }

            auto length =  get_indicator_length_horizontal();
            auto padding = height - length;

            switch (interval_layout)
            {
                case Top:
                    return (length + padding / 2);
                case Bottom:
                    return (padding / 2);
                default:
                    break;
            }

            return height / 2;      
        }

        int get_indicator_interval() 
        {
            auto marks_count = _values.size();
            if (width > height) {
                return (width - start_padding - (marks_count - 1) * interval_width) / (marks_count - 1);
            }
            return (height - start_padding - (marks_count - 1) * interval_width) / (marks_count - 1);
        }

        void get_text_values(std::vector<const char*>& results) {
            for(const int &i : _values) {
                auto text = std::to_string(_values[i]);
                results.push_back(text.c_str());
            }
        }

        // int get_text_max_width(std::vector<String>& results) {
        //     auto result = -1;
        //     for(const int &i : _values) {
        //         auto text = String(_values[i]);
        //         auto text_width = canvas.textWidth(text) + 1;
        //         if (result < text_width) {
        //             result = text_width;
        //         }
        //     }
        //     return result;
        // }
};

// int gui_scale_get_indicator_length_vertical(const TFT_eScale& scale, int text_index) {
    
//     switch (scale.interval_layout) {
//         case 1:
//         case 2:
//             return scale.height - scale.canvas->fontHeight() - 12;
//         case 3:
//             return (scale.height - scale.canvas->fontHeight())/ 2 - 12;
//         return 0;
//     }
// }
