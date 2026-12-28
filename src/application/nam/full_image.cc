#ifdef __MONO_MOD__
#include "full_image.h"
#include "full_layout.h"
#include "crc32.h"
#include "../json/nam_reader.h"
#include <new>
#include <stdlib.h>

#if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error N2P1 word serialization requires a little-endian target
#endif

namespace Nam {
namespace {
using namespace Layout;
constexpr unsigned headWords = channels * headTaps;
constexpr unsigned guard = 2; // SIMD reads one pair ahead
constexpr unsigned segments = layerCount + 2, rings = layerCount + 2;

struct Header {
    uint32_t magic, version, base, segmentCount, ringCount, payloadBytes, crc;
};
struct Range { uint32_t address, words; };
struct History { uint32_t address, words, step, cursor, reserved; };
struct LayerTable {
    uint32_t row, negativeStride, weights;
    uint32_t parameters[2 * channels];
    History next;
};
struct Model {
    uint32_t width, count, table, rechannel, head, scale;
    uint32_t history, historyWords, cursor, reserved, bias;
    History first;
    LayerTable layers[layerCount];
};
struct Prefix {
    Header header;
    Range modelRange;
    Model descriptor;
    Range inputRange;
    uint32_t rechannel[channels], head[headWords], padding[guard];
};

static_assert(sizeof(float) == 4 && sizeof(Header) == 28 && sizeof(Model) == 568 * 4 &&
              sizeof(Prefix) == 717 * 4, "N2P1 format");
constexpr unsigned tailBytes = NAM_IMAGE_BYTES - sizeof(Prefix);
constexpr uint32_t headHistory = model + sizeof(Model) / 4;

uint32_t bits(float value)
{
    uint32_t result;
    __builtin_memcpy(&result, &value, sizeof result);
    return result;
}

History history(unsigned i)
{
    if (i == layerCount) return {terminal, channels, 2, terminal, 0};
    const Layer& layer = layers[i];
    return {layer.history, layer.historyWords(), layer.step(), layer.history, 0};
}

Result problem(ParseResult status)
{
    switch (status) {
    case ParseResult::Io: return Result::FileError;
    case ParseResult::Unsupported: return Result::NoFull;
    case ParseResult::Ambiguous: return Result::AmbiguousFull;
    default: return Result::InvalidJson;
    }
}

// CRC(prefix || tail) = advance(CRC(prefix), tail length) xor CRC_0(tail).
// Work with unfinalized registers. The tail can be hashed before head/scale
// are known, avoiding a third conversion pass or a full image in MCU RAM.
uint32_t appendTail(uint32_t state, uint32_t tail)
{
    static const uint8_t zeros[32] = {};
    for (unsigned left = tailBytes; left; ) {
        unsigned n = left < sizeof zeros ? left : sizeof zeros;
        state = extendCrc32(state, zeros, n);
        left -= n;
    }
    return (state ^ tail) ^ UINT32_MAX;
}

class FullImage final : public Source {
    ModelReader parser;
    Prefix prefix = {};
    float scratch[2 * channels * maxKernel];
    unsigned layerIndex = 0, layerWord = 0, ringWord = 0;
    unsigned bytesRead = 0;
    ParseResult last = ParseResult::Ok;
    bool building = true;

    bool take(unsigned count)
    {
        if (count > sizeof scratch / sizeof *scratch) return false;
        unsigned used;
        last = parser.readWeights(scratch, count, used);
        return last == ParseResult::Ok && used == count;
    }

    bool beginPass()
    {
        layerIndex = layerWord = ringWord = bytesRead = 0;
        last = parser.select(Variant::Full);
        if (last != ParseResult::Ok || !take(channels)) return false;
        for (unsigned i = 0; i < channels; ++i) {
            if (building) prefix.rechannel[i] = bits(scratch[i]);
            else if (prefix.rechannel[i] != bits(scratch[i])) return false;
        }
        return true;
    }

    bool finishHead()
    {
        if (!take(headWords + 2) || parser.weightsLeft()) return false;
        for (unsigned t = 0; t < headTaps; ++t) {
            for (unsigned c = 0; c < channels; ++c) {
                uint32_t& word = prefix.head[t * channels + c];
                uint32_t value = bits(scratch[c * headTaps + t]);
                if (building) word = value;
                else if (word != value) return false;
            }
        }
        Model& m = prefix.descriptor;
        if (building) {
            m.bias = bits(scratch[headWords]);
            m.scale = bits(scratch[headWords + 1]);
        }
        return m.bias == bits(scratch[headWords]) && m.scale == bits(scratch[headWords + 1]);
    }

    bool residual()
    {
        // Bias and mixin precede the residual matrix in NAM. N2P1 carries
        // them in the earlier descriptor, interleaved by output pair.
        if (!take(2 * channels)) return false;
        auto& params = prefix.descriptor.layers[layerIndex].parameters;
        for (unsigned c = 0; c < channels; ++c) {
            const unsigned pair = (c / 2) * 4 + c % 2;
            uint32_t mix = bits(scratch[channels + c]), bias = bits(scratch[c]);
            if (building) {
                params[pair] = mix;
                params[pair + 2] = bias;
            } else if (params[pair] != mix || params[pair + 2] != bias) return false;
        }
        return take(channels * channels + channels);
    }

    bool convolutionWord(const Layer& layer, unsigned index, uint32_t& word)
    {
        const unsigned inPair = index % (2 * (layer.row() + 1));
        if (!inPair && !take(2 * layer.row())) return false;
        const unsigned element = inPair / 2;
        if (element == layer.row()) word = 0;
        else {
            const unsigned tap = element / channels, channel = element % channels;
            word = bits(scratch[(inPair % 2) * layer.row() + channel * layer.kernel + tap]);
        }
        return true;
    }

    bool residualWord(unsigned index, uint32_t& word)
    {
        if (!index && !residual()) return false;
        unsigned row = 2 * (index / (2 * (channels + 1))) + index % 2;
        unsigned column = (index / 2) % (channels + 1);
        unsigned offset = column == channels ? channels * channels + row : row * channels + column;
        word = bits(scratch[offset]);
        return true;
    }

    bool nextWord(uint32_t& word)
    {
        if (layerIndex == layerCount) {
            if (!ringWord && !finishHead()) return false;
            if (ringWord >= 2 * rings) return false;
            const unsigned index = ringWord / 2;
            History ring = index ? history(index - 1) : History{headHistory, headWords, 0, 0, 0};
            word = ringWord++ % 2 ? ring.words : ring.address;
            return true;
        }

        const Layer& layer = layers[layerIndex];
        unsigned conv = channels * (layer.row() + 1);
        unsigned projection = channels * (channels + 1);
        unsigned length = conv + projection + (layerIndex + 1 == layerCount ? guard : 0);
        if (layerWord == 0) word = layer.weights;
        else if (layerWord == 1) word = length;
        else {
            unsigned index = layerWord - 2;
            if (index < conv) {
                if (!convolutionWord(layer, index, word)) return false;
            } else if (index < conv + projection) {
                if (!residualWord(index - conv, word)) return false;
            } else word = 0;
        }
        if (++layerWord == length + 2) {
            ++layerIndex;
            layerWord = 0;
        }
        return true;
    }

    void initPrefix()
    {
        prefix.header = {0x3150324e, 1, model, segments, rings, NAM_IMAGE_BYTES - sizeof(Header), 0};
        prefix.modelRange = {model, sizeof(Model) / 4};
        prefix.inputRange = {input, channels + headWords + guard};
        Model& m = prefix.descriptor;
        m.width = channels;
        m.count = layerCount;
        m.table = model + __builtin_offsetof(Model, first) / 4;
        m.rechannel = input;
        m.head = input + channels;
        m.history = m.cursor = headHistory;
        m.historyWords = headWords;
        m.first = history(0);
        for (unsigned i = 0; i < layerCount; ++i) {
            LayerTable& item = m.layers[i];
            item.row = layers[i].row();
            item.negativeStride = 0u - (item.row + 1);
            item.weights = layers[i].weights;
            item.next = history(i + 1);
        }
    }

public:
    explicit FullImage(Json::Input& source) : parser(source) {}

    Result prepare(uint32_t& fileCrc) override
    {
        last = parser.inspect();
        if (last != ParseResult::Ok) return problem(last);
        initPrefix();
        if (!beginPass()) return problem(last);
        uint32_t tail = 0;
        for (unsigned i = 0; i < tailBytes / 4; ++i) {
            uint32_t word;
            if (!nextWord(word)) return problem(last);
            tail = extendCrc32(tail, reinterpret_cast<const uint8_t*>(&word), 4);
        }
        if (ringWord != 2 * rings) return Result::InvalidJson;
        const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&prefix);
        prefix.header.crc = appendTail(extendCrc32(UINT32_MAX, bytes + sizeof(Header),
                                                  sizeof(Prefix) - sizeof(Header)), tail);
        fileCrc = appendTail(extendCrc32(UINT32_MAX, bytes, sizeof(Prefix)), tail);
        building = false;
        return beginPass() ? Result::Sending : problem(last);
    }

    bool read(uint8_t* dest, unsigned size) override
    {
        if (size % 4 || size > NAM_IMAGE_BYTES - bytesRead) return false;
        while (size) {
            if (bytesRead < sizeof prefix) {
                const auto* bytes = reinterpret_cast<const uint8_t*>(&prefix);
                __builtin_memcpy(dest, bytes + bytesRead, 4);
            } else {
                uint32_t word;
                if (!nextWord(word)) return false;
                __builtin_memcpy(dest, &word, 4);
            }
            bytesRead += 4;
            dest += 4;
            size -= 4;
        }
        return true;
    }
};
static_assert(sizeof(FullImage) < 5 * 1024, "Keep conversion workspace under 5 KiB");
}

Result uploadFull(Json::Input& inputFile, Link& link, uint16_t id, Progress& progress)
{
    // One temporary allocation, outside the FileSystemTask stack.
    void* memory = malloc(sizeof(FullImage));
    if (!memory) return Result::NoMemory;
    FullImage* image = new (memory) FullImage(inputFile);
    Result result = upload(*image, link, id, progress);
    image->~FullImage();
    free(memory);
    return result;
}
}
#endif
