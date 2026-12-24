#include "json.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace rl {
const Json* Json::find(const std::string& k) const {
  for (auto& kv : obj) if (kv.first == k) return &kv.second;
  return nullptr;
}
const Json& Json::at(const std::string& k) const {
  if (auto* j = find(k)) return *j;
  throw std::runtime_error("missing key: " + k);
}
double Json::get(const std::string& k, double def) const { auto* j = find(k); return j && j->type == Num ? j->num : def; }
std::string Json::get(const std::string& k, const char* def) const { auto* j = find(k); return j && j->type == Str ? j->str : def; }
std::vector<double> Json::numbers() const { std::vector<double> v; for (auto& a : arr) v.push_back(a.num); return v; }
Json& Json::set(const std::string& k, Json v) {
  type = Obj;
  for (auto& kv : obj) if (kv.first == k) { kv.second = std::move(v); return *this; }
  obj.emplace_back(k, std::move(v));
  return *this;
}

static void quote(std::string& o, const std::string& s) {
  o += '"';
  for (unsigned char c : s) {
    if (c == '"' || c == '\\') { o += '\\'; o += char(c); }
    else if (c == '\n') o += "\\n";
    else if (c < 32) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
    else o += char(c);
  }
  o += '"';
}
static void write(std::string& o, const Json& j) {
  char b[40];
  switch (j.type) {
    case Json::Null: o += "null"; break;
    case Json::Bool: o += j.b ? "true" : "false"; break;
    case Json::Num:
      if (!std::isfinite(j.num)) { o += "null"; break; }
      if (j.num == std::floor(j.num) && std::fabs(j.num) < 1e15) snprintf(b, sizeof b, "%.0f", j.num);
      else snprintf(b, sizeof b, "%.17g", j.num);
      o += b; break;
    case Json::Str: quote(o, j.str); break;
    case Json::Arr:
      o += '[';
      for (size_t i = 0; i < j.arr.size(); i++) { if (i) o += ','; write(o, j.arr[i]); }
      o += ']'; break;
    case Json::Obj:
      o += '{';
      for (size_t i = 0; i < j.obj.size(); i++) { if (i) o += ','; quote(o, j.obj[i].first); o += ':'; write(o, j.obj[i].second); }
      o += '}'; break;
  }
}
std::string Json::dump() const { std::string o; write(o, *this); return o; }

namespace {
struct Parser {
  const char* p; const char* end; int depth = 0;
  [[noreturn]] void fail(const char* m) { throw std::runtime_error(std::string("JSON: ") + m); }
  void ws() { while (p < end && strchr(" \t\r\n", *p) && *p) p++; }
  bool eat(char c) { ws(); if (p < end && *p == c) { p++; return true; } return false; }
  std::string string() {
    if (!eat('"')) fail("expected a string");
    std::string s;
    while (p < end && *p != '"') {
      if (*p == '\\') {
        if (++p >= end) fail("bad escape");
        char c = *p++;
        if (c == 'n') s += '\n'; else if (c == 't') s += '\t';
        else if (c == 'u') {
          if (end - p < 4) fail("bad escape");
          unsigned v = unsigned(strtoul(std::string(p, 4).c_str(), nullptr, 16)); p += 4;
          if (v < 0x80) s += char(v);
          else if (v < 0x800) { s += char(0xC0 | (v >> 6)); s += char(0x80 | (v & 63)); }
          else { s += char(0xE0 | (v >> 12)); s += char(0x80 | ((v >> 6) & 63)); s += char(0x80 | (v & 63)); }
        } else s += c;
      } else s += *p++;
    }
    if (p >= end) fail("unterminated string");
    p++;
    return s;
  }
  Json value() {
    if (++depth > 64) fail("nested too deeply");
    ws();
    if (p >= end) fail("unexpected end");
    Json j;
    if (*p == '{') {
      p++; j.type = Json::Obj;
      if (!eat('}')) do { std::string k = string(); if (!eat(':')) fail("expected ':'"); j.obj.emplace_back(k, value()); } while (eat(',') || (eat('}') ? false : (fail("expected '}'"), false)));
    } else if (*p == '[') {
      p++; j.type = Json::Arr;
      if (!eat(']')) do j.arr.push_back(value()); while (eat(',') || (eat(']') ? false : (fail("expected ']'"), false)));
    } else if (*p == '"') { j = Json(string()); }
    else if (end - p >= 4 && !strncmp(p, "true", 4)) { p += 4; j = Json(true); }
    else if (end - p >= 5 && !strncmp(p, "false", 5)) { p += 5; j = Json(false); }
    else if (end - p >= 4 && !strncmp(p, "null", 4)) p += 4;
    else { char* e; double v = strtod(p, &e); if (e == p) fail("unexpected character"); p = e; j = Json(v); }
    depth--;
    return j;
  }
};
}  // namespace
Json Json::parse(const std::string& t) {
  Parser q{t.c_str(), t.c_str() + t.size()};
  Json j = q.value();
  q.ws();
  if (q.p != q.end) q.fail("text after the value");
  return j;
}
std::string read_file(const std::string& path) {
  FILE* f = fopen(path.c_str(), "rb");
  if (!f) throw std::runtime_error("cannot open " + path);
  std::string s; char b[65536]; size_t n;
  while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n);
  fclose(f);
  return s;
}
}  // namespace rl
