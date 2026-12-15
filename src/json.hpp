#pragma once
// ============================================================================
// Сборка JSON-ответов.
//
// Две вещи:
//   1. jesc()  — экранирует строку, чтобы она безопасно вставилась в JSON.
//   2. JObj    — «умный» конструктор объекта: сам ставит запятые между
//                полями, сам оборачивает строки в кавычки.
//
// Пример:
//     JObj o;
//     o.str("name", "Alice");
//     o.int_("age", 30);
//     o.num("score", 4.5);
//     return o.str();  // {"name":"Alice","age":30,"score":4.5}
// ============================================================================

#include <string>
#include <sstream>
#include <map>
#include <stdexcept>
#include <cstdint>

// ---------------------------------------------------------------------------
// Экранирование строки для JSON.
//
// JSON требует экранировать: " \ \n \r \t
// Остальные управляющие символы экранируются как Unicode-последовательности.
// ---------------------------------------------------------------------------
inline std::string jesc(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8); // грубая оценка, чтобы избежать реаллокаций
    for (char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    const char* hex = "0123456789abcdef";
                    unsigned char value = static_cast<unsigned char>(c);
                    out += "\\u00";
                    out += hex[value >> 4]; out += hex[value & 15];
                } else out += c;
                break;
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// Сборщик JSON-объекта.
//
// Использование:
//     JObj o;
//     o.str("error", "not found");   // строка →  "error":"not found"
//     o.num("price", 19.99);         // число →   "price":19.99
//     o.int_("count", 5);            // целое →   "count":5
//     o.raw("data", "[1,2,3]");      // вставить как есть (уже готовый JSON)
//
// Пустое значение в raw() превращается в null — удобно для необязательных
// полей (например, mode может отсутствовать).
// ---------------------------------------------------------------------------
struct JObj {
    std::string body;   // накапливаемое содержимое без внешних фигурных скобок

    // Ставит запятую между полями, если это не первое поле.
    void sep() { if (!body.empty()) body += ','; }

    // Строковое поле (значение экранируется).
    void str(const std::string& k, const std::string& v) {
        sep();
        body += "\"" + k + "\":\"" + jesc(v) + "\"";
    }

    // Дробное число. std::stringstream сам подберёт точность.
    void num(const std::string& k, double v) {
        sep();
        std::stringstream ss;
        ss << v;
        body += "\"" + k + "\":" + ss.str();
    }

    // Целое число (в т.ч. long long — для id, счётчиков).
    void int_(const std::string& k, long long v) {
        sep();
        body += "\"" + k + "\":" + std::to_string(v);
    }

    // Вставить готовый JSON как есть. Пустая строка → null.
    void raw(const std::string& k, const std::string& v) {
        sep();
        body += "\"" + k + "\":" + (v.empty() ? "null" : v);
    }

    // Явный null (когда нужно «поле есть, но пустое»).
    void null_(const std::string& k) {
        sep();
        body += "\"" + k + "\":null";
    }

    // Итоговая строка с фигурными скобками.
    std::string str() const { return "{" + body + "}"; }
};

// ---------------------------------------------------------------------------
// Хелпер для сборки массива из уже готовых элементов.
//
// Пример:
//     JArray a;
//     a.add(o1.str());
//     a.add(o2.str());
//     return a.str();  // [{...},{...}]
// ---------------------------------------------------------------------------
struct JArr {
    std::string body;

    void add(const std::string& element) {
        if (!body.empty()) body += ',';
        body += element;
    }

    std::string str() const { return "[" + body + "]"; }
};
// Strict UTF-8 / JSON input shared by authentication and the individual module.
namespace JsonInput {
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

// Read the complete flat JSON object and require string field values.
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


inline std::string get(const std::map<std::string,std::string>& fields,
                       const std::string& key) {
    auto it = fields.find(key);
    return it == fields.end() ? "" : it->second;
}
} // namespace JsonInput
