#pragma once
#include <string>
#include <map>
#include <vector>
#include <cctype>
struct Json {
    enum Type { NUL, BOOL, NUM, STR, ARR, OBJ } type = NUL;
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<Json> a;
    std::map<std::string, Json> o;
    static Json parse(const std::string& src) { size_t i = 0; return pv(src, i); }
    static void sk(const std::string& s, size_t& i) {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t')) i++;
    }
    static Json pv(const std::string& s, size_t& i) {
        sk(s, i); if (i >= s.size()) return {};
        char c = s[i];
        if (c == '{') return po(s, i);
        if (c == '[') return pa(s, i);
        if (c == '"') return ps(s, i);
        if (c == 't' || c == 'f') return pb(s, i);
        return pn(s, i);
    }
    static Json po(const std::string& s, size_t& i) {
        Json j; j.type = OBJ; i++; sk(s, i);
        if (s[i] == '}') { i++; return j; }
        while (i < s.size()) {
            sk(s, i); Json k = ps(s, i); sk(s, i);
            if (s[i] == ':') i++;
            j.o[k.s] = pv(s, i); sk(s, i);
            if (s[i] == ',') { i++; continue; }
            if (s[i] == '}') { i++; break; }
            break;
        }
        return j;
    }
    static Json pa(const std::string& s, size_t& i) {
        Json j; j.type = ARR; i++; sk(s, i);
        if (s[i] == ']') { i++; return j; }
        while (i < s.size()) {
            j.a.push_back(pv(s, i)); sk(s, i);
            if (s[i] == ',') { i++; continue; }
            if (s[i] == ']') { i++; break; }
            break;
        }
        return j;
    }
    static Json ps(const std::string& s, size_t& i) {
        Json j; j.type = STR; i++;
        std::string o;
        while (i < s.size() && s[i] != '"') {
            if (s[i] == '\\' && i + 1 < s.size()) {
                i++; char e = s[i];
                if (e == 'n') o += '\n';
                else if (e == 't') o += '\t';
                else if (e == 'r') o += '\r';
                else o += e;
            } else o += s[i];
            i++;
        }
        i++; j.s = o; return j;
    }
    static Json pb(const std::string& s, size_t& i) {
        Json j; j.type = BOOL;
        if (s.compare(i, 4, "true") == 0) { j.b = true; i += 4; }
        else { j.b = false; i += 5; }
        return j;
    }
    static Json pn(const std::string& s, size_t& i) {
        Json j; j.type = NUM; size_t st = i;
        while (i < s.size() && (isdigit(s[i]) || s[i] == '-' || s[i] == '.' ||
               s[i] == 'e' || s[i] == 'E' || s[i] == '+')) i++;
        j.n = std::stod(s.substr(st, i - st));
        return j;
    }
    std::string str(const std::string& k) const {
        auto it = o.find(k);
        return it != o.end() ? it->second.s : "";
    }
    bool has(const std::string& k) const { return o.find(k) != o.end(); }
};
