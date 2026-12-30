#include "eqgraphmenu.h"

#include "filter.h"
#include "preset.h"

#include "modules.h"

#include "display_task.h"
#include "eqbinding.h"

const uint8_t EqGraphMenu::paramNames[][3];
const uint8_t EqGraphMenu::bandNames[][6];

EqGraphMenu::EqGraphMenu(AbstractMenu *parent, uint8_t slot) : eqSlot(slot)
{
    m_menuType = MENU_EQ_GRAPH;
    topLevelMenu = parent;
    for (uint8_t i=0;i<5;++i) {
        minParamVal[i] = -100;
        maxParamVal[i] = 100;
    }
    minParamVal[5] = minParamVal[6] = 0;
    maxParamVal[5] = maxParamVal[6] = 127;
    minParamVal[7] = 0;
    maxParamVal[7] = 1;
}

int8_t EqGraphMenu::frequency() const
{
    const unsigned local = bandNum < 5 ? 7u+bandNum : bandNum == 7 ? 18u : bandNum;
    return int8_t(EqBinding::get(eqSlot,local));
}

void EqGraphMenu::show(TShowMode showMode)
{
	currentMenu = this;
	encoderKnobSelected = false;

	DisplayTask->Clear();

	Filter::calcEqPoints();
	printPage();
}

void EqGraphMenu::task()
{
	if(!encoderKnobSelected)
	{
		DisplayTask->StringOut(0, paramNum, Font::fntSystem, FONT_BLINKING, (uint8_t*)&paramNames[paramNum]);
	}

	if(updateResponse)
	{
		if(TIM_GetCounter(TIM6) != 0) return;

		for(uint8_t i = 0; i<4; i++)
		{
			DisplayTask->ClearString(9*6, i, Font::fntSystem, 13);
		}
		Filter::calcEqResponse(eqSlot);
		DisplayTask->EqResponse();

		updateResponse = false;
	}
}

void EqGraphMenu::encoderPressed()
{
	if(encoderKnobSelected==0)
	{
		encoderKnobSelected = 1;
		DisplayTask->StringOut(0, paramNum, Font::fntSystem, Font::fnsHighlight, (uint8_t*)&paramNames[paramNum]);
	}
	else
	{
		encoderKnobSelected = 0;
	}

//	restartBlinking(1);
}

void EqGraphMenu::change(bool up)
{
    if (!encoderKnobSelected) {
        const unsigned last = bandNum < 5 ? 3u : 1u;
        if (up && paramNum < last) ++paramNum;
        if (!up && paramNum) --paramNum;
        restartBlinking(0);
        printPage();
        return;
    }
    if (paramNum == 0) {
        const unsigned last = EqBinding::showPrePost(eqSlot) ? 7u : 6u;
        if (up && bandNum < last) ++bandNum;
        if (!up && bandNum) --bandNum;
    } else {
        unsigned local;
        int value, low, high;
        bool increment = up;
        if (paramNum == 1) {
            local = bandNum < 5 ? 7u+bandNum : bandNum == 7 ? 18u : bandNum;
            value = frequency();
            low = minParamVal[bandNum];
            high = maxParamVal[bandNum];
            if (bandNum == 6) increment = !up;
        } else if (paramNum == 2 && bandNum < 5) {
            local = bandNum; value = EqBinding::get(eqSlot,local); low = 0; high = 30;
        } else if (paramNum == 3 && bandNum < 5) {
            local = 12u+bandNum; value = int8_t(EqBinding::get(eqSlot,local)); low = -60; high = 120;
        } else return;
        if (increment && value < high)
            value = paramNum == 2 ? value+1 : BaseParam::encSpeedInc(value,high);
        else if (!increment && value > low)
            value = paramNum == 2 ? value-1 : BaseParam::encSpeedDec(value,low);
        if (value > high) value = high;
        if (value < low) value = low;
        EqBinding::set(eqSlot,local,uint8_t(value));
    }
    printPage();
}

void EqGraphMenu::encoderClockwise() { change(true); }
void EqGraphMenu::encoderCounterClockwise() { change(false); }

void EqGraphMenu::keyDown()
{

}

void EqGraphMenu::key3()
{
    if (bandNum < 5) {
        EqBinding::set(eqSlot,bandNum,15);
        EqBinding::set(eqSlot,7u+bandNum,0);
        EqBinding::set(eqSlot,12u+bandNum,0);
    } else if (bandNum < 7) EqBinding::set(eqSlot,bandNum,0);
    printPage();
}

void EqGraphMenu::printPage()
{
	uint8_t paramXPos = 6*2;

	DisplayTask->ClearString(0, 0, Font::fntSystem, 5);
	DisplayTask->ClearString(0, 1, Font::fntSystem, 9);
	DisplayTask->ClearString(0, 2, Font::fntSystem, 8);
	DisplayTask->ClearString(0, 3, Font::fntSystem, 8);

	DisplayTask->StringOut(0, 0, Font::fntSystem, (Font::TFontState)((paramNum==0) * Font::fnsHighlight), (uint8_t*)&paramNames[0]);
	DisplayTask->StringOut(paramXPos, 0, Font::fntSystem, Font::fnsNormal, (uint8_t*)&bandNames[bandNum]);

	if(bandNum == 7)
	{
		DisplayTask->StringOut(0, 1, Font::fntSystem, (Font::TFontState)((paramNum==1) * Font::fnsHighlight), (uint8_t*)&"P:");

		if(frequency()) DisplayTask->StringOut(paramXPos, 1, Font::fntSystem, Font::fnsNormal, (uint8_t*)&" PRE");
		else DisplayTask->StringOut(paramXPos, 1, Font::fntSystem, Font::fnsNormal, (uint8_t*)&" POST");

	}
	else
	{
		DisplayTask->StringOut(0, 1, Font::fntSystem, (Font::TFontState)((paramNum==1) * Font::fnsHighlight), (uint8_t*)&paramNames[1]);
		DisplayTask->EqFreq(paramXPos, 1, frequency(), bandNum);
	}

	if(bandNum<5)
	{
		DisplayTask->StringOut(0, 2, Font::fntSystem, (Font::TFontState)((paramNum==2) * Font::fnsHighlight), (uint8_t*)&paramNames[2]);
		char numBuf[15];
		ksprintf(numBuf, "%ddB", EqBinding::get(eqSlot,bandNum)-15);
		DisplayTask->StringOut(paramXPos, 2, Font::fntSystem, Font::fnsNormal, (uint8_t*)numBuf);

		DisplayTask->StringOut(0, 3, Font::fntSystem, (Font::TFontState)((paramNum==3) * Font::fnsHighlight), (uint8_t*)&paramNames[3]);
		DisplayTask->EqQ(paramXPos, 3, (int8_t)EqBinding::get(eqSlot,12u+bandNum), bandNum);
	}
	updateResponse = true;
}

void EqGraphMenu::refresh()
{
	printPage();
}
