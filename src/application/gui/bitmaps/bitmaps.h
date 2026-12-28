#ifndef ALLFONTS_H_
#define ALLFONTS_H_

#include <param_bitmap.h>
#include "appdefs.h"

#include "lcd.h"

#include "SystemFont5x7.h"
#include "12x13.h"
#include "33x30.h"

#include "amt.h"
#include "eq_bitmap.h"
#include "icons_bitmap.h"
#include "tuner_bitmap.h"

#define disp_orient 0

typedef enum
{
	VOL_INDICATOR_OFF = 0,
	VOL_INDICATOR_IN,
	VOL_INDICATOR_OUT,
	VOL_INDICATOR_VOLUME,
	VOL_INDICATOR_STEREO_IN,
	LED_INDICATOR
}TIndicatorType;

void display_start(uint8_t num);
void progress_bar(uint8_t col, uint8_t pag, uint32_t val);
void clear_string(uint8_t col, uint8_t pag, uint8_t font, uint8_t count);
void preset_ind(uint32_t val, bool filled = true);
void checkbox(uint8_t x, uint8_t y, uint8_t val);
enum { EFFECT_ICON_STD_WIDTH = 15, EFFECT_ICON_BIG_WIDTH = 21, EFFECT_ICON_GAP = 3 };
// Existing entry point selects the size from the NUL-terminated label (2 or 3 chars).
void effect_icon(uint8_t col, uint8_t pag, uint8_t *adr, uint8_t curs);
void effect_icon_std(uint8_t col, uint8_t pag, uint8_t *adr, uint8_t curs);
void effect_icon_big(uint8_t col, uint8_t pag, uint8_t *adr, uint8_t curs);
void mode_ind(uint8_t val);
void tap_ind(uint8_t cur);
void fsw_ind(uint8_t num, uint8_t pressState, uint8_t holdState);
void arrow_print(uint8_t col, uint8_t pag, uint8_t dir);
void delay_time_ind(uint8_t col, uint8_t pag, uint32_t d);
void vol_indicator(uint8_t xPos, uint8_t indLength, uint32_t indLValue, uint32_t indRValue,
					TIndicatorType volIndicatorType, uint8_t* volIndPar_ptr);

#endif
