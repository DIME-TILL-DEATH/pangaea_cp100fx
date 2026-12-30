#pragma once
#ifdef __MONO_MOD__
#include "paramlistmenu.h"
#include <stdint.h>
#include "../../../preset_configuration.h"

// View only. The runtime adapter owns values, validation, notifications and
// delivery. No legacy preset pointers, SPI, or private effect state here.
class A2FullFxMenu : public ParamListMenu
{
public:
	struct Access
	{
		void* context;
		bool (*get)(void*, uint8_t slot, uint8_t parameter, uint16_t& value);
		bool (*set)(void*, uint8_t slot, uint8_t parameter, uint16_t value);
		AbstractMenu* (*createEditor)(void*, AbstractMenu* parent, uint8_t slot);
		const char* (*typeLabel)(void*, uint16_t type);
	};

	A2FullFxMenu(AbstractMenu* parent, const Preset::FxGroup& configuration, const Access& access);
	static AbstractMenu* create(AbstractMenu* parent, unsigned group);
	void show(TShowMode mode = FirstShow) override;
	void refresh() override;
	void task() override;
	void keyDown() override;

private:
	enum { Type = SLOT_TYPE, Enable = SLOT_ENABLE };

	struct Row
	{
		A2FullFxMenu* owner;
		uint8_t slot, parameter, line;
	};

	Access access;
	Preset::FxGroup configuration;
	uint8_t rowCount;
	Row rows[2];
	TParamDescriptor descriptors[2]{};

	int drawnCpu = -2;
	uint32_t cpuSince = 0;

	bool read(const Row& row, uint16_t& value) const;
	int choiceIndex(uint16_t value) const;
	void change(const Row& row, int direction);
	bool canEnter(const Row& row, uint16_t value) const;
	void print(const Row& row) const;
	void drawCpu(bool force);

	static void increase(void* row);
	static void decrease(void* row);
	static void printRow(void* row);
	static uint32_t readRow(void* row);
	static void alreadyApplied(void*) {}
};
#endif
