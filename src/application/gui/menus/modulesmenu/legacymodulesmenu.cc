#include "legacymodulesmenu.h"

#include "fs_browser.h"
#include "preset.h"
#include "eeprom.h"

#include "controllers_task.h"
#include "display_task.h"
#include "filesystem_task.h"
#include "io_task.h"
#include "sdtest_task.h"
#include "ui_task.h"
#include "sharc_task.h"

#include "preset_accessors.h"

#include "stringlistparam.h"
#include "stringoutparam.h"

#include "paramlistmenu.h"
#include "controllersmenu.h"
#include "cabbrowsermenu.h"

uint8_t LegacyModulesMenu::m_numMenu = 0;

LegacyModulesMenu::LegacyModulesMenu(AbstractMenu* parent)
{
	topLevelMenu = parent;
	m_menuType = MENU_MODULES;

	modules[0] = RF;
	modules[1] = GT;
	modules[2] = CM;
	modules[3] = PR;
	modules[4] = PA;
	modules[5] = IR;
	modules[6] = EQ;
	modules[7] = PH;
	modules[8] = FL;
	modules[9] = CH;
	modules[10] = DL;
	modules[11] = ER;
	modules[12] = RV;
	modules[13] = TR;
}

void LegacyModulesMenu::show(TShowMode showMode)
{
	for(uint8_t i=0; i<modulesCount; i++)
	{
		modulesPrevState[i] = TModule("" , &prevEnabledState[i], nullptr);
	}

	currentMenu = this;

	if(showMode == TShowMode::FirstShow) presetEdited = false;

	DisplayTask->SetIndicator(TIndicatorType::VOL_INDICATOR_OFF, DSP_INDICATOR_OUT);
	DisplayTask->Clear();
	refresh();

	restartBlinking(0);
}

void LegacyModulesMenu::refresh()
{
	arrangeModules();

	for(uint8_t i=0; i<modulesCount; i++)
	{
		if(modulesPrevState[i] != modules[i])
		{
			iconRefresh(i);
			modulesPrevState[i] = modules[i];
			prevEnabledState[i] = *(modules[i].enablePtr);
			modulesPrevState[i].enablePtr = &prevEnabledState[i];
		}
	}
}

void LegacyModulesMenu::task()
{
	uint8_t xCoord, yCoord;

	if(m_numMenu < 7)
	{
		xCoord = 2 + 18*m_numMenu;
		yCoord = 0;
	}
	else
	{
		xCoord = 2 + 18*(m_numMenu - 7);
		yCoord = 2;
	}

	if(blinkFlag == 0) DisplayTask->EffectIcon(xCoord, yCoord, (uint8_t*)modules[m_numMenu].name, *modules[m_numMenu].enablePtr);
	else DisplayTask->EffectIcon(xCoord, yCoord, (uint8_t*)modules[m_numMenu].name, 2);
}

void LegacyModulesMenu::encoderPressed()
{
	presetEdited = true;



	*(modulesPrevState[m_numMenu].enablePtr) = *(modules[m_numMenu].enablePtr);

	if(modules[m_numMenu].enableFunction) modules[m_numMenu].enableFunction(this);
	else modules[m_numMenu].setterFunction(!(bool)*modules[m_numMenu].enablePtr);

	restartBlinking(1);
}

void LegacyModulesMenu::encoderClockwise()
{
	iconRefresh(m_numMenu);

	if(m_numMenu < 13) m_numMenu++;
	else m_numMenu = 0;

	restartBlinking(0);
}

void LegacyModulesMenu::encoderCounterClockwise()
{
	iconRefresh(m_numMenu);

	if(m_numMenu > 0) m_numMenu--;
	else m_numMenu = 13;

	restartBlinking(0);
}

void LegacyModulesMenu::keyUp()
{
	if(presetEdited == 1)
	{
		shownChildMenu = new Dialog(this, Dialog::SaveChanges);
		shownChildMenu->show();
	}
	else
	{
		topLevelMenu->returnFromChildMenu();
	}
	restartBlinking(0);
}

void LegacyModulesMenu::keyDown()
{
	if(*modules[m_numMenu].enablePtr)
	{
		presetEdited = true;
		shownChildMenu = modules[m_numMenu].createMenu(this);
		shownChildMenu->show();
	}

	restartBlinking(0);
}

void LegacyModulesMenu::key1()
{
	currentMenu = this;

	if(shownChildMenu) delete shownChildMenu;

	shownChildMenu = new Dialog(this, Dialog::ErasePreset);
	shownChildMenu->show();

	restartBlinking(0);
}

void LegacyModulesMenu::key2()
{
	currentMenu = this;

	if(shownChildMenu) delete shownChildMenu;

#ifdef __MONO_MOD__
	const uint8_t paramCount = 3;
	BaseParam* params[paramCount];

	params[0] = new StringOutParam("Preset level");
	params[0]->setDisplayPosition(ParamListMenu::leftPad + 4*6);
	params[1] = new StringListParam(&PresetDesc.control, {"On ", "Off"}, 3);
	params[2] = new BaseParam(BaseParam::GUI_PARAMETER_LEVEL, &PresetDesc.level);


	ParamListMenu* menu = new ParamListMenu(this, MENU_PRESET_VOLUME);
	if(menu)
	{
		menu->setParams(params, paramCount);
		menu->setIcon(false, ICON_NONE);
		menu->setIndicator(TIndicatorType::VOL_INDICATOR_OUT, DSP_INDICATOR_OUT);
	}
#endif

#ifdef __STEREO_MOD__
	const uint8_t paramCount = 6;
	BaseParam* params[paramCount];

	params[0] = new StringListParam(&PresetDesc.inlOn, {"On ", "Off"}, 3);
	params[1] = new BaseParam(BaseParam::GUI_PARAMETER_PAN,  &PresetDesc.inlPan);
	params[2] = new StringListParam(&PresetDesc.inrOn, {"On ", "Off"}, 3);
	params[3] = new BaseParam(BaseParam::GUI_PARAMETER_PAN,  &PresetDesc.inrPan);
	params[3]->setInverse(true);
	params[4] = new StringListParam(&PresetDesc.control, {"On ", "Off"}, 3);
	params[5] = new BaseParam(BaseParam::GUI_PARAMETER_LEVEL, &PresetDesc.level);


	ParamListMenu* menu = new ParamListMenu(this, MENU_STEREO_PRESET_VOLUME);
	if(menu)
	{
		menu->setParams(params, paramCount);
	}
#endif

	presetEdited = true;
	shownChildMenu = menu;
	shownChildMenu->show();

	restartBlinking(0);
}

void LegacyModulesMenu::key3()
{
	if(shownChildMenu) delete shownChildMenu;

	presetEdited = true;
	shownChildMenu = new ControllersMenu(this);
	shownChildMenu->show();
}

void LegacyModulesMenu::key4()
{
	currentMenu = this;

	if(shownChildMenu) delete shownChildMenu;

	presetEdited = true;
	shownChildMenu = new NameEditMenu(this);
	shownChildMenu->show();
}

void LegacyModulesMenu::key5()
{
	currentMenu = this;

	if(shownChildMenu) delete shownChildMenu;

	shownChildMenu = new PresetActionsMenu(this, PresetActionsMenu::Copy);
	shownChildMenu->show();
}

void LegacyModulesMenu::iconRefresh(uint8_t num)
{
	DisplayTask->EffectIcon(2 + (num%7) * 18, (num/7) * 2,(uint8_t*)modules[num].name, *modules[num].enablePtr);
}

void LegacyModulesMenu::arrangeModules()
{
	uint8_t i = 0;

	modules[i++] = RF;
	modules[i++] = GT;
	modules[i++] = CM;
	modules[i++] = PR;
	modules[i++] = PA;

	if(currentPreset.paramData.eq_pre_post) modules[i++] = EQ;
	if(currentPreset.paramData.phaser_pre_post) modules[i++] = PH;
	if(currentPreset.paramData.flanger_pre_post) modules[i++] = FL;

	modules[i++] = IR;

	if(!currentPreset.paramData.eq_pre_post) modules[i++] = EQ;
	if(!currentPreset.paramData.phaser_pre_post) modules[i++] = PH;
	if(!currentPreset.paramData.flanger_pre_post) modules[i++] = FL;

	modules[i++] = CH;
	modules[i++] = DL;
	modules[i++] = ER;
	modules[i++] = RV;
	modules[i++] = TR;
}

void LegacyModulesMenu::enableCab(AbstractMenu* parent)
{
	if(currentPreset.cab1NameSize == 0)
	{
		if(TSDTestTask::sdInitState == 1)
		{
		  if(TFsBrowser::impulseDirExist)
		  {
#ifdef __MONO_MOD__
			  parent->showChild(new CabBrowserMenu(parent, 0));
#endif

#ifdef __STEREO_MOD__
			  parent->showChild(new CabBrowserMenu(parent, 2));	// Load to both cabs
#endif
		  }
		  else
		  {
			  DisplayTask->Clear();
			  DisplayTask->StringOut(0, 1, Font::fntSystem, Font::fnsNormal, "There is no directory");
			  DisplayTask->StringOut(42, 3, Font::fntSystem, Font::fnsNormal, "IMPULSE");
			  UITask->Delay(1000);

			  parent->show();
		  }
		}
		else
		{
			DisplayTask->Clear();
			if(!TSDTestTask::sdInitState) DisplayTask->StringOut(6, 1, Font::fntSystem, Font::fnsNormal, "MicroSD is not ready");
			else DisplayTask->StringOut(0, 1, Font::fntSystem, Font::fnsNormal, "MicroSD is loading..");
			UITask->Delay(1000);

			parent->show();
		}
	}
	else
	{
		ir_on_setter(!(bool)currentPreset.paramData.switches.cab);
	}
}
