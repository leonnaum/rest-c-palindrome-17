#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
#include "../../json.hpp"

namespace TaskVariant {
struct Input {
    std::string text;
    std::string language;
    std::string parse_error;
};
struct Output {
    bool palindrome;
    std::size_t length;
    std::string processed;
};

inline void append_utf8(std::string& result, char32_t ch) {
    if (ch <= 0x7f) result += static_cast<char>(ch);
    else if (ch <= 0x7ff) {
        result += static_cast<char>(0xc0 | (ch >> 6));
        result += static_cast<char>(0x80 | (ch & 63));
    } else if (ch <= 0xffff) {
        result += static_cast<char>(0xe0 | (ch >> 12));
        result += static_cast<char>(0x80 | ((ch >> 6) & 63));
        result += static_cast<char>(0x80 | (ch & 63));
    } else {
        result += static_cast<char>(0xf0 | (ch >> 18));
        result += static_cast<char>(0x80 | ((ch >> 12) & 63));
        result += static_cast<char>(0x80 | ((ch >> 6) & 63));
        result += static_cast<char>(0x80 | (ch & 63));
    }
}

inline std::u32string decode_utf8(const std::string& text) {
    std::u32string result;
    for (std::size_t i = 0; i < text.size();) {
        unsigned char first = static_cast<unsigned char>(text[i++]);
        char32_t ch = first;
        int extra = 0;
        char32_t minimum = 0;
        if (first >= 0xc2 && first <= 0xdf) { extra = 1; ch &= 31; minimum = 0x80; }
        else if (first >= 0xe0 && first <= 0xef) { extra = 2; ch &= 15; minimum = 0x800; }
        else if (first >= 0xf0 && first <= 0xf4) { extra = 3; ch &= 7; minimum = 0x10000; }
        else if (first > 0x7f) throw std::runtime_error("Invalid UTF-8");
        for (int j = 0; j < extra; ++j) {
            if (i == text.size()) throw std::runtime_error("Truncated UTF-8");
            unsigned char next = static_cast<unsigned char>(text[i++]);
            if ((next & 0xc0) != 0x80) throw std::runtime_error("Invalid UTF-8 continuation");
            ch = (ch << 6) | (next & 63);
        }
        if (ch < minimum || ch > 0x10ffff || (ch >= 0xd800 && ch <= 0xdfff))
            throw std::runtime_error("Invalid Unicode scalar");
        result += ch;
    }
    return result;
}

// The module accepts a flat JSON object containing exactly two string fields.
class JsonReader {
    const std::string& body;
    std::size_t pos = 0;
    void spaces() {
        while (pos < body.size() && (body[pos] == ' ' || body[pos] == '\n' ||
               body[pos] == '\r' || body[pos] == '\t')) ++pos;
    }
    void expect(char c) {
        spaces();
        if (pos == body.size() || body[pos++] != c) throw std::runtime_error("Invalid JSON");
    }
    char32_t hex4() {
        char32_t value = 0;
        for (int i = 0; i < 4; ++i) {
            if (pos == body.size()) throw std::runtime_error("Incomplete Unicode escape");
            char c = body[pos++];
            int digit = c >= '0' && c <= '9' ? c-'0' :
                        c >= 'a' && c <= 'f' ? c-'a'+10 :
                        c >= 'A' && c <= 'F' ? c-'A'+10 : -1;
            if (digit < 0) throw std::runtime_error("Invalid Unicode escape");
            value = value * 16 + digit;
        }
        return value;
    }
    std::string string_value() {
        expect('"');
        std::string result;
        while (pos < body.size()) {
            unsigned char c = static_cast<unsigned char>(body[pos++]);
            if (c == '"') { decode_utf8(result); return result; }
            if (c < 32) throw std::runtime_error("Unescaped control character");
            if (c != '\\') { result += static_cast<char>(c); continue; }
            if (pos == body.size()) throw std::runtime_error("Incomplete escape");
            char escape = body[pos++];
            switch (escape) {
                case '"': case '\\': case '/': result += escape; break;
                case 'n': result += '\n'; break;
                case 'r': result += '\r'; break;
                case 't': result += '\t'; break;
                case 'b': result += '\b'; break;
                case 'f': result += '\f'; break;
                case 'u': {
                    char32_t ch = hex4();
                    if (ch >= 0xd800 && ch <= 0xdbff) {
                        if (pos + 2 > body.size() || body[pos++] != '\\' || body[pos++] != 'u')
                            throw std::runtime_error("Missing low surrogate");
                        char32_t low = hex4();
                        if (low < 0xdc00 || low > 0xdfff) throw std::runtime_error("Invalid low surrogate");
                        ch = 0x10000 + ((ch - 0xd800) << 10) + low - 0xdc00;
                    } else if (ch >= 0xdc00 && ch <= 0xdfff) throw std::runtime_error("Unexpected surrogate");
                    append_utf8(result, ch);
                    break;
                }
                default: throw std::runtime_error("Unknown JSON escape");
            }
        }
        throw std::runtime_error("Unclosed string");
    }
public:
    explicit JsonReader(const std::string& source) : body(source) {}
    std::map<std::string, std::string> object() {
        expect('{');
        spaces();
        std::map<std::string, std::string> fields;
        if (pos < body.size() && body[pos] == '}') ++pos;
        else for (;;) {
            std::string key = string_value();
            expect(':');
            std::string value = string_value();
            if (!fields.emplace(key, value).second) throw std::runtime_error("Duplicate field");
            spaces();
            if (pos < body.size() && body[pos] == '}') { ++pos; break; }
            expect(',');
        }
        spaces();
        if (pos != body.size()) throw std::runtime_error("Trailing JSON data");
        return fields;
    }
};

inline Input parse(const std::string& body) {
    Input in{};
    try {
        auto fields = JsonReader(body).object();
        if (fields.size() != 2 || !fields.count("text") || !fields.count("language"))
            throw std::runtime_error("Expected string fields text and language");
        in.text = fields.at("text");
        in.language = fields.at("language");
    } catch (const std::exception& error) { in.parse_error = error.what(); }
    return in;
}
inline bool separator(char32_t ch) {
    return ch <= 0x20 || ch == 0xa0 || ch == 0x3000 ||
           (ch >= 0x2000 && ch <= 0x206f) ||
           (ch >= 0x21 && ch <= 0x2f) || (ch >= 0x3a && ch <= 0x40) ||
           (ch >= 0x5b && ch <= 0x60) || (ch >= 0x7b && ch <= 0x7e) ||
           ch == 0xab || ch == 0xbb;
}
inline std::u32string normalize(const std::u32string& source, const std::string& language) {
    std::u32string result;
    for (char32_t ch : source) {
        if (separator(ch)) continue;
        if (ch >= U'A' && ch <= U'Z') ch += 32;
        if (ch >= U'А' && ch <= U'Я') ch += 32;
        if (ch == U'Ё') ch = U'ё';
        bool english = ch >= U'a' && ch <= U'z';
        bool russian = (ch >= U'а' && ch <= U'я') || ch == U'ё';
        bool digit = ch >= U'0' && ch <= U'9';
        if (!(english || russian || digit)) throw std::runtime_error("Unsupported character");
        if ((language == "русский" && english) || (language == "английский" && russian))
            throw std::runtime_error("Character does not match language");
        result += ch;
    }
    return result;
}
inline std::string validate(const Input& in) {
    if (!in.parse_error.empty()) return in.parse_error;
    if (in.language != "русский" && in.language != "английский" && in.language != "авто")
        return "Unknown language";
    try {
        auto source = decode_utf8(in.text);
        if (source.empty() || source.size() > 1000) return "Text length must be 1..1000 characters";
        if (normalize(source, in.language).empty()) return "Text has no letters or digits";
    } catch (const std::exception& error) { return error.what(); }
    return "";
}
inline Output calculate(const Input& in) {
    auto text = normalize(decode_utf8(in.text), in.language);
    std::u32string reversed(text.rbegin(), text.rend());
    Output out{text == reversed, text.size(), ""};
    for (char32_t ch : text) append_utf8(out.processed, ch);
    return out;
}
inline std::string to_json(const Output& out) {
    JObj obj;
    obj.raw("palindrome", out.palindrome ? "true" : "false");
    obj.int_("length", static_cast<long long>(out.length));
    obj.str("processed_text", out.processed);
    return obj.str();
}
} // namespace TaskVariant
