#include <atomic>
#include <cmath>
#include <thread>
#include "kinetics.hpp"
#include "tables.hpp"
#include "test.hpp"
using namespace rl;

template <class F> static void parallel(size_t n, F f) {
  std::atomic<size_t> next{0};
  std::vector<std::thread> th;
  for (int i = 0; i < 4; i++) th.emplace_back([&] { for (size_t k; (k = next++) < n;) f(k); });
  for (auto& t : th) t.join();
}

TEST(2, "Ignition delay") {
  const Csv t = read_csv("ignition_delay_isooctane_air.csv");
  const Mechanism m = Mechanism::load(root_path("data/mechanism/isooctane_sk143.yaml"));
  check_true("mechanism has 143 species and 1178 reactions", m.species.size() == 143 && m.reactions.size() == 1178);
  std::vector<IgnitionResult> r(t.rows.size());
  parallel(t.rows.size(), [&](size_t i) { r[i] = ignite(m, fuel_air(t.num(i, "phi")), t.num(i, "T0_K"), t.num(i, "p0_bar") * 1e5, 100, 0.02); });
  double worst = 0, wT = 0, wa = 0; size_t at = 0; int rising = 0, ref_rising = 0;
  for (size_t i = 0; i < r.size(); i++) {
    const double e = std::fabs(r[i].delay_s * 1e3 / t.num(i, "tau_ms_max_dTdt") - 1);
    if (e > worst) { worst = e; at = i; }
    wT = std::max(wT, std::fabs(r[i].T_K - t.num(i, "T_final_K")));
    wa = std::max(wa, r[i].atom_error);
    if (i && t.str(i, "phi") == t.str(i - 1, "phi") && t.str(i, "p0_bar") == t.str(i - 1, "p0_bar")) {
      const bool a = t.num(i, "tau_ms_max_dTdt") > t.num(i - 1, "tau_ms_max_dTdt");
      ref_rising += a;
      rising += a && r[i].delay_s > r[i - 1].delay_s;
    }
  }
  note("%zu rows. Worst row: phi %s, %s bar, %s K: %.5g ms, reference %s ms", r.size(), t.str(at, "phi").c_str(), t.str(at, "p0_bar").c_str(), t.str(at, "T0_K").c_str(), r[at].delay_s * 1e3, t.str(at, "tau_ms_max_dTdt").c_str());
  check_max("worst delay error over every row", 100 * worst, 5, "%");
  check_min("steps where delay grows with temperature, as in the reference", rising, ref_rising);
  note("worst final temperature difference %.2f K, atom balance %.1e", wT, wa);
}

TEST(2, "Thermal NO") {
  const Csv t = read_csv("thermal_no.csv");
  Tables tab = Tables::load(root_path("data/tables.bin"));
  double worst = 0, worst_tab = 0; int used = 0;
  for (size_t r = 0; r < t.rows.size(); r++) {
    const double phi = t.num(r, "phi"), T = t.num(r, "T_K"), p = t.num(r, "p_bar") * 1e5, x = t.num(r, "X_NO_zeldovich_only");
    if (x <= 1e-5) continue;
    used++;
    // As the reference was made: equilibrium with nitrogen oxides, then those are taken out.
    Moles n0 = equilibrium_TP(fuel_air(phi), T, p);
    n0[NO] = n0[N] = 0;
    const NoRates k = zeldovich_rates(T);
    for (int with_table = 0; with_table < 2; with_table++) {
      double nNO = 0, tm = 0;
      const double t1 = t.num(r, "t_ms") * 1e-3;
      Moles e = n0;
      const auto b0 = element_mol(n0);
      while (tm < t1) {
        double o[5]; double nt;
        if (!with_table) {
          Moles m = e; m[NO] = nNO;
          // equilibrium of everything else with the oxygen and nitrogen left over
          Moles left = n0; left[O2] -= nNO / 2; left[N2] -= nNO / 2;
          m = equilibrium_TP(left, T, p, 1u << NO | 1u << N);
          o[0] = m[O]; o[1] = m[O2]; o[2] = m[OH]; o[3] = m[H]; o[4] = m[N2];
          nt = total_mol(m) + nNO;
        } else {  // what the engine does: table at the equivalence ratio of the oxygen left over
          const double need = 2 * b0[EC] + 0.5 * b0[EH];
          BurnedTable::Slice s;
          tab.burned.slice(need / (b0[EO] - nNO), s);
          s.radicals(T, p, o);
          nt = s.state(T, p).R / kR;
        }
        const double c = p / (kR * T) / nt;
        const double w = zeldovich_dNO(k, o[0] * c, o[1] * c, o[2] * c, o[3] * c, o[4] * c, nNO * c) / c;
        const double scale = std::max(nNO, 1e-7);
        double dt = std::min(t1 - tm, 0.02 * scale / std::max(std::fabs(w), 1e-30));
        dt = std::max(dt, t1 * 1e-3); dt = std::min(dt, t1 - tm + 1e-15);
        nNO += w * dt; tm += dt;
        if (tm >= t1 * (1 - 1e-12)) { double& ww = with_table ? worst_tab : worst; ww = std::max(ww, std::fabs(nNO / nt / x - 1)); break; }
      }
    }
  }
  note("%d rows with a mole fraction above 1e-5", used);
  check_max("worst NO error, direct equilibrium radicals", 100 * worst, 10, "%");
  check_max("worst NO error, table radicals as the engine uses them", 100 * worst_tab, 10, "%");
}

TEST(2, "Tables") {
  const Mechanism m = Mechanism::load(root_path("data/mechanism/isooctane_sk143.yaml"));
  const Tables t = Tables::load(root_path("data/tables.bin"));
  const IgnitionTable& g = t.ignition;
  // stored points are what the mechanism in this repo gives
  double node_err = 0;
  std::vector<double> ne(40);
  parallel(ne.size(), [&](size_t k) { const size_t i = (k * 7919 + 13) % g.size(); ne[k] = std::fabs(std::exp(g.solve_node(m, i) - double(g.v[i])) - 1); });
  for (double e : ne) node_err = std::max(node_err, e);
  check_max("40 stored points solved again, worst difference", 100 * node_err, 0.5, "%");

  uint64_t s = 20261223;
  auto rnd = [&] { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return double(s >> 11) * 0x1p-53; };
  struct P { double T, p, phi, f, err; };
  std::vector<P> pts(200);
  for (auto& q : pts) {
    q.T = g.T_min() + (g.T_max() - g.T_min()) * rnd();
    q.p = std::exp(g.lnp.x0 + (g.lnp.at(g.lnp.n - 1) - g.lnp.x0) * rnd());
    q.phi = g.phi.x0 + (g.phi.at(g.phi.n - 1) - g.phi.x0) * rnd();
    q.f = g.res.at(g.res.n - 1) * rnd();
  }
  parallel(pts.size(), [&](size_t i) { P& q = pts[i]; q.err = std::fabs(g.delay_s(q.T, q.p, q.phi, q.f) / ignite(m, charge_moles(q.phi, q.f), q.T, q.p, 1e4).delay_s - 1); });
  int within = 0; double worst = 0;
  for (auto& q : pts) { within += q.err <= 0.10; if (q.err > worst) { worst = q.err; note("so far worst: %.0f K, %.1f bar, phi %.2f, residual %.2f: %.1f%%", q.T, q.p / 1e5, q.phi, q.f, 100 * q.err); } }
  note("range: %.0f to %.0f K, %.0f to %.0f bar, phi %.1f to %.1f, residual 0 to %.1f", g.T_min(), g.T_max(), std::exp(g.lnp.x0) / 1e5, std::exp(g.lnp.at(g.lnp.n - 1)) / 1e5, g.phi.x0, g.phi.at(g.phi.n - 1), g.res.at(g.res.n - 1));
  check_min("ignition lookups within 10% of direct integration", 100.0 * within / double(pts.size()), 95, "%");
  check_max("worst ignition lookup", 100 * worst, 25, "%");

  // burned gas: energy error as a temperature
  double wT = 0, wR = 0;
  for (int i = 0; i < 200; i++) {
    const double T = 1000 + 2300 * rnd(), p = std::exp(std::log(1e5) + std::log(200.0) * rnd()), ph = 0.5 + 1.2 * rnd();
    double o[BurnedTable::kFields]; BurnedTable::solve(T, p, ph, o);
    BurnedTable::Slice sl; t.burned.slice(ph, sl);
    const auto st = sl.state(T, p);
    wT = std::max(wT, std::fabs(st.u - o[BurnedTable::U]) / st.du_dT);
    wR = std::max(wR, std::fabs(st.R / o[BurnedTable::R] - 1));
  }
  check_max("burned gas lookup, worst energy error as temperature", wT, 10, " K");
  check_max("burned gas lookup, worst gas constant error", 100 * wR, 0.5, "%");
}
