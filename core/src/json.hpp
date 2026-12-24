// A small JSON value: enough for engine files, commands and state.
#pragma once
#include <map>
#include <string>
#include <vector>

namespace rl {
struct Json {
  enum Type { Null, Bool, Num, Str, Arr, Obj } type = Null;
  double num = 0;
  bool b = false;
  std::string str;
  std::vector<Json> arr;
  std::vector<std::pair<std::string, Json>> obj;  // keeps file order

  Json() = default;
  Json(double v) : type(Num), num(v) {}
  Json(int v) : type(Num), num(v) {}
  Json(bool v) : type(Bool), b(v) {}
  Json(const char* s) : type(Str), str(s) {}
  Json(std::string s) : type(Str), str(std::move(s)) {}
  static Json array() { Json j; j.type = Arr; return j; }
  static Json object() { Json j; j.type = Obj; return j; }
  template <class C> static Json list(const C& c) { Json j = array(); for (auto& v : c) j.arr.emplace_back(v); return j; }

  const Json* find(const std::string& k) const;
  const Json& at(const std::string& k) const;  // throws std::runtime_error naming the key
  double get(const std::string& k, double def) const;
  std::string get(const std::string& k, const char* def) const;
  std::vector<double> numbers() const;
  Json& set(const std::string& k, Json v);
  std::string dump() const;
  static Json parse(const std::string& text);  // throws std::runtime_error
};
std::string read_file(const std::string& path);  // throws std::runtime_error
}  // namespace rl
