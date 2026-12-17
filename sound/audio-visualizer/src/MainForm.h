#pragma once
#include "Color.h"
#include "UIRect.h"
#include "UIElement.h"
#include "UVProgress.h"
#include "UIContainer.h"
#include "UILabel.h"
#include "UISoundAnalyzer.h"

template <size_t TChannels>
class UISoundEqualizer : public UIContainer 
{
public:    
    UISoundEqualizer(const UIRect& rect) : UIContainer(rect),
        bands({ 30, 7, rect.w - 50, rect.h - 75})
    {
        for (auto& level_label : level_labels) {
            Add(level_label);
        }
        for (auto& freq_label : freq_labels) {
            Add(freq_label);
        }
        Add(bands);
    }

    UISoundAnalyzer<TChannels> bands;

private:
    UILabel level_labels[7] {
        {{ 17, 0,     10, 16 }, "0"},
        {{ 5, 20 * 1, 20, 16 }, "-10"},
        {{ 5, 20 * 2, 20, 16 }, "-20"},
        {{ 5, 20 * 3, 20, 16 }, "-30"},
        {{ 5, 20 * 4, 20, 16 }, "-40"},
        {{ 5, 20 * 5, 20, 16 }, "-50"},
        {{ 5, 20 * 6, 20, 16 }, "-60"}
    };

    UILabel freq_labels[15] {
        {{ 25,           20 * 7 + 3,  20, 16 }, "25",  Color::Gray, Color::Black },
        {{ 25 + 20 * 1,  20 * 6 + 10, 20, 16 }, "40",  Color::Gray, Color::Black },
        {{ 25 + 20 * 2,  20 * 7 + 3,  20, 16 }, "63",  Color::Gray, Color::Black },
        {{ 25 + 20 * 3,  20 * 6 + 10, 25, 16 }, "100", Color::Gray, Color::Black },
        {{ 25 + 20 * 4,  20 * 7 + 3,  25, 16 }, "157", Color::Gray, Color::Black },
        {{ 25 + 20 * 5,  20 * 6 + 10, 25, 16 }, "250", Color::Gray, Color::Black },
        {{ 25 + 20 * 6,  20 * 7 + 3,  25, 16 }, "400", Color::Gray, Color::Black },
        {{ 25 + 20 * 7,  20 * 6 + 10, 25, 16 }, "630", Color::Gray, Color::Black },
        {{ 25 + 20 * 8,  20 * 7 + 3,  25, 16 }, "1k",  Color::Gray, Color::Black },
        {{ 25 + 20 * 9,  20 * 6 + 10, 25, 16 }, "1k6", Color::Gray, Color::Black },
        {{ 25 + 20 * 10, 20 * 7 + 3,  25, 16 }, "2k5", Color::Gray, Color::Black },
        {{ 25 + 20 * 11, 20 * 6 + 10, 25, 16 }, "4k",  Color::Gray, Color::Black },
        {{ 25 + 20 * 12, 20 * 7 + 3,  25, 16 }, "6k3", Color::Gray, Color::Black },
        {{ 25 + 20 * 13, 20 * 6 + 10, 25, 16 }, "10k", Color::Gray, Color::Black },
        {{ 25 + 20 * 14, 20 * 7 + 3,  25, 16 }, "16k", Color::Gray, Color::Black }
    };
};

class MainForm : public UIContainer
{
public:
  MainForm(const UIRect& rect) : UIContainer(rect),

        volume({ 320 - 50, 0, 50, 20 }, "-20db"),
        track({ 0, 0, 320 - 50, 20 }, "[Title]"),

        equalizer({ 0, 20, 320, 240 - 23 - 20 }),

        // levelLeft({ 24, 181,           246, 15 }, 0, USHRT_MAX/4, USHRT_MAX/4 * 0.95, 0),
        // levelRight({ 24, 181 + 15 + 3, 246, 15 }, 0, USHRT_MAX/4, USHRT_MAX/4 * 0.95, 0),

        levelLeft({ 24, 181,           246, 15 }, 0, USHRT_MAX, USHRT_MAX * 0.95, 0),
        levelRight({ 24, 181 + 15 + 3, 246, 15 }, 0, USHRT_MAX, USHRT_MAX * 0.95, 0),

        header({ 0, 0, 320, 20 }),
        footer({ 0, 240-18, 320, 18 }),

        leftTextL({ 0, 181, 20, 15 }, "L"),
        rightTextL({ 0, 181 + 15 + 3, 20, 15 }, "R"),

        leftTextValue({ 24 + 246 + 10, 181, 25, 15 }, "1.0"),
        rightTextValue({ 24 + 246 + 10, 181 + 15 + 3, 25, 15 }, "1.0"),

        // quality({00, 0, 38, 18}, "000", Color::GoldenYellow, Color::GoldenYellow, Color::Black, 1),
        // encoder({37, 0, 38, 18}, "MP3", Color::Black, Color::GoldenYellow, Color::GoldenYellow, 0),

        messageBox({40, 40, 250, 90}, Color(39, 46, 26)),
        messageBoxTitle({10, 10, 230, 20}, "WARNING", Color(120, 130, 100) /* Gray */, {0,0,0,0}, Color(39, 46, 26)),
        messageBoxText({10, 30, 230, 20}, "The radio station is selected", Color(243, 243, 238) /* White */, Color::Black, Color(39, 46, 26), 0, 0, 10)
    { 
        header.Add(track);
        header.Add(volume);

        messageBox.SetBorderColor(Color(151, 171, 92));
        messageBox.SetBorderSize(1);
        messageBox.SetVisible(false);

        messageBox.Add(messageBoxTitle);
        messageBox.Add(messageBoxText);
        
        Add(header);
        Add(equalizer);

        Add(leftTextL);
        Add(rightTextL);

        Add(levelLeft);
        Add(levelRight);

        Add(leftTextValue);
        Add(rightTextValue);

        // footer.Add(encoder);
        // footer.Add(quality);
        for (auto& icon : icons) {
            footer.Add(icon);
        }
        
        Add(footer);

        Add(messageBox);
    }

    UILabel volume;
    UILabel track;

    UISoundEqualizer<30> equalizer;

    UVProgressOf<ushort> levelLeft;
    UVProgressOf<ushort> levelRight;

    void setIconText(const int index, const char* text) 
    {
        if (index < 0 || index >= icons_count){
            return;
        }
        icons[index].SetText(text);
    }

    void setIconOutput(const uint8_t port)
    {
        setIcon(2, port == 0);
        setIcon(3, port == 1);
    }

    void setIconInput(const uint8_t port)
    {
        setIcon(4, port == 0);
        setIcon(5, port == 1);
    }


    void setMutedIcon(bool state)
    {
        setIcon(6, state);
    }

    void showMessage(const char* message) 
    {
        equalizer.bands.SetEnabled(false);
        messageBox.SetVisible(true);
    }

    void hideMessage() 
    {    
        messageBox.SetVisible(false);
        equalizer.bands.SetEnabled(true);
    }

private:
    UIContainer header;
    UIContainer footer;

    UILabel leftTextL;
    UILabel rightTextL;

    UILabel leftTextValue;
    UILabel rightTextValue;

    UIContainer messageBox;
    UILabel messageBoxTitle;
    UILabel messageBoxText;

    UILabel icons[7] {
        {{ 38 * 0,          0, 38, 18 }, "000", Color::GoldenYellow, Color::GoldenYellow, Color::Black, 1},
        {{ 38 * 1 - 1,      0, 38, 18 }, "MP3", Color::Black, Color::GoldenYellow, Color::GoldenYellow, 0},

        {{ 38 * 2 + 2,      0, 38, 18 }, "AMP", Color::Gray, Color::Gray, Color::Black, 1},
        {{ 38 * 3 + 3,      0, 38, 18 }, "DAC", Color::Gray, Color::Gray, Color::Black, 1},

        {{ 38 * 4 + 6,      0, 38, 18 }, "RDS",  Color::Gray, Color::Gray, 1},
        {{ 38 * 5 + 7,      0, 38, 18 }, "USB",  Color::Gray, Color::Gray, 1},

        {{ 38 * 6 + 9,      0, 46, 18 }, "MUTE", Color::Gray, Color::Gray, 1}
    };

    const Color icons_state_on[7] {
        Color::Orange,
        Color::Green,

        Color::LightGray,
        Color::LightGray,

        Color::LightGray,
        Color::LightGray,

        Color::Red,
    };

    const Color icons_state_off[7] {
        Color::Gray,
        Color::Gray,
        Color::Gray,
        Color::Gray,
        Color::Gray,
        Color::Gray,
        Color::Gray
    };

    const int icons_count = sizeof(icons) / sizeof(icons[0]);

    void setIcon(int index, bool state) 
    {
        if (index < 0 || index >= icons_count) {
            return;
        }
        auto color = state ? icons_state_on[index] : icons_state_off[index];

        icons[index].SetForeColor(color);
        icons[index].SetBorderColor(color);
    }
};