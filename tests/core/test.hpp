// The smallest test library that prints what check.sh needs:
// one line per test with the measured value and the limit.
#pragma once
#include <functional>
#include <string>
#include <vector>

constexpr int R(int k) { return 100 + k; }  // the rotary stages, R0 to R4
struct TestReg { TestReg(int stage, bool is_long, const char* name, void (*fn)()); };
#define RL_CAT2(a, b) a##b
#define RL_CAT(a, b) RL_CAT2(a, b)
#define TEST_IMPL(stage, is_long, name, id)                      \
  static void RL_CAT(test_fn_, id)();                            \
  static TestReg RL_CAT(test_reg_, id)(stage, is_long, name, RL_CAT(test_fn_, id)); \
  static void RL_CAT(test_fn_, id)()
#define TEST(stage, name) TEST_IMPL(stage, false, name, __COUNTER__)
#define TEST_LONG(stage, name) TEST_IMPL(stage, true, name, __COUNTER__)

// Each prints one PASS or FAIL line. A test with no check at all is a failure.
void check_max(const std::string& what, double value, double limit, const char* unit = "");
void check_min(const std::string& what, double value, double limit, const char* unit = "");
void check_range(const std::string& what, double value, double lo, double hi, const char* unit = "");
void check_true(const std::string& what, bool ok);
void note(const char* fmt, ...) __attribute__((format(printf, 1, 2)));  // extra numbers, not a check
std::string root_path(const std::string& rel);
struct Csv {
  std::vector<std::string> cols;
  std::vector<std::vector<std::string>> rows;
  double num(size_t r, const std::string& c) const;
  const std::string& str(size_t r, const std::string& c) const;
};
Csv read_csv(const std::string& rel);  // comes from revlab-pack/reference, or revlab-rotary/reference for rotary_*
