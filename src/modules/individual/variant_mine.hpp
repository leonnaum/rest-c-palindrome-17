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

using JsonInput::append_utf8;
using JsonInput::decode_utf8;
using JsonInput::JsonReader;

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
