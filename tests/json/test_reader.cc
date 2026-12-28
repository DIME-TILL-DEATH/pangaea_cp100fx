// Match SDK_embedded: the global C function and an independent SDK
// overload are both visible when the storage task includes the parser.
#include <string.h>
namespace kgp_sdk_libc {
int strcmp(const char*, const char*);
}
using namespace kgp_sdk_libc;

#include "nam_reader.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

using Nam::ParseResult;
using Nam::Variant;
using Nam::ModelReader;

static std::string file(const char* path)
{
    std::ifstream stream(path, std::ios::binary);
    assert(stream);
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

struct Memory : Json::Input {
    std::string bytes;
    unsigned pos = 0, chunk = 512, failAt = UINT32_MAX;
    bool rejectSeek = false;

    bool seek(uint32_t offset) override
    {
        if (rejectSeek || offset > bytes.size()) return false;
        pos = offset;
        return true;
    }
    int read(uint8_t* dst, unsigned n) override
    {
        assert(n <= 512);
        if (pos >= failAt) return -1;
        n = std::min({n, chunk, unsigned(bytes.size() - pos)});
        memcpy(dst, bytes.data() + pos, n);
        pos += n;
        return int(n);
    }
};

static void verify(ModelReader& reader, Memory& source, Variant variant, const char* reference)
{
    auto entry = reader.info(variant);
    assert(entry.status == ParseResult::Ok && entry.sampleRate == 48000);
    assert(entry.channels == (variant == Variant::Full ? 8u : 3u));
    assert(source.bytes.at(entry.weightsOffset) == '[');
    auto expected = file(reference);
    assert(expected.size() == entry.weightCount * sizeof(float));
    assert(reader.select(variant) == ParseResult::Ok);
    size_t index = 0;
    float block[24];
    unsigned count;
    while (reader.weightsLeft()) {
        assert(reader.readWeights(block, 24, count) == ParseResult::Ok && count && count <= 24);
        for (unsigned i = 0; i < count; ++i) {
            uint32_t bits;
            memcpy(&bits, &block[i], sizeof bits);
            for (unsigned shift = 0; shift < 32; shift += 8)
                assert(uint8_t(bits >> shift) == uint8_t(expected.at(index++)));
        }
    }
    assert(index == expected.size());
    assert(reader.readWeights(block, 24, count) == ParseResult::Ok && count == 0);
}

static Json::Error syntax(const std::string& text)
{
    Memory source;
    source.bytes = text;
    source.chunk = 1;
    Json::Reader reader(source);
    assert(reader.start());
    reader.next();
    reader.skip();
    reader.next();
    return reader.error();
}

int main(int argc, char** argv)
{
    if (argc == 4) {
        Memory input;
        input.bytes = file(argv[1]);
        ModelReader parser(input);
        assert(parser.inspect() == ParseResult::Ok);
        verify(parser, input, std::string(argv[2]) == "full" ? Variant::Full : Variant::Lite, argv[3]);
        return 0;
    }
    using Json::Error;
    assert(syntax(R"([{}, [], -1.02E+5, true, null, "\ud83c\udfb8", "я"] )") == Error::None);
    for (auto text : {"", "[", "{", "[]{}", "0.", "00", "1e", "1e+", "1.e2", "true false",
                      "[1,]", "[,]", "{\"x\" 1}", "{\"x\":true,}", "nullx", ".2", "NaN",
                      "[-]", "\"\x01\"", "\"\xc0\x80\"", "\"\xf4\x90\x80\x80\"",
                      R"("\ud800")", R"("\uDC00")", R"("\q")", R"("\u0g01")"})
        assert(syntax(text) == Error::Syntax);
    assert(syntax(std::string(32,'[') + std::string(32,']')) == Error::None);
    assert(syntax(std::string(33,'[')) == Error::NestingLimit);

    Memory source;
    ModelReader reader(source);
    assert(reader.select(Variant::Lite) == ParseResult::NotReady);
    for (unsigned chunk : {1, 7, 511, 512}) {
        source.chunk = chunk;
        source.bytes = file("both");
        assert(reader.inspect() == ParseResult::Ok);
        verify(reader, source, Variant::Lite, "both.lite");
        verify(reader, source, Variant::Full, "both.full");
        source.bytes = file("full");
        assert(reader.inspect() == ParseResult::Ok);
        assert(reader.select(Variant::Lite) == ParseResult::Unsupported);
        verify(reader, source, Variant::Full, "full.raw");
        source.bytes = file("lite");
        assert(reader.inspect() == ParseResult::Ok);
        verify(reader, source, Variant::Lite, "lite.raw");
        assert(reader.select(Variant::Full) == ParseResult::Unsupported);
    }
    source.bytes = file("ambiguous");
    assert(reader.inspect() == ParseResult::Ok);
    assert(reader.select(Variant::Full) == ParseResult::Ambiguous);
    verify(reader, source, Variant::Lite, "lite.raw");

    auto expect = [&](const char* path, ParseResult status) {
        source.bytes = file(path);
        assert(reader.inspect() == status);
    };
    for (auto path : {"rate", "arch", "dilation", "kernels", "activation", "film", "gated",
                      "head", "projection", "bottleneck"})
        expect(path, ParseResult::Unsupported);
    for (auto path : {"bad_type", "count", "extra"}) expect(path, ParseResult::InvalidWeights);
    for (auto path : {"decreasing", "coverage"}) expect(path, ParseResult::InvalidContainer);
    for (auto path : {"truncated", "trailing"}) expect(path, ParseResult::InvalidJson);
    expect("duplicate", ParseResult::DuplicateKey);
    assert(reader.select(Variant::Lite) == ParseResult::NotReady);
    expect("overflow", ParseResult::Ok);
    assert(reader.select(Variant::Lite) == ParseResult::Ok);
    float block[24];
    unsigned n;
    while (reader.weightsLeft() > 24)
        assert(reader.readWeights(block, 24, n) == ParseResult::Ok);
    assert(reader.readWeights(block, 24, n) == ParseResult::InvalidWeights && n == 0);

    source.failAt = 512;
    expect("lite", ParseResult::Io);
    source.failAt = UINT32_MAX;
    expect("lite", ParseResult::Ok);
    source.rejectSeek = true;
    assert(reader.select(Variant::Lite) == ParseResult::Io);
    source.rejectSeek = false;
    source.chunk = 1;
    assert(reader.select(Variant::Lite) == ParseResult::Ok);
    source.failAt = source.pos + 3;
    assert(reader.readWeights(block, 24, n) == ParseResult::Io && n == 0);
    source.failAt = UINT32_MAX;
    verify(reader, source, Variant::Lite, "lite.raw");
    printf("PASS JSON, A2 Lite/Full, containers, float32 parity and failures. Host ModelReader %zu bytes\n",
           sizeof reader);
}
