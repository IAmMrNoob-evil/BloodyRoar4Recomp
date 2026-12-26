/* Just enough JSON for MCP. */
#pragma once
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

struct Json
{
    enum class Kind { Null, Bool, Number, Text, List, Object } kind = Kind::Null;
    bool flag = false;
    double number = 0;
    std::string text;
    std::vector<Json> list;
    std::map<std::string, Json> object;

    Json() = default;
    Json(bool value) : kind(Kind::Bool), flag(value) {}
    Json(int value) : kind(Kind::Number), number(value) {}
    Json(double value) : kind(Kind::Number), number(value) {}
    Json(const char *value) : kind(Kind::Text), text(value) {}
    Json(std::string value) : kind(Kind::Text), text(std::move(value)) {}
    static Json array(std::vector<Json> all = {}) { Json one; one.kind = Kind::List, one.list = std::move(all); return one; }
    static Json dict(std::map<std::string, Json> all = {}) { Json one; one.kind = Kind::Object, one.object = std::move(all); return one; }

    bool has(const std::string &key) const { return object.count(key) != 0; }
    const Json &operator[](const std::string &key) const
    {
        static const Json none;
        const auto found = object.find(key);
        return found == object.end() ? none : found->second;
    }
    double num(double otherwise = 0) const { return kind == Kind::Number ? number : kind == Kind::Bool ? flag : kind == Kind::Text ? std::strtod(text.c_str(), nullptr) : otherwise; }
    int whole(int otherwise = 0) const { return static_cast<int>(num(otherwise)); }
    std::string str(const std::string &otherwise = {}) const { return kind == Kind::Text ? text : otherwise; }
    /* 0x1234, as text or as a number */
    uint32_t address() const { return kind == Kind::Text ? static_cast<uint32_t>(std::strtoul(text.c_str(), nullptr, 0)) : static_cast<uint32_t>(num()); }

    std::string dump() const
    {
        std::string out;
        write(out);
        return out;
    }

    static Json parse(const std::string &from)
    {
        size_t at = 0;
        Json one = read(from, at, 0);
        space(from, at);
        if (at != from.size())
            throw std::runtime_error("text after the JSON");
        return one;
    }

private:
    static void quote(std::string &out, const std::string &text)
    {
        out += '"';
        for (const char one : text)
            if (one == '"' || one == '\\')
                out += '\\', out += one;
            else if (static_cast<unsigned char>(one) < 32)
            {
                char code[8];
                std::snprintf(code, sizeof code, "\\u%04x", one);
                out += code;
            }
            else
                out += one;
        out += '"';
    }
    void write(std::string &out) const
    {
        switch (kind)
        {
        case Kind::Null: out += "null"; break;
        case Kind::Bool: out += flag ? "true" : "false"; break;
        case Kind::Number:
        {
            char digits[40];
            std::snprintf(digits, sizeof digits, number == std::floor(number) && std::abs(number) < 1e15 ? "%.0f" : "%.7g", number);
            out += std::isfinite(number) ? digits : "null";
            break;
        }
        case Kind::Text: quote(out, text); break;
        case Kind::List:
            out += '[';
            for (size_t i = 0; i < list.size(); ++i)
                out += i ? "," : "", list[i].write(out);
            out += ']';
            break;
        case Kind::Object:
        {
            out += '{';
            bool first = true;
            for (const auto &[key, value] : object)
                out += first ? "" : ",", first = false, quote(out, key), out += ':', value.write(out);
            out += '}';
        }
        }
    }
    static void space(const std::string &from, size_t &at)
    {
        while (at < from.size() && std::isspace(static_cast<unsigned char>(from[at])))
            ++at;
    }
    static char need(const std::string &from, size_t at)
    {
        if (at >= from.size())
            throw std::runtime_error("the JSON ends too early");
        return from[at];
    }
    static std::string readText(const std::string &from, size_t &at)
    {
        std::string out;
        for (++at; need(from, at) != '"'; ++at)
        {
            if (from[at] != '\\')
            {
                out += from[at];
                continue;
            }
            const char kind = need(from, ++at);
            if (kind != 'u')
            {
                out += kind == 'n' ? '\n' : kind == 't' ? '\t' : kind == 'r' ? '\r' : kind == 'b' ? '\b' : kind == 'f' ? '\f' : kind;
                continue;
            }
            need(from, at + 4);
            const unsigned code = std::strtoul(from.substr(at + 1, 4).c_str(), nullptr, 16);
            at += 4;
            if (code < 0x80)
                out += static_cast<char>(code);
            else if (code < 0x800)
                out += static_cast<char>(0xC0 | code >> 6), out += static_cast<char>(0x80 | (code & 63));
            else
                out += static_cast<char>(0xE0 | code >> 12), out += static_cast<char>(0x80 | (code >> 6 & 63)), out += static_cast<char>(0x80 | (code & 63));
        }
        ++at;
        return out;
    }
    static Json read(const std::string &from, size_t &at, int depth)
    {
        if (depth > 32)
            throw std::runtime_error("the JSON is too deep");
        space(from, at);
        const char first = need(from, at);
        if (first == '"')
            return Json(readText(from, at));
        if (first == '{' || first == '[')
        {
            const char last = first == '{' ? '}' : ']';
            Json one = first == '{' ? dict() : array();
            for (++at, space(from, at); need(from, at) != last; space(from, at))
            {
                std::string key;
                if (first == '{')
                {
                    if (need(from, at) != '"')
                        throw std::runtime_error("a name is missing in the JSON");
                    key = readText(from, at);
                    space(from, at);
                    if (need(from, at++) != ':')
                        throw std::runtime_error("a : is missing in the JSON");
                }
                Json value = read(from, at, depth + 1);
                if (first == '{')
                    one.object[key] = std::move(value);
                else
                    one.list.push_back(std::move(value));
                space(from, at);
                if (need(from, at) == ',')
                    ++at;
                else if (from[at] != last)
                    throw std::runtime_error("a , is missing in the JSON");
            }
            ++at;
            return one;
        }
        for (const auto &[word, value] : {std::pair{"true", Json(true)}, {"false", Json(false)}, {"null", Json()}})
            if (from.compare(at, std::string(word).size(), word) == 0)
                return at += std::string(word).size(), value;
        char *end = nullptr;
        const double number = std::strtod(from.c_str() + at, &end);
        if (end == from.c_str() + at)
            throw std::runtime_error("the JSON has something unknown in it");
        at = static_cast<size_t>(end - from.c_str());
        return Json(number);
    }
};
