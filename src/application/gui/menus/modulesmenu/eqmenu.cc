#include "eqmenu.h"

#include "filter.h"
#include "preset.h"
#include "modules.h"

#include "display_task.h"
#include "sharc_task.h"

#include "eqbandmenu.h"
#include "eqbinding.h"

const uint8_t filterNamesStrings[][9] = {"HPF", "LPF", "Presence", "Position"};
const uint8_t eq_pre_post[][5] = {"Post", "Pre "};


EqMenu::EqMenu(AbstractMenu *parent, uint8_t slot) : eqSlot(slot)
{
	m_menuType = MENU_EQ;
	topLevelMenu = parent;
}

void EqMenu::show(TShowMode showMode)
{
	currentMenu = this;

	encoderKnobSelected = false;

	printPage();
}

void EqMenu::task()
{
	if(!encoderKnobSelected)
	{
		if(bandNum<5)
			DisplayTask->EqInd(27+bandNum*14, 0, EqBinding::get(eqSlot,bandNum), blinkFlag);
		else
			DisplayTask->StringOut(6, bandNum-5, Font::fntSystem,
					(Font::TFontState)(Font::fnsHighlight * blinkFlag), &filterNamesStrings[bandNum-5][0]);
	}
}

void EqMenu::encoderPressed()
{
	if(encoderKnobSelected==0)
	{
		encoderKnobSelected = 1;
		if(bandNum<5)
			DisplayTask->EqInd(27+bandNum*14, 0, EqBinding::get(eqSlot,bandNum), 1);
		else
			DisplayTask->StringOut(6, bandNum-5, Font::fntSystem, Font::fnsHighlight, &filterNamesStrings[bandNum-5][0]);
	}
	else
	{
		encoderKnobSelected = 0;
	}

	restartBlinking(0);
}

void EqMenu::change(bool up)
{
    if (!encoderKnobSelected) {
        const unsigned last = EqBinding::showPrePost(eqSlot) ? 8u : 6u;
        const bool oldFilters = bandNum >= 5;
        if (up && bandNum < last) ++bandNum;
        if (!up && bandNum > 0) --bandNum;
        restartBlinking(0);
        if (oldFilters != (bandNum >= 5)) printPage();
        else refresh();
        return;
    }

    const unsigned local = bandNum < 7 ? bandNum : bandNum == 7 ? 17u : 18u;
    int value = EqBinding::get(eqSlot,local);
    const int maximum = bandNum < 5 ? 30 : bandNum == 8 ? 1 : 127;
    const bool increment = bandNum == 6 ? !up : up;
    if (increment && value < maximum)
        value = bandNum < 5 || bandNum == 8 ? value + 1 : BaseParam::encSpeedInc(value,maximum);
    else if (!increment && value > 0)
        value = bandNum < 5 || bandNum == 8 ? value - 1 : BaseParam::encSpeedDec(value,0);
    else return;
    if (value > maximum) value = maximum;
    if (value < 0) value = 0;
    EqBinding::set(eqSlot,local,uint8_t(value));
    refresh();
}

void EqMenu::encoderClockwise() { change(true); }
void EqMenu::encoderCounterClockwise() { change(false); }

void EqMenu::keyDown()
{
	if((!encoderKnobSelected)&&(bandNum<5))
	{
		showChild(new EqBandMenu(this, bandNum, eqSlot));
	}

	restartBlinking(0);
}

void EqMenu::key3()
{

}

void EqMenu::refresh()
{
	bool blink = encoderKnobSelected ? true : blinkFlag;

	if(bandNum > 4)
	{
		for(uint8_t i = 0; i<(EqBinding::showPrePost(eqSlot) ? 4 : 2); i++)
		{
			DisplayTask->StringOut(6, i, Font::fntSystem,
					(Font::TFontState)(Font::fnsHighlight * blink * (i == bandNum - 5)), &filterNamesStrings[i][0]);
		}

		DisplayTask->EqFilter(EqBinding::get(eqSlot,5)*(980.0/127.0)+20.0, 0);
		DisplayTask->ParamIndNum(33, 0, EqBinding::get(eqSlot,5));

		DisplayTask->EqFilter(powf(127-EqBinding::get(eqSlot,6), 2.0)*(19000.0/powf(127.0, 2.0))+1000.0, 1);
		DisplayTask->ParamIndNum(33, 1, EqBinding::get(eqSlot,6));

		if (EqBinding::showPrePost(eqSlot)) {
			DisplayTask->ParamInd(56, 2, EqBinding::get(eqSlot,17));
			DisplayTask->StringOut(65, 3, Font::fntSystem, Font::fnsNormal, &eq_pre_post[EqBinding::get(eqSlot,18)][0]);
		}
	}
	else
	{
		for(uint8_t i =0; i < 5; i++)
			DisplayTask->EqInd(27+i*14, 0, EqBinding::get(eqSlot,i), (i== bandNum) * blink);
	}
}

void EqMenu::printPage()
{
	bool blink = encoderKnobSelected ? true : blinkFlag;

	if(bandNum > 4)
	{
		DisplayTask->Clear();
		for(uint8_t i = 0; i<(EqBinding::showPrePost(eqSlot) ? 4 : 2); i++)
		{
			if(i < 2) DisplayTask->StringOut(93, i, Font::fntSystem, Font::fnsNormal, (uint8_t*)"Hz");
			DisplayTask->StringOut(6, i, Font::fntSystem,
					(Font::TFontState)(Font::fnsHighlight * blink * (i == bandNum - 5)), &filterNamesStrings[i][0]);
		}

		DisplayTask->EqFilter(EqBinding::get(eqSlot,5)*(980.0/127.0)+20.0, 0);
		DisplayTask->StringOut(28, 0, Font::fntSystem, Font::fnsNormal, (uint8_t*)"(");
		DisplayTask->StringOut(50, 0, Font::fntSystem, Font::fnsNormal, (uint8_t*)")");
		DisplayTask->ParamIndNum(33, 0, EqBinding::get(eqSlot,5));

		DisplayTask->EqFilter(powf(127-EqBinding::get(eqSlot,6), 2.0)*(19000.0/powf(127.0, 2.0))+1000.0, 1);
		DisplayTask->StringOut(28, 1, Font::fntSystem, Font::fnsNormal, (uint8_t*)"(");
		DisplayTask->StringOut(50, 1, Font::fntSystem, Font::fnsNormal, (uint8_t*)")");
		DisplayTask->ParamIndNum(33, 1, EqBinding::get(eqSlot,6));

		if (EqBinding::showPrePost(eqSlot)) {
			DisplayTask->ParamInd(56, 2, EqBinding::get(eqSlot,17));
			DisplayTask->StringOut(65, 3, Font::fntSystem, Font::fnsNormal, &eq_pre_post[EqBinding::get(eqSlot,18)][0]);
		}

		DisplayTask->IconAndArrows(ICON_EQ, STRELKA_UP);
	}
	else
	{
		DisplayTask->Clear();
		DisplayTask->EqInit();
		DisplayTask->EqInd(27+bandNum*14, 0, EqBinding::get(eqSlot,bandNum), blink);
	}
}
