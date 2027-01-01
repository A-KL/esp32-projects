#pragma once

#if defined(ARDUINO_ARCH_ESP32)
	#include <esp32-hal-log.h>
#else
	#define log_e(format, ...)     printf(format, ##__VA_ARGS__)
	#define log_w(format, ...)     printf(format, ##__VA_ARGS__)
	#define log_i(format, ...)     printf(format, ##__VA_ARGS__)
	#define log_d(format, ...)     printf(format, ##__VA_ARGS__)
#endif

#include "TFT_eColors.h"
#include "TFT_eWidget.h"
#include "TFT_eText.h"
#include "TFT_eCassette.h"
#include "TFT_eColorBrush.h"
#include "TFT_eLabel.h"
#include "TFT_eLed.h"
#include "TFT_ePanel.h"
#include "TFT_eProgressBar.h"
#include "TFT_eScale.h"
#include "TFT_eSpectrum.h"