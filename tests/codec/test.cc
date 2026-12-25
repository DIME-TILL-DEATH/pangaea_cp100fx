#include "codec.h"
#include <cassert>
#include <vector>

TickType_t ticks;
GPIO_TypeDef port;
static bool pdn, cs;
static std::vector<uint16_t> writes;
#ifdef __DEV_BOARD__
constexpr unsigned resetPin = GPIO_Pin_8;
#else
constexpr unsigned resetPin = GPIO_Pin_10;
#endif
void GPIO_SetBits(GPIO_TypeDef*, uint16_t pin) { (pin == resetPin ? pdn : cs) = true; }
void GPIO_ResetBits(GPIO_TypeDef*, uint16_t pin) { (pin == resetPin ? pdn : cs) = false; }
void HW_Delay(uint64_t) {}
void SPI_I2S_SendData(int, uint16_t word)
{
	assert(pdn && !cs);
	writes.push_back(word);
}

#ifdef __DEV_BOARD__
static void poll(bool ready, unsigned ms)
{
	for(unsigned i = 0; i < ms; ++i, ++ticks)
		CODEC_Service(ready);
}
#endif

int main()
{
	CODEC_Init();
#ifdef __DEV_BOARD__
	assert(!pdn && cs && writes.empty());
	poll(false, 5000); // MCU booted first
	poll(true, 3); // glitch
	poll(false, 1);
	assert(!pdn && writes.empty());
	poll(true, 50);
	assert(pdn && writes.empty());
	poll(false, 1); // DSP reset during codec power-up
	assert(!pdn && writes.empty());
	ticks = UINT32_MAX - 20;
	poll(true, 500); // DSP already ready, including tick wrap
	assert((writes == std::vector<uint16_t>{0xa264, 0xa103, 0xa301}));
	poll(false, 50);
	assert(!pdn);
	CODEC_Mute();
	poll(true, 500);
	assert((writes == std::vector<uint16_t>{0xa264, 0xa103, 0xa301,
		0xa264, 0xa102, 0xa301}));
	CODEC_Unmute();
	poll(true, 500);
	assert(writes.size() == 7 && writes.back() == 0xa103);
#else
	assert((writes == std::vector<uint16_t>{0xa264, 0xa103}));
	CODEC_Mute();
	CODEC_Unmute();
	assert(writes.size() == 4 && writes[2] == 0xa102 && writes[3] == 0xa103);
#endif
}
