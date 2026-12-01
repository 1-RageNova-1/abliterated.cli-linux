#include "json.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace json {

static void skip(const char*& p) {
    while (*p && isspace((unsigned char)*p)) ++p;
}

static bool parse_string(const char*& p, std::string& out) {
    if (*p != '"') return false;
    ++p;
    out.clear();
    while (*p && *p != '"') {
        if (*p == '\\' && p[1]) {
            ++p;
            switch (*p) {
                case '"': case '\\': case '/': out += *p; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u':
                    for (int i = 0; i < 4 && p[1] && isxdigit((unsigned char)p[1]); ++i) ++p;
                    out += '?';
                    break;
                default: out += *p; break;
            }
            ++p;
        } else {
            out += *p++;
        }
    }
    if (*p == '"') ++p;
    return true;
}

static bool parse_value(const char*& p, Value& v);

static bool parse_array(const char*& p, Value& v) {
    if (*p != '[') return false;
    ++p;
    v.type = Value::Array;
    skip(p);
    if (*p == ']') { ++p; return true; }
    while (*p) {
        Value item;
        if (!parse_value(p, item)) return false;
        v.arr.push_back(std::move(item));
        skip(p);
        if (*p == ',') { ++p; skip(p); continue; }
        if (*p == ']') { ++p; return true; }
        return false;
    }
    return false;
}

static bool parse_object(const char*& p, Value& v) {
    if (*p != '{') return false;
    ++p;
    v.type = Value::Object;
    skip(p);
    if (*p == '}') { ++p; return true; }
    while (*p) {
        std::string key;
        if (!parse_string(p, key)) return false;
        skip(p);
        if (*p != ':') return false;
        ++p;
        skip(p);
        Value item;
        if (!parse_value(p, item)) return false;
        v.obj[key] = std::move(item);
        skip(p);
        if (*p == ',') { ++p; skip(p); continue; }
        if (*p == '}') { ++p; return true; }
        return false;
    }
    return false;
}

static bool parse_value(const char*& p, Value& v) {
    skip(p);
    if (*p == '"') {
        v.type = Value::String;
        return parse_string(p, v.s);
    }
    if (*p == '{') return parse_object(p, v);
    if (*p == '[') return parse_array(p, v);
    if (strncmp(p, "true", 4) == 0) { v.type = Value::Bool; v.b = true; p += 4; return true; }
    if (strncmp(p, "false", 5) == 0) { v.type = Value::Bool; v.b = false; p += 5; return true; }
    if (strncmp(p, "null", 4) == 0) { v.type = Value::Null; p += 4; return true; }
    char* end = nullptr;
    double n = strtod(p, &end);
    if (end != p) {
        v.type = Value::Number;
        v.n = n;
        p = end;
        return true;
    }
    return false;
}

bool Parse(const std::string& text, Value& out) {
    const char* p = text.c_str();
    out = Value{};
    return parse_value(p, out);
}

static void write_str(const std::string& s, std::string& out) {
    out += '"';
    for (char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if ((unsigned char)c < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", (unsigned char)c);
                    out += buf;
                } else out += c;
        }
    }
    out += '"';
}

void Write(const Value& v, std::string& out) {
    switch (v.type) {
        case Value::Null: out += "null"; break;
        case Value::Bool: out += v.b ? "true" : "false"; break;
        case Value::Number: {
            char buf[64];
            snprintf(buf, sizeof(buf), "%.17g", v.n);
            out += buf;
            break;
        }
        case Value::String: write_str(v.s, out); break;
        case Value::Array: {
            out += '[';
            for (size_t i = 0; i < v.arr.size(); ++i) {
                if (i) out += ',';
                Write(v.arr[i], out);
            }
            out += ']';
            break;
        }
        case Value::Object: {
            out += '{';
            bool first = true;
            for (const auto& kv : v.obj) {
                if (!first) out += ',';
                first = false;
                write_str(kv.first, out);
                out += ':';
                Write(kv.second, out);
            }
            out += '}';
            break;
        }
    }
}

}
