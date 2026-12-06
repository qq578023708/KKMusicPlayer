// Minimal JSON parser for the Kuwo plugin. Self-contained, C++11.
// Supports objects, arrays, strings (incl. \\uXXXX), numbers, booleans, null.
#ifndef MINI_JSON_H
#define MINI_JSON_H

#include <string>
#include <vector>
#include <map>
#include <cctype>

namespace mj {

struct Value {
    enum Type { Null, Bool, Number, String, Array, Object } type = Null;
    bool boolean = false;
    double number = 0;
    std::string str;
    std::vector<Value> arr;
    std::map<std::string, Value> obj;

    bool isNull() const { return type == Null; }
    bool has(const std::string &key) const {
        return type == Object && obj.find(key) != obj.end();
    }
    const Value *get(const std::string &key) const {
        if (type != Object) return nullptr;
        auto it = obj.find(key);
        return it == obj.end() ? nullptr : &it->second;
    }
    // String value or empty.
    std::string stringValue(const std::string &key) const {
        const Value *v = get(key);
        return (v && v->type == String) ? v->str : std::string();
    }
    std::string asString() const { return type == String ? str : std::string(); }
    int asInt() const {
        if (type == Number) return static_cast<int>(number);
        if (type == String) { try { return std::stoi(str); } catch (...) { return 0; } }
        return 0;
    }
};

class Parser {
public:
    explicit Parser(const std::string &text) : s(text) {}

    bool parse(Value &out) {
        skipWs();
        if (!parseValue(out)) return false;
        return true;
    }

private:
    const std::string &s;
    size_t pos = 0;

    void skipWs() {
        while (pos < s.size() && std::isspace(static_cast<unsigned char>(s[pos]))) ++pos;
    }
    bool eat(char c) {
        skipWs();
        if (pos < s.size() && s[pos] == c) { ++pos; return true; }
        return false;
    }
    static void appendUtf8(std::string &out, unsigned cp) {
        if (cp < 0x80) {
            out.push_back(static_cast<char>(cp));
        } else if (cp < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }
    static int hexVal(char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    }
    bool parseString(std::string &out) {
        skipWs();
        if (pos >= s.size() || s[pos] != '"') return false;
        ++pos;
        while (pos < s.size()) {
            char c = s[pos++];
            if (c == '"') return true;
            if (c == '\\') {
                if (pos >= s.size()) return false;
                char e = s[pos++];
                switch (e) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u': {
                        if (pos + 4 > s.size()) return false;
                        unsigned cp = 0;
                        for (int i = 0; i < 4; ++i) {
                            int h = hexVal(s[pos++]);
                            if (h < 0) return false;
                            cp = cp * 16 + static_cast<unsigned>(h);
                        }
                        // Surrogate pair.
                        if (cp >= 0xD800 && cp <= 0xDBFF && pos + 6 <= s.size() &&
                            s[pos] == '\\' && s[pos + 1] == 'u') {
                            unsigned lo = 0;
                            pos += 2;
                            bool ok = true;
                            for (int i = 0; i < 4; ++i) {
                                int h = hexVal(s[pos++]);
                                if (h < 0) { ok = false; break; }
                                lo = lo * 16 + static_cast<unsigned>(h);
                            }
                            if (ok && lo >= 0xDC00 && lo <= 0xDFFF)
                                cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        }
                        appendUtf8(out, cp);
                        break;
                    }
                    default: out.push_back(e); break;
                }
            } else {
                out.push_back(c);
            }
        }
        return false;
    }
    bool parseNumber(Value &v) {
        skipWs();
        size_t start = pos;
        if (pos < s.size() && (s[pos] == '-' || s[pos] == '+')) ++pos;
        bool digit = false;
        while (pos < s.size() && (std::isdigit(static_cast<unsigned char>(s[pos])) || s[pos] == '.' || s[pos] == 'e' || s[pos] == 'E' || s[pos] == '+' || s[pos] == '-')) {
            if (std::isdigit(static_cast<unsigned char>(s[pos]))) digit = true;
            ++pos;
        }
        if (!digit) return false;
        try { v.number = std::stod(s.substr(start, pos - start)); }
        catch (...) { return false; }
        v.type = Value::Number;
        return true;
    }
    bool parseValue(Value &v) {
        skipWs();
        if (pos >= s.size()) return false;
        char c = s[pos];
        if (c == '"') {
            v.type = Value::String;
            return parseString(v.str);
        }
        if (c == '{') {
            ++pos;
            v.type = Value::Object;
            skipWs();
            if (pos < s.size() && s[pos] == '}') { ++pos; return true; }
            while (pos < s.size()) {
                std::string key;
                if (!parseString(key)) return false;
                if (!eat(':')) return false;
                Value child;
                if (!parseValue(child)) return false;
                v.obj[key] = child;
                if (eat('}')) return true;
                if (!eat(',')) return false;
            }
            return false;
        }
        if (c == '[') {
            ++pos;
            v.type = Value::Array;
            skipWs();
            if (pos < s.size() && s[pos] == ']') { ++pos; return true; }
            while (pos < s.size()) {
                Value child;
                if (!parseValue(child)) return false;
                v.arr.push_back(child);
                if (eat(']')) return true;
                if (!eat(',')) return false;
            }
            return false;
        }
        if (c == 't' && s.compare(pos, 4, "true") == 0) {
            pos += 4; v.type = Value::Bool; v.boolean = true; return true;
        }
        if (c == 'f' && s.compare(pos, 5, "false") == 0) {
            pos += 5; v.type = Value::Bool; v.boolean = false; return true;
        }
        if (c == 'n' && s.compare(pos, 4, "null") == 0) {
            pos += 4; v.type = Value::Null; return true;
        }
        return parseNumber(v);
    }
};

} // namespace mj

#endif // MINI_JSON_H
