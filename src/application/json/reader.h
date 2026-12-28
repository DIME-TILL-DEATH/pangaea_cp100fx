#pragma once

#include <stdint.h>
#include <string.h>

namespace Json {

// The caller owns the stream. read() may return a short block, 0 at EOF,
// or a negative value on failure. Offsets count bytes from the file start.
class Input {
public:
    virtual bool seek(uint32_t offset) = 0;
    virtual int read(uint8_t* destination, unsigned capacity) = 0;
protected:
    ~Input() = default;
};

enum class Token : uint8_t {
    Object, Array, EndObject, EndArray, Key, String, Number,
    True, False, Null, End, Error
};

enum class Error : uint8_t { None, Io, Syntax, NestingLimit, OffsetLimit };

// Pull reader. No recursion, DOM or input-sized storage. Text is a bounded
// comparison buffer for keys, strings and decimal tokens, valid until next().
class Reader {
public:
    explicit Reader(Input& source) : input(source) {}

    bool start(uint32_t offset = 0)
    {
        position = offset;
        begin = end = 0;
        eof = rootSeen = false;
        depth = 0;
        fault = input.seek(offset) ? Error::None : Error::Io;
        current = fault == Error::None ? Token::End : Token::Error;
        return fault == Error::None;
    }

    Token token() const { return current; }
    Error error() const { return fault; }
    uint32_t offset() const { return tokenStart; }
    uint32_t tell() const { return position; }

    bool equals(const char* ascii) const
    {
        return (current == Token::Key || current == Token::String) &&
               complete && ::strcmp(text, ascii) == 0;
    }

    const char* decimal() const
    {
        return current == Token::Number && complete ? text : nullptr;
    }

    Token next()
    {
        if (fault != Error::None) return current = Token::Error;
        Token result = scan();
        return current = fault == Error::None ? result : Token::Error;
    }

    // Leave the reader on the last token of the current value.
    bool skip()
    {
        if (current == Token::Array || current == Token::Object) {
            unsigned initial = depth;
            while (depth >= initial)
                if (next() == Token::Error) return false;
        }
        return current != Token::Error;
    }

private:
    enum class State : uint8_t { FirstKey, NextKey, Value, FirstItem, NextItem };
    Input& input;
    uint8_t buffer[512];
    State stack[32];
    char text[65];
    uint32_t position = 0, tokenStart = 0;
    unsigned begin = 0, end = 0, depth = 0, length = 0;
    bool complete = false, eof = false, rootSeen = false;
    Token current = Token::End;
    Error fault = Error::None;

    int peek()
    {
        if (fault != Error::None || eof) return -1;
        if (begin == end) {
            int n = input.read(buffer, sizeof buffer);
            if (n < 0 || unsigned(n) > sizeof buffer) fault = Error::Io;
            if (n == 0) eof = true;
            if (n <= 0 || fault != Error::None) return -1;
            begin = 0;
            end = unsigned(n);
        }
        return buffer[begin];
    }

    int get()
    {
        int c = peek();
        if (c >= 0) {
            if (position == UINT32_MAX) { fault = Error::OffsetLimit; return -1; }
            ++position;
            ++begin;
        }
        return c;
    }

    bool accept(int c)
    {
        return peek() == c && get() == c;
    }

    void space()
    {
        while (accept(' ') || accept('\n') || accept('\r') || accept('\t')) {}
    }

    Token invalid()
    {
        if (fault == Error::None) fault = Error::Syntax;
        return Token::Error;
    }

    Token scan()
    {
        space();
        if (!depth) {
            if (rootSeen) return peek() < 0 ? Token::End : invalid();
            rootSeen = true;
        } else {
            State& state = stack[depth - 1];
            if (state == State::Value) {
                if (!accept(':')) return invalid();
                state = State::NextKey;
                space();
            } else {
                bool object = state == State::FirstKey || state == State::NextKey;
                tokenStart = position;
                if (accept(object ? '}' : ']')) {
                    --depth;
                    return object ? Token::EndObject : Token::EndArray;
                }
                if (state == State::NextKey || state == State::NextItem) {
                    if (!accept(',')) return invalid();
                    space();
                }
                if (object) {
                    tokenStart = position;
                    state = State::Value;
                    return accept('"') && stringBody() ? Token::Key : invalid();
                }
                state = State::NextItem;
            }
        }
        tokenStart = position;
        int c = peek();
        if (c == '{' || c == '[') {
            if (depth == sizeof stack / sizeof *stack) {
                fault = Error::NestingLimit;
                return Token::Error;
            }
            get();
            stack[depth++] = c == '{' ? State::FirstKey : State::FirstItem;
            return c == '{' ? Token::Object : Token::Array;
        }
        if (accept('"')) return stringBody() ? Token::String : invalid();
        if (c == 't') return literal("true", Token::True);
        if (c == 'f') return literal("false", Token::False);
        if (c == 'n') return literal("null", Token::Null);
        return number() ? Token::Number : invalid();
    }

    Token literal(const char* word, Token kind)
    {
        while (*word) if (get() != *word++) return invalid();
        return kind;
    }

    void append(int c)
    {
        // Non-ASCII and embedded NUL must never alias a known schema key.
        if (c <= 0 || c > 127 || length == sizeof text - 1) complete = false;
        else text[length++] = char(c);
    }

    bool digits()
    {
        unsigned before = position;
        while (peek() >= '0' && peek() <= '9') append(get());
        return position != before;
    }

    bool number()
    {
        length = 0;
        complete = true;
        if (accept('-')) append('-');
        if (accept('0')) append('0');
        else if (!digits()) return false;
        if (accept('.')) {
            append('.');
            if (!digits()) return false;
        }
        if (peek() == 'E' || peek() == 'e') {
            append(get());
            if (peek() == '+' || peek() == '-') append(get());
            if (!digits()) return false;
        }
        text[length] = 0;
        return true;
    }

    int hexUnit()
    {
        int value = 0;
        for (unsigned i = 0; i < 4; ++i) {
            int c = get();
            value *= 16;
            if (c >= '0' && c <= '9') value += c - '0';
            else if (c >= 'A' && c <= 'F') value += c - 'A' + 10;
            else if (c >= 'a' && c <= 'f') value += c - 'a' + 10;
            else return -1;
        }
        return value;
    }

    bool escape()
    {
        int c = get();
        switch (c) {
        case '"': case '\\': case '/': append(c); return true;
        case 'n': append('\n'); return true;
        case 'r': append('\r'); return true;
        case 't': append('\t'); return true;
        case 'b': append('\b'); return true;
        case 'f': append('\f'); return true;
        case 'u':
            c = hexUnit();
            if (c < 0 || (c >= 0xdc00 && c <= 0xdfff)) return false;
            if (c >= 0xd800 && c <= 0xdbff) {
                if (!accept('\\') || !accept('u')) return false;
                int low = hexUnit();
                if (low < 0xdc00 || low > 0xdfff) return false;
            }
            append(c);
            return true;
        default: return false;
        }
    }

    bool utf8(int lead)
    {
        if (lead < 0xc2 || lead > 0xf4) return false;
        int first = peek();
        if ((lead == 0xe0 && first < 0xa0) || (lead == 0xed && first > 0x9f) ||
            (lead == 0xf0 && first < 0x90) || (lead == 0xf4 && first > 0x8f)) return false;
        int remaining = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
        while (remaining--) {
            int c = get();
            if (c < 0x80 || c > 0xbf) return false;
        }
        complete = false;
        return true;
    }

    bool stringBody()
    {
        length = 0;
        complete = true;
        for (;;) {
            int c = get();
            if (c < 0x20) return false;
            if (c == '"') { text[length] = 0; return true; }
            if (c == '\\') {
                if (!escape()) return false;
            } else if (c >= 128) {
                if (!utf8(c)) return false;
            } else append(c);
        }
    }
};
}
