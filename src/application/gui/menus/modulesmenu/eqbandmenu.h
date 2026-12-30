#ifndef EQBANDMENU_H_
#define EQBANDMENU_H_

#include "../abstractmenu.h"

class EqBandMenu: public AbstractMenu
{
public:
	EqBandMenu(AbstractMenu* parent, uint8_t bandNum, uint8_t slot = 0xff);

	void show(TShowMode showMode = FirstShow) override;
	void task() override;

	void encoderPressed() override;
	void encoderClockwise() override;
	void encoderCounterClockwise() override;

	void keyDown() override;

	void key3() override;

	void refresh() override;

private:
	uint8_t m_bandNum;
	uint8_t eqSlot;
	void change(bool up);
	uint8_t m_paramNum{0};

	bool encoderKnobSelected{false};

	static constexpr uint8_t paramNameStrings[][2] = {"F", "Q"};
	static constexpr uint8_t eqFreqStrings[][10] = {"F 120Hz ", "F 360Hz ", "F 800Hz ", "F 2000Hz", "F 6000Hz"};
};

#endif /* EQBANDMENU_H_ */
