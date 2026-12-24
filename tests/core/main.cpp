#include "test.hpp"
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <stdexcept>
#include "json.hpp"

namespace {
struct Entry { int stage; bool is_long; const char* name; void (*fn)(); };
std::vector<Entry>& entries() { static std::vector<Entry> e; return e; }
const char* current = "";
int passed = 0, failed = 0;
void line(bool ok, const std::string& what, const std::string& detail) {
  printf("  %s  %s: %s%s%s\n", ok ? "PASS" : "FAIL", current, what.c_str(), detail.empty() ? "" : "  ", detail.c_str());
  fflush(stdout);
  (ok ? passed : failed)++;
}
std::string f(const char* fmt, ...) { char b[256]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a); return b; }
}  // namespace

TestReg::TestReg(int s, bool l, const char* n, void (*fn)()) { entries().push_back({s, l, n, fn}); }
void check_max(const std::string& w, double v, double lim, const char* u) { line(v <= lim, w, f("measured %.6g%s, limit <= %.6g%s", v, u, lim, u)); }
void check_min(const std::string& w, double v, double lim, const char* u) { line(v >= lim, w, f("measured %.6g%s, limit >= %.6g%s", v, u, lim, u)); }
void check_range(const std::string& w, double v, double lo, double hi, const char* u) { line(v >= lo && v <= hi, w, f("measured %.6g%s, limit %.6g to %.6g%s", v, u, lo, hi, u)); }
void check_true(const std::string& w, bool ok) { line(ok, w, ok ? "measured yes, limit yes" : "measured no, limit yes"); }
void note(const char* fmt, ...) { printf("        "); va_list a; va_start(a, fmt); vprintf(fmt, a); va_end(a); printf("\n"); fflush(stdout); }
std::string root_path(const std::string& rel) { return std::string(REVLAB_ROOT) + "/" + rel; }

double Csv::num(size_t r, const std::string& c) const { return strtod(str(r, c).c_str(), nullptr); }
const std::string& Csv::str(size_t r, const std::string& c) const {
  for (size_t i = 0; i < cols.size(); i++) if (cols[i] == c) return rows.at(r).at(i);
  throw std::runtime_error("no column " + c);
}
Csv read_csv(const std::string& rel) {
  std::istringstream in(rl::read_file(root_path((rel.rfind("rotary_", 0) == 0 ? "revlab-rotary/reference/" : "revlab-pack/reference/") + rel)));
  Csv t; std::string l; bool first = true;
  while (std::getline(in, l)) {
    while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
    if (l.empty()) continue;
    std::vector<std::string> v; std::string c; std::istringstream ls(l);
    while (std::getline(ls, c, ',')) v.push_back(c);
    if (first) t.cols = v; else t.rows.push_back(v);
    first = false;
  }
  if (t.rows.empty()) throw std::runtime_error("empty reference file " + rel);
  return t;
}

// usage: revlab-tests <stage, 0 to 13 or R0 to R4> [--long] [--only text]
int main(int argc, char** argv) {
  int stage = argc > 1 ? (argv[1][0] == 'R' ? R(atoi(argv[1] + 1)) : atoi(argv[1])) : -1;
  bool run_long = false; const char* only = nullptr;
  for (int i = 2; i < argc; i++) { if (!strcmp(argv[i], "--long")) run_long = true; if (!strcmp(argv[i], "--only") && i + 1 < argc) only = argv[++i]; }
  int ran = 0;
  for (auto& e : entries()) {
    if (e.stage != stage || (only && !strstr(e.name, only))) continue;
    if (e.is_long && !run_long) { printf("  SKIP  %s: needs --long\n", e.name); continue; }
    current = e.name; ran++;
    const int before = passed + failed;
    const auto t0 = std::chrono::steady_clock::now();
    try { e.fn(); } catch (const std::exception& x) { line(false, std::string("threw: ") + x.what(), ""); }
    if (passed + failed == before) line(false, "made no check", "");
    note("%s took %.1f s", e.name, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
  }
  if (!ran) return 2;
  return failed ? 1 : 0;
}
