#pragma once

#include <map>
#include <vector>

#include "TFT_eColorBrush.h"

class TFT_eProgressBar_ValueStyle {
    public:
        virtual void render(TFT_eSprite* sprite, int left, int top, int w, int h, int value_w) const = 0;
};

class TFT_eProgressBar_SimpleValueStyle : public TFT_eProgressBar_ValueStyle 
{
    public:
        TFT_eProgressBar_SimpleValueStyle(const TFT_eColorBrush* value_color) 
            : _value_color(value_color)
            { } 

        TFT_eProgressBar_SimpleValueStyle(const TFT_eColorBrush& color_brush) 
            : TFT_eProgressBar_SimpleValueStyle(&color_brush)
            { } 

        virtual void render(TFT_eSprite* sprite, int left, int top, int w, int h, int value_w) const 
        {
            if (w >= h) {
                _value_color->fillRect(sprite, left, top, value_w, h);
            } else {
                // vertical: value_w is the filled height, from the bottom up
                _value_color->fillRect(sprite, left, top + h - value_w, w, value_w);
            }
        };

    private:      
        const TFT_eColorBrush* _value_color;
};

class TFT_eProgressBar_SlimSegmentsValueStyle : public TFT_eProgressBar_ValueStyle 
{
    public:
        TFT_eProgressBar_SlimSegmentsValueStyle(
            const TFT_eColorBrush* segment_color,
            const TFT_eColorBrush* segment_bg_color,
            const int padding,
            const int segments_count)
            : _segment_color(segment_color), _segment_bg_color(segment_bg_color)
            { } 

        TFT_eProgressBar_SlimSegmentsValueStyle(
            const TFT_eColorBrush &segment_color,
            const TFT_eColorBrush &segment_bg_color,
            const int padding,
            const int segments_count)
            : TFT_eProgressBar_SlimSegmentsValueStyle(&segment_color, &segment_bg_color, padding, segments_count)
            { } 

        virtual void render(TFT_eSprite* sprite, int left, int top, int w, int h, int value_w) const 
        {
            if (w > h) {
                render_horizontal(sprite, left, top, w, h, value_w);
            } else {
                render_vertical(sprite, left, top, w, h, value_w);
            }
        };

    private:      
        const TFT_eColorBrush* _segment_color;
        const TFT_eColorBrush* _segment_bg_color;

        void render_horizontal(TFT_eSprite* sprite, int left, int top, int w, int h, int value_w) const 
        {
            
        }

        void render_vertical(TFT_eSprite* sprite, int left, int top, int w, int h, int value_h) const 
        {

        }
};

class TFT_eProgressBar_SegmentedValueStyle : public TFT_eProgressBar_ValueStyle 
{
    public:
        TFT_eProgressBar_SegmentedValueStyle(
            const TFT_eColorBrush* segment_color,
            const TFT_eColorBrush* segment_hi_color,
            const TFT_eColorBrush* segment_bg_color,
            const TFT_eColorBrush* segment_hi_bg_color, 
            const int padding,
            const int segments_count)
            :  TFT_eProgressBar_SegmentedValueStyle(
               { 
                    { 0, segment_color }, 
                    { (segments_count * 0.9), segment_hi_color }
                },
                { 
                    { 0, segment_bg_color }, 
                    { (segments_count * 0.9), segment_hi_bg_color }
                },
                padding,
                segments_count)
        { }

        TFT_eProgressBar_SegmentedValueStyle(
            const TFT_eColorBrush* foreground_color,
            const TFT_eColorBrush* background_color,
            const int padding, 
            const int segments_count)
            :  TFT_eProgressBar_SegmentedValueStyle(
                { {0, foreground_color} }, 
                { {0, background_color} }, 
                padding, 
                segments_count)
        { }

        TFT_eProgressBar_SegmentedValueStyle(
            const std::map<int, const TFT_eColorBrush*> &thresholds_foreground,
            const std::map<int, const TFT_eColorBrush*> &thresholds_background,
            const int padding, 
            const int segments_count)
                :  _segment_padding(padding),
                   _segments_count(segments_count),
                   _thresholds(thresholds_foreground), 
                   _bg_thresholds(thresholds_background)                   
        { } 

        virtual void render(TFT_eSprite* sprite, int left, int top, int w, int h, int value_w) const 
        {
            if (w > h) {
                render_horizontal(sprite, left, top, w, h, value_w);
            } else {
                render_vertical(sprite, left, top, w, h, value_w);
            }
        }

    private:
        const int _segment_padding;
        const int _segments_count;

        std::map<int, const TFT_eColorBrush*> _thresholds;
        std::map<int, const TFT_eColorBrush*> _bg_thresholds;

        void render_horizontal(TFT_eSprite* sprite, int left, int top, int w, int h, int value_w) const 
        {
            auto segment_w = (w - _segment_padding * (_segments_count - 1)) / _segments_count;
            auto value_segments_count = value_w / (segment_w + _segment_padding);

            auto value_color = _thresholds.begin()->second;
            auto background_color = _bg_thresholds.begin()->second;

            auto segment_left = left;
            auto segment_full_w = (segment_w + _segment_padding);

            for (auto i=0; i < value_segments_count; i++) 
            {
                value_color->fillRect(sprite, segment_left, top, segment_w, h);
                segment_left += segment_full_w;

                auto results = _thresholds.find(i);
                if (results != _thresholds.end()) {
                    value_color = results->second;
                }
            }

            for (auto i = value_segments_count; i <= _segments_count; i++)
            {
                background_color->fillRect(sprite, segment_left, top, segment_w, h);
                segment_left += segment_full_w;

                auto results = _bg_thresholds.find(i);
                if (results != _bg_thresholds.end()) {
                    background_color = results->second;
                }
            }
        };

        void render_vertical(TFT_eSprite* sprite, int left, int top, int w, int h, int value_h) const
        {
            if (_segments_count <= 0 || h <= 0) return;

            // Segments fill from the bottom up. The pitch is kept in 1/256 px so the
            // rest of the height is spread over the segments and the bar fills all of h.
            const int pitch256 = ((h + _segment_padding) << 8) / _segments_count;
            const int value_segments_count = value_h * _segments_count / h;
            const int bottom = top + h;

            for (auto i = 0; i < _segments_count; i++)
            {
                auto segment_bottom = bottom - ((i * pitch256) >> 8);
                auto segment_top = bottom - (((i + 1) * pitch256) >> 8) + _segment_padding;
                if (segment_top < top) segment_top = top;
                if (segment_bottom <= segment_top) continue;

                auto brush = i < value_segments_count
                    ? brush_for(_thresholds, i)
                    : brush_for(_bg_thresholds, i);
                brush->fillRect(sprite, left, segment_top, w, segment_bottom - segment_top);
            }
        };

        /// Colour of segment i: the entry with the highest index below i
        /// (the same rule as the horizontal rendering), or the first entry
        static const TFT_eColorBrush* brush_for(const std::map<int, const TFT_eColorBrush*>& thresholds, int i)
        {
            auto it = thresholds.upper_bound(i - 1);
            if (it == thresholds.begin()) return it->second;
            return (--it)->second;
        }
};
