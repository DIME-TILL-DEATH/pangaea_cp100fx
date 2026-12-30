#ifdef __MONO_MOD__
#include "a2fullfxmenu.h"
#include "customparam.h"
#include "sharc_task.h"

A2FullFxMenu::A2FullFxMenu(AbstractMenu* parent, const Preset::FxGroup& config,
						   const Access& binding)
	: ParamListMenu(parent, MENU_ABSTRACT), access(binding), configuration(config),
	  rowCount(config.eqSlot == Preset::NoSlot ? 1 : 2),
	  rows{{this, config.eqSlot, Enable, 0}, {this, config.fxSlot, Type, 1}}
{
	setIcon(false, ICON_NONE);

	BaseParam* params[2];
	if (rowCount == 1) rows[0] = Row{this, config.fxSlot, Type, 0};

	for (unsigned i = 0; i < rowCount; ++i)
	{
		TParamDescriptor& d = descriptors[i];
		d.ptr = &rows[i];
		d.handlerStr = "";
		d.dspAddress = DSP_NOT_USED;
		d.dspPosition = NOT_SEND_POS;
		d.name = rows[i].parameter == Enable ? "EQ" : "Type";

		CustomParam* p = new CustomParam(CustomParam::Custom, &d);
		p->increaseCallback = increase;
		p->decreaseCallback = decrease;
		p->printCallback = printRow;
		p->valueCallback = readRow;
		// The adapter setter already ran once in increase/decrease.
		// Never reinterpret Row as a scalar via the legacy descriptor path.
		p->setToDspCallback = alreadyApplied;
		params[i] = p;
	}

	setParams(params, rowCount);
}

bool A2FullFxMenu::read(const Row& row, uint16_t& value) const
{
	return access.get && access.get(access.context, row.slot, row.parameter, value);
}

int A2FullFxMenu::choiceIndex(uint16_t value) const
{
	if (!configuration.types) return -1;

	for (unsigned i = 0; i < configuration.count; ++i)
		if (configuration.types[i] == value) return int(i);
	return -1;
}

void A2FullFxMenu::change(const Row& row, int direction)
{
	uint16_t value = 0;
	if (!access.set || !read(row, value)) return;

	uint16_t next = value;
	if (row.parameter == Enable)
	{
		next = direction > 0 ? 1u : 0u;
	}
	else {
		if (!configuration.types || !configuration.count) return;
		int i = choiceIndex(value);
		if (i < 0) i = direction > 0 ? -1 : int(configuration.count);
		i += direction;
		if (i >= 0 && i < int(configuration.count)) next = configuration.types[i];
	}

	if (next != value) access.set(access.context, row.slot, row.parameter, next);
}

bool A2FullFxMenu::canEnter(const Row& row, uint16_t value) const
{
	if (row.parameter == Enable) return value == 1u;
	return value != 0u && choiceIndex(value) >= 0;
}

void A2FullFxMenu::keyDown()
{
	if (m_currentParamNum >= rowCount || !access.createEditor) return;
	const Row& row = rows[m_currentParamNum];
	uint16_t value = 0;
	if (!read(row, value) || !canEnter(row, value)) return;

	AbstractMenu* child = access.createEditor(access.context, this, row.slot);
	if (child)
	{
		restartBlinking(0);
		showChild(child);
	}
}

void A2FullFxMenu::print(const Row& row) const
{
	uint16_t value = 0;
	const bool known = read(row, value);
	const char* label = "--";
	if (known && row.parameter == Enable)
	{
		label = value == 1u ? "On" : value == 0u ? "Off" : "--";
	}
	else if (known)
	{
		const int i = choiceIndex(value);
		if (i >= 0 && access.typeLabel) label = access.typeLabel(access.context, value);
	}
	if (!label) label = "--";

	constexpr unsigned x = 42;
	const unsigned cell = Font::symbolWidth(Font::fntSystem);
	char text[24];
	unsigned width = cell ? (LCD_SCREEN_WIDTH - x) / cell : 0;
	if (width >= sizeof text) width = sizeof text - 1;
	if (width < 2) return;
	const bool arrow = known && canEnter(row, value);
	const unsigned limit = width - (arrow ? 2u : 0u);
	unsigned n = 0;
	for (; n < limit && label[n]; ++n) text[n] = label[n];
	for (; n < width; ++n) text[n] = ' ';
	if (arrow) text[width - 1] = '>';
	text[width] = '\0';
	DisplayTask->StringOut(x, row.line, Font::fntSystem, Font::fnsNormal, (uint8_t*)text);
}

void A2FullFxMenu::increase(void* ptr)
{
	Row& row = *static_cast<Row*>(ptr);
	row.owner->change(row, 1);
}

void A2FullFxMenu::decrease(void* ptr)
{
	Row& row = *static_cast<Row*>(ptr);
	row.owner->change(row, -1);
}

void A2FullFxMenu::printRow(void* ptr)
{
	Row& row = *static_cast<Row*>(ptr);
	row.owner->print(row);
}

uint32_t A2FullFxMenu::readRow(void* ptr)
{
	Row& row = *static_cast<Row*>(ptr);
	uint16_t value = 0;
	row.owner->read(row, value);
	return value;
}

void A2FullFxMenu::drawCpu(bool force)
{
	const uint32_t now = xTaskGetTickCount() * portTICK_PERIOD_MS;
	if (!force && now - cpuSince < 800u) return;
	cpuSince = now;
	const int cpu = SharcTask->cpuPercent();
	if (!force && cpu == drawnCpu) return;
	drawnCpu = cpu;

	char line[11] = "CPU: ";
	unsigned n = 5;
	if (cpu < 0)
	{
		line[n++] = '-'; line[n++] = '-';
	}
	else if (cpu >= 1000)
	{
		line[n++] = '>'; line[n++] = '9'; line[n++] = '9'; line[n++] = '9';
	}
	else {
		if (cpu >= 100) line[n++] = char('0' + cpu / 100);
		if (cpu >= 10) line[n++] = char('0' + cpu / 10 % 10);
		line[n++] = char('0' + cpu % 10);
	}
	line[n++] = '%';
	line[n] = '\0';

	const unsigned cell = Font::symbolWidth(Font::fntSystem);
	DisplayTask->ClearString((LCD_SCREEN_WIDTH - 10 * cell) / 2, 3, Font::fntSystem, 10);
	DisplayTask->StringOut((LCD_SCREEN_WIDTH - n * cell) / 2, 3, Font::fntSystem, Font::fnsNormal, line);
}

void A2FullFxMenu::show(TShowMode mode)
{
	ParamListMenu::show(mode);
	drawCpu(true);
}

void A2FullFxMenu::refresh()
{
	ParamListMenu::refresh();
	drawCpu(false);
}

void A2FullFxMenu::task()
{
	ParamListMenu::task();
	drawCpu(false);
}
#endif
