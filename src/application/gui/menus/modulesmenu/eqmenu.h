#ifndef EQMENU_H_
#define EQMENU_H_

#include "abstractmenu.h"

class EqMenu : public AbstractMenu
{
public:
	EqMenu(AbstractMenu* parent, uint8_t slot = 0xff);

	void show(TShowMode showMode = FirstShow) override;
	void task() override;

	void encoderPressed() override;
	void encoderClockwise() override;
	void encoderCounterClockwise() override;

//	void keyUp() override;
	void keyDown() override;

	void key3() override;

	void refresh();
private:
	uint8_t bandNum{0};
	uint8_t eqSlot;
	void change(bool up);
	bool encoderKnobSelected{false};

	void printPage();
//	void calcEqResponse();
};


#endif /* EQMENU_H_ */
