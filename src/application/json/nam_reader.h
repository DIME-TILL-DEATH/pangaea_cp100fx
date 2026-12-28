#pragma once

#include "nam_schema.h"

namespace Nam {

enum class Variant { Lite, Full };
enum class ParseResult {
    Ok, Io, InvalidJson, Limit, DuplicateKey, InvalidContainer,
    Unsupported, Ambiguous, InvalidWeights, NotReady
};

struct ModelInfo {
    ParseResult status = ParseResult::Unsupported;
    uint32_t weightsOffset = 0; // opening bracket, in bytes
    uint32_t weightCount = 0;
    uint32_t sampleRate = 0;
    unsigned channels = 0;
};

// One reader per open file. inspect() indexes the models, select() seeks
// to one array, readWeights() returns coefficients in original NAM order.
class ModelReader : private Schema::Validator {
    using Field = Schema::Field;
    using Token = Json::Token;

public:
    explicit ModelReader(Json::Input& input) : Validator(input) {}

    ParseResult inspect()
    {
        lite = full = ModelInfo{};
        remaining = 0;
        selected = false;
        duplicate = false;
        indexed = false;
        if (!reader.start()) return ParseResult::Io;
        reader.next();
        Candidate root;
        bool valid = model(root, true);
        if (reader.next() != Token::End) return error();
        if (duplicate) return ParseResult::DuplicateKey;
        if (root.container) {
            if (!valid || !root.hasSubmodels || !root.validContainer)
                return ParseResult::InvalidContainer;
        } else {
            if (!valid || root.hasSubmodels || !root.supported()) return ParseResult::Unsupported;
            record(root);
        }
        indexed = true;
        if (lite.status == ParseResult::Ok || full.status == ParseResult::Ok)
            return ParseResult::Ok;
        if (lite.status == ParseResult::Ambiguous || full.status == ParseResult::Ambiguous)
            return ParseResult::Ambiguous;
        if (lite.status == ParseResult::InvalidWeights || full.status == ParseResult::InvalidWeights)
            return ParseResult::InvalidWeights;
        return ParseResult::Unsupported;
    }

    ModelInfo info(Variant variant) const
    {
        return indexed ? slot(variant) : ModelInfo{};
    }

    ParseResult select(Variant variant)
    {
        remaining = 0;
        selected = false;
        if (!indexed) return ParseResult::NotReady;
        const ModelInfo& entry = slot(variant);
        if (entry.status != ParseResult::Ok) return entry.status;
        if (!reader.start(entry.weightsOffset)) return ParseResult::Io;
        if (reader.next() != Token::Array) return error();
        selected = true;
        remaining = entry.weightCount;
        return ParseResult::Ok;
    }

    uint32_t weightsLeft() const { return remaining; }
    uint32_t position() const { return reader.tell(); }

    // Consume only successful blocks. On any failure discard the entire
    // partial model. select() can restart the stream without re-indexing.
    ParseResult readWeights(float* output, unsigned capacity, unsigned& count)
    {
        count = 0;
        if (!selected || !output || !capacity) return ParseResult::NotReady;
        while (count < capacity && remaining) {
            double value;
            if (reader.next() != Token::Number || !Schema::numeric(reader, value) ||
                !toFloat(value, output[count])) return failedBlock(count);
            ++count;
            --remaining;
            if (!remaining && reader.next() != Token::EndArray) return failedBlock(count);
        }
        return ParseResult::Ok;
    }

private:
    struct Candidate {
        bool waveNet = false, container = false;
        bool hasSubmodels = false, validContainer = false;
        bool rate = false, scale = false, topology = false, weights = false;
        unsigned channels = 0;
        uint32_t offset = 0, count = 0;

        bool supported() const { return waveNet && rate && scale && topology; }
    };

    ModelInfo lite, full;
    bool selected = false;
    uint32_t remaining = 0;
    bool indexed = false;

    const ModelInfo& slot(Variant variant) const { return variant == Variant::Lite ? lite : full; }

    ParseResult error() const
    {
        switch (reader.error()) {
        case Json::Error::Io: return ParseResult::Io;
        case Json::Error::OffsetLimit: case Json::Error::NestingLimit: return ParseResult::Limit;
        default: return ParseResult::InvalidJson;
        }
    }

    ParseResult failedBlock(unsigned& count)
    {
        count = remaining = 0;
        selected = false;
        return reader.error() == Json::Error::None ? ParseResult::InvalidWeights : error();
    }

    static bool toFloat(double value, float& output)
    {
        static_assert(FLT_RADIX == 2 && FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128,
                      "NAM needs binary32");
        // Values just above FLT_MAX can still round to it. Do not cast
        // out-of-range values. The overflow midpoint is 2^128 - 2^103.
        constexpr double overflow = 3.4028235677973366e38;
        if (value >= overflow || value <= -overflow) return false;
        output = value > FLT_MAX ? FLT_MAX : value < -FLT_MAX ? -FLT_MAX : float(value);
        return true;
    }

    void record(const Candidate& candidate)
    {
        constexpr uint32_t liteWeights = 1871, fullWeights = 12146;
        bool isLite = candidate.channels == 3;
        ModelInfo& entry = isLite ? lite : full;
        if (entry.status != ParseResult::Unsupported) {
            entry.status = ParseResult::Ambiguous;
            return;
        }
        entry.channels = candidate.channels;
        entry.sampleRate = 48000;
        entry.weightsOffset = candidate.offset;
        entry.weightCount = candidate.count;
        entry.status = candidate.weights && candidate.count == (isLite ? liteWeights : fullWeights)
                     ? ParseResult::Ok : ParseResult::InvalidWeights;
    }

    bool model(Candidate& candidate, bool root)
    {
        return object([&](Field field) {
            switch (field) {
            case Field::Architecture:
                candidate.waveNet = reader.equals("WaveNet");
                candidate.container = reader.equals("SlimmableContainer");
                return is(Token::String);
            case Field::Rate: candidate.rate = equal(48000); break;
            case Field::Config: return config(candidate, root);
            case Field::Weights:
                candidate.offset = reader.offset();
                candidate.weights = array([&](unsigned) {
                    return is(Token::Number) && reader.decimal() != nullptr;
                }, candidate.count);
                break;
            default: return reader.skip();
            }
            return true;
        });
    }

    bool config(Candidate& candidate, bool root)
    {
        return object([&](Field field) {
            double value;
            switch (field) {
            case Field::Submodels:
                candidate.hasSubmodels = true;
                if (!root) return reader.skip();
                candidate.validContainer = submodels();
                break;
            case Field::Layers: candidate.topology = layerArray(candidate.channels); break;
            case Field::HeadScale: candidate.scale = number(value); break;
            case Field::InChannels: return equal(1);
            case Field::Head: case Field::ConditionDsp: return is(Token::Null);
            default: return reader.skip();
            }
            return true;
        });
    }

    bool submodels()
    {
        double previous = 0;
        uint32_t count;
        bool valid = array([&](unsigned) {
            Candidate child;
            double maximum = 0;
            bool present = false, compatible = false;
            bool entry = object([&](Field field) {
                switch (field) {
                case Field::Maximum: return number(maximum);
                case Field::Model:
                    present = reader.token() == Token::Object;
                    compatible = model(child, false);
                    return true;
                default: return reader.skip();
                }
            });
            if (!entry || !present || maximum <= previous) return false;
            previous = maximum;
            if (compatible && child.supported() && !child.hasSubmodels) record(child);
            return true;
        }, count);
        return valid && count && previous >= 1.0;
    }
};
}
