// Solve in the background: every speed on a few threads, then the zones of every chamber and the fields of one of them.
#pragma once
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include "field_metal.hpp"
#include "live.hpp"

namespace rl {
struct Field {                                   // the solved fields of one chamber, and their ranges over the cycle
  GasField gas; MetalField metal;
  float T_top = 0, p_low = 0, p_top = 0, v_top = 0, stress_top = 0;  // K, Pa, Pa, m/s, Pa
};
struct Solution {                                // what is known so far; never changed once handed out
  std::string code;
  EngineSpec spec;
  double ambient_K = 298.15;                     // of the air outside
  std::vector<EngineReport> curve;               // by rising speed
  bool complete = false;                         // all speeds are done
  double field_rpm = 0;                          // where zones and fields are taken: peak power, full throttle
  std::shared_ptr<const ZoneCycle> zones;
  std::map<int, std::shared_ptr<const Field>> field;  // by chamber
  const EngineReport& best_power() const; const EngineReport& best_torque() const;
};
class SolveJob {
 public:
  using Say = std::function<void(const std::string&, bool bad)>;  // a line for the log, from any thread
  struct Order { EngineSpec spec; std::string code; std::shared_ptr<const Tables> tables; std::vector<double> ring_mm2, seal_wear; double ambient_K = 298.15; bool cooked = false; int chamber = 0; std::shared_ptr<const Solution> known; int threads = 4; };  // known: a complete solution of the same engine, so only fields are missing
  explicit SolveJob(Say say) : say_(std::move(say)) {}
  ~SolveJob() { stop(); }
  void start(Order o);
  void stop();                                   // and waits, a few hundredths of a second
  bool busy() const { return busy_.load(); }
  void only_curve() { only_curve_ = true; if (fields_) stop_ = true; }  // the model has changed: nobody will look at its fields
  std::shared_ptr<const Solution> now() const { std::lock_guard<std::mutex> l(m_); return now_; }
  std::string status() const;                    // "Solving, 4500 rpm", "Solving fields, 40%", or why it could not
  bool failed() const { std::lock_guard<std::mutex> l(m_); return !error_.empty(); }
  static std::vector<double> speeds(const EngineSpec& s);
 private:
  void run(Order o);
  void put(std::shared_ptr<const Solution> s) { std::lock_guard<std::mutex> l(m_); now_ = std::move(s); }
  Say say_;
  std::thread thread_;
  std::atomic<bool> busy_{false}, stop_{false}, fields_{false}, only_curve_{false};
  std::atomic<double> rpm_{0}, done_{0};
  mutable std::mutex m_;
  std::shared_ptr<const Solution> now_;
  std::string error_;
};
}  // namespace rl
