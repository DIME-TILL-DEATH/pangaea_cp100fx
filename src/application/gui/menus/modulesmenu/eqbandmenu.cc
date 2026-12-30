#include "eqbandmenu.h"

#include "preset.h"
#include "modules.h"

#include "display_task.h"
#include "eqbinding.h"

const uint8_t EqBandMenu::paramNameStrings[][2];
const uint8_t EqBandMenu::eqFreqStrings[][10];

EqBandMenu::EqBandMenu(AbstractMenu *parent, uint8_t bandNum, uint8_t slot) : eqSlot(slot)
{
	m_menuType = MENU_EQ;
	topLevelMenu = parent;

	m_bandNum = bandNum;
}

void EqBandMenu::show(TShowMode showMode)
{
	currentMenu = this;

	DisplayTask->Clear();

	refresh();

	DisplayTask->StringOut(0, 2, Font::fntSystem, Font::fnsNormal, (uint8_t*)"Press EQ for Default");
	DisplayTask->StringOut(0, 3, Font::fntSystem, Font::fnsNormal, &eqFreqStrings[m_bandNum][0]);
	DisplayTask->StringOut(78, 3, Font::fntSystem, Font::fnsNormal, (uint8_t*)"Q 0.70");
}

void EqBandMenu::task()
{
	if(!encoderKnobSelected)
		DisplayTask->StringOut(6, m_paramNum, Font::fntSystem, FONT_BLINKING, &paramNameStrings[m_paramNum][0]);
}

void EqBandMenu::encoderPressed()
{
	if(encoderKnobSelected==0)
	{
		encoderKnobSelected = 1;
		DisplayTask->StringOut(6, m_paramNum, Font::fntSystem, Font::fnsHighlight, &paramNameStrings[m_paramNum][0]);
	}
	else
	{
		encoderKnobSelected = 0;
	}

	restartBlinking(0);
}

void EqBandMenu::change(bool up)
{
    if (!encoderKnobSelected) {
        m_paramNum = up ? 1 : 0;
        restartBlinking(0);
        refresh();
        return;
    }

    const unsigned local = (m_paramNum ? 12u : 7u) + m_bandNum;
    const int minimum = m_paramNum ? -60 : -100;
    const int maximum = m_paramNum ? 120 : 100;
    int value = int8_t(EqBinding::get(eqSlot,local));
    if (up && value < maximum) value = BaseParam::encSpeedInc(value,maximum);
    else if (!up && value > minimum) value = BaseParam::encSpeedDec(value,minimum);
    else return;
    if (value > maximum) value = maximum;
    if (value < minimum) value = minimum;
    EqBinding::set(eqSlot,local,uint8_t(value));
    refresh();
}

void EqBandMenu::encoderClockwise() { change(true); }
void EqBandMenu::encoderCounterClockwise() { change(false); }

void EqBandMenu::keyDown()
{

}

void EqBandMenu::key3()
{
	EqBinding::set(eqSlot,7u+m_bandNum,0);
	EqBinding::set(eqSlot,12u+m_bandNum,0);

	int8_t a = int8_t(EqBinding::get(eqSlot,7u+m_bandNum));
	DisplayTask->EqFreq(40, 0, a, m_bandNum);
	a = int8_t(EqBinding::get(eqSlot,12u+m_bandNum));
	DisplayTask->EqQ(40, 1, a, m_bandNum);
}

void EqBandMenu::refresh()
{
	DisplayTask->StringOut(6, 0, Font::fntSystem,
			(Font::TFontState)(Font::fnsHighlight * (m_paramNum == 0) * blinkFlag), &paramNameStrings[0][0]);
	int8_t a = int8_t(EqBinding::get(eqSlot,7u+m_bandNum));
	DisplayTask->EqFreq(40, 0, a, m_bandNum);

	DisplayTask->StringOut(6, 1, Font::fntSystem,
			(Font::TFontState)(Font::fnsHighlight * (m_paramNum == 1) * blinkFlag), &paramNameStrings[1][0]);
	a = int8_t(EqBinding::get(eqSlot,12u+m_bandNum));
	DisplayTask->EqQ(40, 1, a, m_bandNum);
}
