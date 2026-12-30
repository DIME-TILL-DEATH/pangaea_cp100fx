#ifndef SRC_APPLICATION_GUI_MENUS_MODULESMENU_EQGRAPHMENU_H_
#define SRC_APPLICATION_GUI_MENUS_MODULESMENU_EQGRAPHMENU_H_

#include "abstractmenu.h"

class EqGraphMenu: public AbstractMenu
{
public:
	EqGraphMenu(AbstractMenu* parent, uint8_t slot = 0xff);

	void show(TShowMode showMode = FirstShow) override;
	void task() override;

	void encoderPressed() override;
	void encoderClockwise() override;
	void encoderCounterClockwise() override;

//	void keyUp() override;
	void keyDown() override;

	void key3() override;

	void refresh() override;
private:
	uint8_t paramNum{0};
	uint8_t bandNum{0};
	bool encoderKnobSelected{false};

	bool updateResponse{false};
	void printPage();

	uint8_t eqSlot;
	int8_t frequency() const;
	void change(bool up);
	int8_t minParamVal[8];
	int8_t maxParamVal[8];

	static constexpr uint8_t paramNames[][3] = {"P:", "F:", "G:", "Q:"};
	static constexpr uint8_t bandNames[][6] = {" B1  ", " B2  ", " B3  ", " B4  ", " B5  ", " HP  ", " LP  ", " POS."};
};

#endif /* SRC_APPLICATION_GUI_MENUS_MODULESMENU_EQGRAPHMENU_H_ */
