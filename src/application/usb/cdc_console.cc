#include "device.h"
#include "appdefs.h"
#include "console_task.h"
#include "tusb.h"
#include "queue.h"

namespace {
constexpr unsigned txCapacity = 2048;
constexpr unsigned packetSize = 64;
uint8_t tx[txCapacity];
volatile unsigned head, tail;
volatile unsigned epoch;
volatile bool enabled;
volatile uint32_t droppedTx;

struct RxPacket {
    unsigned generation;
    uint8_t count;
    uint8_t data[packetSize];
};
QueueHandle_t rxQueue;

class IrqGuard {
    uint32_t saved;
public:
    IrqGuard() : saved(__get_PRIMASK()) { __disable_irq(); }
    ~IrqGuard() { if (!saved) __enable_irq(); }
};

// SDK ConsoleTask owns its RX queue. If RxSend blocks while a command is
// executing, only this feeder waits: USB/isochronous servicing never waits
// on ConsoleTask. Retain the existing Console API and parser.
void feedConsole(void*)
{
    RxPacket packet;
    for (;;) {
        if (xQueueReceive(rxQueue, &packet, portMAX_DELAY) != pdTRUE) continue;
        if (enabled && packet.generation == epoch)
            ConsoleTask->RxSend(packet.data, packet.count);
    }
}

int cdc_send_char(int c)
{
    const char value = char(c);
    Usb::serialWrite(&value, 1);
    return c;
}

char* cdc_send_string(const char* s)
{
    Usb::serialWrite(s, kgp_sdk_libc::strlen(s));
    return const_cast<char*>(s);
}

size_t cdc_send_buf(const char* data, size_t size)
{
    return Usb::serialWrite(data, size);
}

int cdc_recv_char(int& c)
{
    c = ConsoleTask->RxQueueRecv();
    return c;
}

size_t cdc_recv_string(emb_string& dest)
{
    dest.clear();
    for (;;) {
        const int c = ConsoleTask->RxQueueRecv();
        if (!c) return dest.length();
        dest.push_back(c);
    }
}

size_t cdc_recv_line(emb_string& dest)
{
    dest.clear();
    for (;;) {
        const int c = ConsoleTask->RxQueueRecv();
        if (c == '\n') return dest.length();
        dest.push_back(c);
    }
}

size_t cdc_recv_buf(char* data, size_t size)
{
    for (size_t i = 0; i < size; ++i) data[i] = ConsoleTask->RxQueueRecv();
    return size;
}

void console_task_hw_init() {}
void cdc_enable(int&) {}
void cdc_disable(int&) {}
}

namespace Usb {

bool serialInit()
{
    if (rxQueue) return true;
    rxQueue = xQueueCreate(4, sizeof(RxPacket));
    if (!rxQueue) return false;

    if (xTaskCreate(feedConsole, "CDC RX", 4 * configMINIMAL_STACK_SIZE,
                    nullptr, 0, nullptr) != pdPASS) {
        vQueueDelete(rxQueue);
        rxQueue = nullptr;
        return false;
    }
    return true;
}

void installConsole()
{
    static TConsoleTask::readline_io_t io = {
        .console_task_hw_init = console_task_hw_init,
        .enable = cdc_enable,
        .disable = cdc_disable,
        .send_char = cdc_send_char,
        .recv_char = cdc_recv_char,
        .send_string = cdc_send_string,
        .recv_string = cdc_recv_string,
        .send_buf = cdc_send_buf,
        .recv_buf = cdc_recv_buf,
    };
    ConsoleTask->SetIo(&io);
    ConsoleTask->Resume();
}

void serialReset(bool on)
{
    {
        IrqGuard guard;
        enabled = false;
        ++epoch;
        head = tail = 0;
        droppedTx = 0;
        enabled = on;
    }
    if (rxQueue) xQueueReset(rxQueue);
}

size_t serialWrite(const void* data, size_t size)
{
    const auto* src = static_cast<const uint8_t*>(data);
    size_t written = 0;

    // Console output may originate from an existing ISR. Never call
    // TinyUSB/FreeRTOS or block here. Bound each interrupt-masked section.
    while (written < size) {
        IrqGuard guard;
        if (!enabled) break;
        unsigned available = txCapacity - (head - tail);
        if (!available) {
            droppedTx += size - written;
            break;
        }
        unsigned n = unsigned(size - written);
        if (n > available) n = available;
        if (n > packetSize) n = packetSize;
        for (unsigned i = 0; i < n; ++i)
            tx[(head + i) % txCapacity] = src[written + i];
        head += n;
        written += n;
    }
    return written;
}

void serialService()
{
    if (!enabled || !tud_cdc_ready()) return;

    // Backpressure: leave bytes in TinyUSB's RX FIFO until the worker has
    // queue space. There is only one producer.
    if (uxQueueSpacesAvailable(rxQueue) && tud_cdc_available()) {
        RxPacket packet;
        packet.generation = epoch;
        packet.count = uint8_t(tud_cdc_read(packet.data, sizeof packet.data));
        if (packet.count) xQueueSend(rxQueue, &packet, 0);
    }

    uint8_t data[packetSize];
    unsigned n = tud_cdc_write_available();
    if (n > sizeof data) n = sizeof data;
    {
        IrqGuard guard;
        unsigned waiting = head - tail;
        if (n > waiting) n = waiting;
        for (unsigned i = 0; i < n; ++i) data[i] = tx[(tail + i) % txCapacity];
    }

    if (n) {
        const unsigned sent = tud_cdc_write(data, n);
        {
            IrqGuard guard;
            tail += sent;
        }
        tud_cdc_write_flush();
    }
}

}
