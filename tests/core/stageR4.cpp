// Rotaries live: pulse rate, torque, cost, and what the port types do to the exhaust and to idling.
#include <algorithm>
#include <cmath>
#include <ctime>
#include "live.hpp"
#include "sound_check.hpp"
#include "test.hpp"
using namespace rl;

namespace {
std::shared_ptr<const Tables> tables() { static auto t = std::make_shared<const Tables>(Tables::load(root_path("data/tables.bin"))); return t; }
EngineSpec preset(const std::string& id) { return EngineSpec::load(root_path("data/engines/" + id + ".json")); }
double cpu_s() { timespec t; clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t); return double(t.tv_sec) + 1e-9 * double(t.tv_nsec); }
std::vector<float> hold(Live& e, double rpm, double warm_s, size_t n) {
  e.throttle = 1; e.hold_rpm = rpm;
  std::vector<float> x(std::max(size_t(warm_s * Live::kRate), n));
  e.generate(x.data(), int(warm_s * Live::kRate));
  x.resize(n); e.generate(x.data(), int(n));
  return x;
}
double at(const Spectrum& s, double hz) { double p = 0; const int c = int(std::lround(hz / s.df)); for (int k = c - 4; k <= c + 4; k++) if (k > 0 && k < int(s.power.size())) p += s.power[size_t(k)]; return p; }
}  // namespace

TEST(R(4), "Pulse rate") {
  const std::pair<const char*, int> e4[] = {{"rotor1", 1}, {"renesis_hp", 2}, {"rotor3", 3}, {"rotor4", 4}};
  for (auto& [id, N] : e4) for (double share : {0.5, 1.0}) {
    const EngineSpec s = preset(id);
    const double rpm = share * s.redline_rpm, want = N * rpm / 60;
    Live e(s, tables(), Live::Spark::Inline, 0);
    const auto x = hold(e, rpm, 1.0, 131072);
    const Spectrum q = spectrum(x.data(), x.size(), Live::kRate);
    size_t b = size_t(15 / q.df);
    for (size_t i = b; i < q.power.size(); i++) if (q.power[i] > q.power[b]) b = i;
    char w[120];
    snprintf(w, sizeof w, "%d rotor%s at %.0f rpm: strongest line %.1f Hz, %d x shaft speed %.1f Hz, error", N, N > 1 ? "s" : "", rpm, double(b) * q.df, N, want);
    check_max(w, 100 * std::fabs(double(b) * q.df / want - 1), 2, "%");
  }
}

TEST(R(4), "A worn flank") {
  double part[2];
  for (int worn = 0; worn < 2; worn++) {
    const EngineSpec s = preset("renesis_hp");
    Live e(s, tables(), Live::Spark::Off, 0, 1, 0);
    if (worn) { e.wear_seal(0, 6); e.wear_seal(2, 6); }  // both apexes of the first flank: its own trailing one and that of the chamber ahead
    const auto x = hold(e, 4500, 1.5, 131072);
    const Spectrum q = spectrum(x.data(), x.size(), Live::kRate);
    double all = 0; for (int k = 1; k <= 36; k++) all += at(q, k * 75.0 / 3);
    part[worn] = at(q, 75.0 / 3) / all;
    note("%s: %.3g%% of the energy of the first 12 orders at a third of shaft speed, 25 Hz", worn ? "one flank's seals leak 6 times as much" : "seals alike", 100 * part[worn]);
  }
  check_min("worn over sound seals, energy at a third of shaft speed", 10 * std::log10(part[1] / std::max(part[0], 1e-30)), 20, " dB");
}

TEST(R(4), "Live torque against Solve") {
  const std::vector<double> rpms = {2000, 4000, 5500, 7000, 8500};
  const EngineSpec s = preset("renesis_hp");
  const auto r = sweep(s, tables(), Calibration(), rpms, 4);
  for (int g = 0; g < 3; g++) for (size_t i = 0; i < 5; i++) {
    Live e(s, tables(), Live::Spark::Inline, g);
    hold(e, rpms[i], 2.0, 4800);
    double sum = 0; std::vector<float> b(480);
    for (int k = 0; k < 100; k++) { e.generate(b.data(), 480); sum += e.torque_mean() / 100; }
    char w[100];
    snprintf(w, sizeof w, "grid %d, %.0f rpm: live %.1f, solve %.1f N m, difference", g, rpms[i], sum, r[i].torque_Nm);
    check_max(w, 100 * std::fabs(sum / r[i].torque_Nm - 1), 10, "%");
  }
}

TEST(R(4), "Speed") {
  EngineSpec s = preset("renesis_hp");
  Live e(s, tables(), Live::Spark::Thread);
  hold(e, 9000, 0.5, 4800);
  const double c0 = cpu_s();
  std::vector<float> b(96);
  for (int k = 0; k < 2500; k++) e.generate(b.data(), 96);
  const double cpu = (cpu_s() - c0) / 5.0;
  note("grid %d, %d cells, %d threads with the spark search", e.coarseness(), e.cells(), e.threads());
  check_max("2 rotors at 9000 rpm, all threads, share of one core", 100 * cpu, 60, "%");
}

// Same rotor, same area, same opening angle: the seal wipes over a hole in the housing in fewer degrees than the flank
// uncovers one in the side plate.
TEST(R(4), "Exhaust pressure at opening") {
  double rise[2], load[2];
  for (int round = 0; round < 2; round++) {
    EngineSpec s = preset("renesis_hp");
    s.exhaust_port.area_cm2 = 12; s.exhaust_port.peripheral = round; s.exhaust_port.open_deg = 760; s.exhaust_port.close_deg = round ? 1150 : 1077;
    Engine* p = nullptr;
    const EngineReport q = solve_speed(s, tables(), Calibration(), 5000, {}, &p);
    std::unique_ptr<Engine> e(p);
    load[round] = q.torque_Nm;
    double before = 0, last = 0, most = 0, peak = 0;
    bool on = false;
    for (double turned = 0; turned < 6 * kPi;) {
      const double dt = std::min(e->max_dt() * 0.85, 0.25 * kDeg / e->omega);
      e->step(dt); turned += dt * e->omega;
      const double a = e->local_angle(0) / kDeg, P = e->header_pressure(0);
      if (a > 755 && a < 860) { if (on) most = std::max(most, (P - last) / dt); else before = P; on = true; last = P; peak = std::max(peak, P); }
    }
    rise[round] = most;
    note("%s: %.0f N m, header from %.2f to %.2f bar, at most %.2f bar per ms", round ? "peripheral" : "side", load[round], before / 1e5, peak / 1e5, most / 1e8);
  }
  check_range("torque of one over the other: the same load", load[1] / load[0], 0.85, 1.15);
  check_min("fastest rise at the peripheral port over the side port", rise[1] / rise[0], 1.0001);
}

TEST(R(4), "Ports and idle") {
  // Same rotors, exhaust and seed. Only the intake ports differ.
  struct { const char* n; double residual, spread, rpm; } r[3] = {{"side", 0, 0, 0}, {"bridge", 0, 0, 0}, {"peripheral", 0, 0, 0}};
  for (int k = 0; k < 3; k++) {
    EngineSpec s = preset("rotor2_bridge");
    if (k == 0) for (auto& p : s.intake_ports) p.bridge_cm2 = 0;
    if (k == 2) s.intake_ports = preset("rotor2_peripheral").intake_ports;
    s.runner_throttles = true;  // as the peripheral port needs. With one plate for all, it stalls
    s.idle_rpm = 1500;  // all three at the speed the peripheral port needs
    Live e(s, tables(), Live::Spark::Inline, 0);
    std::vector<float> x(48000 * 6); e.generate(x.data(), int(x.size()));
    double last[6] = {}, sum[6] = {}, sq[6] = {}, res = 0; int n[6] = {}, m = 0; double speed = 0;
    for (int i = 0; i < 48000 * 12 / 96; i++) {
      e.generate(x.data(), 96); speed += e.rpm.load() / 6000;
      for (int c = 0; c < 6; c++) { const auto& q = e.engine().last(c); if (q.imep_Pa != last[c]) { last[c] = q.imep_Pa; sum[c] += q.imep_Pa; sq[c] += q.imep_Pa * q.imep_Pa; n[c]++; res += q.residual; m++; } }
    }
    double cov = 0; for (int c = 0; c < 6; c++) cov += std::sqrt(std::max(sq[c] / n[c] - std::pow(sum[c] / n[c], 2), 0.0)) / std::fabs(sum[c] / n[c]) / 6;
    r[k].residual = res / m; r[k].spread = cov; r[k].rpm = speed;
    note("%s intake: idles at %.0f rpm, %.1f%% residual gas, pressure spread from cycle to cycle %.1f%%", r[k].n, speed, 100 * r[k].residual, 100 * cov);
  }
  for (int k = 1; k < 3; k++) {
    check_min(std::string(r[k].n) + " over side: residual gas at idle", r[k].residual / r[0].residual, 1.0001);
    check_min(std::string(r[k].n) + " over side: spread from cycle to cycle", r[k].spread / r[0].spread, 1.0001);
  }
}
