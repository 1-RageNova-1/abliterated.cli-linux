#pragma once
#include <string>
#include <vector>
#include <map>
#include <cstdint>

namespace json {

struct Value {
    enum Type { Null, Bool, Number, String, Array, Object };
    Type type = Null;
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<Value> arr;
    std::map<std::string, Value> obj;

    bool IsNull() const { return type == Null; }
    bool IsString() const { return type == String; }
    bool IsNumber() const { return type == Number; }
    bool IsBool() const { return type == Bool; }
    bool IsArray() const { return type == Array; }
    bool IsObject() const { return type == Object; }

    const std::string& Str() const { static std::string empty; return type == String ? s : empty; }
    double Num(double def = 0) const { return type == Number ? n : def; }
    bool BoolVal(bool def = false) const { return type == Bool ? b : def; }

    const Value& operator[](const char* key) const {
        static Value null;
        if (type != Object) return null;
        auto it = obj.find(key);
        return it == obj.end() ? null : it->second;
    }
    const Value& operator[](const std::string& key) const { return (*this)[key.c_str()]; }
};

bool Parse(const std::string& text, Value& out);
void Write(const Value& v, std::string& out);

}
