#pragma once

#include "reader.h"
#include <float.h>
#include <stdlib.h>

namespace Nam {
namespace Schema {
using Json::Token;

// The supported subset of NAM Core 0.7.0. Other fields, including metadata,
// are still checked for JSON syntax. No file order is assumed.
enum class Field {
    Architecture, Config, Rate, Weights, Submodels, Model, Maximum,
    Layers, HeadScale, InChannels, Head, ConditionDsp, InputSize, ConditionSize,
    Channels, Bottleneck, Kernels, Dilations, Activation, Type, NegativeSlope,
    GatingMode, Gated, Secondary, Layer1x1, Head1x1, Active, Groups,
    OutChannels, KernelSize, HeadDilation, Bias, GroupsInput, GroupsMixin, Slimmable,
    ConvPreFilm, ConvPostFilm, MixinPreFilm, MixinPostFilm, ActivationPreFilm,
    ActivationPostFilm, LayerPostFilm, HeadPostFilm, Unknown
};

inline Field identify(const Json::Reader& reader)
{
    struct Name { const char* text; Field field; };
    static const Name names[] = {
        {"architecture", Field::Architecture},
        {"config", Field::Config},
        {"sample_rate", Field::Rate},
        {"weights", Field::Weights},
        {"submodels", Field::Submodels},
        {"model", Field::Model},
        {"max_value", Field::Maximum},
        {"layers", Field::Layers},
        {"head_scale", Field::HeadScale},
        {"in_channels", Field::InChannels},
        {"head", Field::Head},
        {"condition_dsp", Field::ConditionDsp},
        {"input_size", Field::InputSize},
        {"condition_size", Field::ConditionSize},
        {"channels", Field::Channels},
        {"bottleneck", Field::Bottleneck},
        {"kernel_sizes", Field::Kernels},
        {"dilations", Field::Dilations},
        {"activation", Field::Activation},
        {"type", Field::Type},
        {"negative_slope", Field::NegativeSlope},
        {"gating_mode", Field::GatingMode},
        {"gated", Field::Gated},
        {"secondary_activation", Field::Secondary},
        {"layer1x1", Field::Layer1x1},
        {"head1x1", Field::Head1x1},
        {"active", Field::Active},
        {"groups", Field::Groups},
        {"out_channels", Field::OutChannels},
        {"kernel_size", Field::KernelSize},
        {"head_dilation", Field::HeadDilation},
        {"bias", Field::Bias},
        {"groups_input", Field::GroupsInput},
        {"groups_input_mixin", Field::GroupsMixin},
        {"slimmable", Field::Slimmable},
        {"conv_pre_film", Field::ConvPreFilm},
        {"conv_post_film", Field::ConvPostFilm},
        {"input_mixin_pre_film", Field::MixinPreFilm},
        {"input_mixin_post_film", Field::MixinPostFilm},
        {"activation_pre_film", Field::ActivationPreFilm},
        {"activation_post_film", Field::ActivationPostFilm},
        {"layer1x1_post_film", Field::LayerPostFilm},
        {"head1x1_post_film", Field::HeadPostFilm},
    };
    static_assert(sizeof names / sizeof *names == unsigned(Field::Unknown), "NAM field names");
    static_assert(unsigned(Field::Unknown) < 64, "NAM duplicate key mask");
    for (const Name& name : names)
        if (reader.equals(name.text)) return name.field;
    return Field::Unknown;
}

// Decimal grammar has already been checked. Match the host converter's
// decimal -> binary64 -> binary32 path. Requires the C numeric locale.
inline bool numeric(const Json::Reader& reader, double& value)
{
    const char* text = reader.decimal();
    if (!text) return false;
    // The reference decodes JSON integers before conversion (-0 is 0).
    if (::strcmp(text, "-0") == 0) { value = 0.0; return true; }
    char* end = nullptr;
    value = ::strtod(text, &end);
    return *end == 0 && value >= -DBL_MAX && value <= DBL_MAX;
}

class Validator {
protected:
    Json::Reader reader;
    bool duplicate = false;
    explicit Validator(Json::Input& input) : reader(input) {}

    // Each visitor consumes one value, stopping on its last token. Keep
    // parsing unsupported siblings to find compatible models later in a file.
    template<class Visitor>
    bool object(Visitor visit)
    {
        if (reader.token() != Token::Object) {
            reader.skip();
            return false;
        }
        uint64_t seen = 0;
        bool valid = true;
        while (reader.next() == Token::Key) {
            Field field = identify(reader);
            if (reader.next() == Token::Error) return false;
            if (field == Field::Unknown) {
                if (!reader.skip()) return false;
                continue;
            }
            uint64_t bit = uint64_t(1) << unsigned(field);
            if (seen & bit) duplicate = true;
            seen |= bit;
            if (!visit(field)) valid = false;
        }
        return valid && reader.token() == Token::EndObject;
    }

    template<class Visitor>
    bool array(Visitor visit, uint32_t& count)
    {
        count = 0;
        if (reader.token() != Token::Array) {
            reader.skip();
            return false;
        }
        bool valid = true;
        while (reader.next() != Token::EndArray) {
            if (reader.token() == Token::Error) return false;
            if (!visit(count++)) valid = false;
        }
        return valid;
    }

    bool number(double& value)
    {
        if (numeric(reader, value)) return true;
        reader.skip();
        return false;
    }

    bool equal(double expected)
    {
        double value;
        return number(value) && value == expected;
    }

    bool is(Token expected)
    {
        if (reader.token() == expected) return true;
        reader.skip();
        return false;
    }

    bool stringIs(const char* text)
    {
        return is(Token::String) && reader.equals(text);
    }

    bool layerArray(unsigned& channels)
    {
        uint32_t size;
        return array([&](unsigned) { return layer(channels); }, size) && size == 1;
    }

private:
    bool activation()
    {
        bool leaky = false, slope = false;
        bool valid = object([&](Field field) {
            double value;
            switch (field) {
            case Field::Type: leaky = stringIs("LeakyReLU"); break;
            case Field::NegativeSlope:
                slope = number(value) && value >= 0.01 - 1e-7 && value <= 0.01 + 1e-7;
                break;
            default: return reader.skip();
            }
            return true;
        });
        return valid && leaky && slope;
    }

    bool sequence(Field field)
    {
        static const uint8_t kernels[] = {6,6,6,6,6,6,6, 6,6,6,6,6,6,6, 15,15, 6,6,6,6,6,6,6};
        static const uint8_t dilations[] = {1,3,7,17,41,101,239, 1,3,7,17,41,101,239,
                                            1,13, 1,3,7,17,41,101,239};
        constexpr unsigned layers = sizeof kernels;
        static_assert(layers == sizeof dilations, "A2 layer count");
        uint32_t size;
        return array([&](unsigned index) {
            if (index >= layers) return reader.skip();
            switch (field) {
            case Field::Kernels: return equal(kernels[index]);
            case Field::Dilations: return equal(dilations[index]);
            case Field::Activation: return activation();
            case Field::GatingMode: return stringIs("none");
            default: return is(Token::Null);
            }
        }, size) && size == layers;
    }

    bool head()
    {
        constexpr unsigned taps = 16;
        bool mono = false, kernel = false, bias = false;
        bool valid = object([&](Field field) {
            switch (field) {
            case Field::OutChannels: mono = equal(1); break;
            case Field::KernelSize: kernel = equal(taps); break;
            case Field::HeadDilation: return equal(1);
            case Field::Bias: bias = is(Token::True); break;
            default: return reader.skip();
            }
            return true;
        });
        return valid && mono && kernel && bias;
    }

    bool projection()
    {
        bool active = false;
        bool valid = object([&](Field field) {
            if (field == Field::Active) active = is(Token::True);
            else if (field == Field::Groups) return equal(1);
            else return reader.skip();
            return true;
        });
        return valid && active;
    }

    bool inactive()
    {
        if (reader.token() == Token::Null || reader.token() == Token::False) return true;
        return object([&](Field field) {
            return field == Field::Active ? is(Token::False) : reader.skip();
        });
    }

    bool layer(unsigned& channels)
    {
        double width = 0, bottleneck = 0;
        bool input = false, condition = false, kernels = false, dilations = false;
        bool activations = false, output = false, residual = false;
        bool valid = object([&](Field field) {
            switch (field) {
            case Field::InputSize: input = equal(1); break;
            case Field::ConditionSize: condition = equal(1); break;
            case Field::Channels: return number(width);
            case Field::Bottleneck: return number(bottleneck);
            case Field::Kernels: kernels = sequence(field); break;
            case Field::Dilations: dilations = sequence(field); break;
            case Field::Activation: activations = sequence(field); break;
            case Field::Head: output = head(); break;
            case Field::Layer1x1: residual = projection(); break;
            case Field::GroupsInput: case Field::GroupsMixin: return equal(1);
            case Field::GatingMode: case Field::Secondary:
                return reader.token() == Token::Null || sequence(field);
            case Field::Gated: return is(Token::False);
            case Field::Slimmable: return is(Token::Null);
            case Field::Head1x1:
            case Field::ConvPreFilm: case Field::ConvPostFilm:
            case Field::MixinPreFilm: case Field::MixinPostFilm:
            case Field::ActivationPreFilm: case Field::ActivationPostFilm:
            case Field::LayerPostFilm: case Field::HeadPostFilm: return inactive();
            default: return reader.skip();
            }
            return true;
        });
        if (!valid || !input || !condition || !kernels || !dilations || !activations ||
            !output || !residual || (width != 3 && width != 8) || width != bottleneck)
            return false;
        channels = unsigned(width);
        return true;
    }
};
}
}
