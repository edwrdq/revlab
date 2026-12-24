#include <cmath>
#include <map>
#include "test.hpp"
#include "thermo.hpp"
using namespace rl;

TEST(1, "Species properties") {
  const Csv t = read_csv("thermo_species.csv");
  const std::map<std::string, int> id = {{"C8H18(iso)", IC8H18}, {"H2", H2}, {"H", H}, {"O", O}, {"O2", O2}, {"OH", OH}, {"H2O", H2O}, {"CO", CO}, {"CO2", CO2}, {"N2", N2}, {"NO", NO}, {"N", N}, {"AR", AR}};
  double ecp = 0, eh = 0, es = 0;
  for (size_t r = 0; r < t.rows.size(); r++) {
    const double T = t.num(r, "T_K");
    const Nasa q = nasa(id.at(t.str(r, "species")), T);
    const double cp = t.num(r, "cp_J_molK"), h = t.num(r, "h_kJ_mol"), s = t.num(r, "s_J_molK");
    ecp = std::max(ecp, std::fabs(q.cp_R * kR / cp - 1));
    eh = std::max(eh, std::fabs(q.h_RT * kR * T / 1000 - h) / std::max(std::fabs(h), 10.0));
    es = std::max(es, std::fabs(q.s_R * kR / s - 1));
  }
  note("%zu rows of thermo_species.csv", t.rows.size());
  check_max("worst cp error", 100 * ecp, 0.5, "%");
  check_max("worst h error", 100 * eh, 0.5, "%");
  check_max("worst s error", 100 * es, 0.5, "%");
}

TEST(1, "Equilibrium") {
  const Csv t = read_csv("equilibrium_isooctane_air.csv");
  const std::pair<const char*, int> cols[] = {{"X_CO2", CO2}, {"X_H2O", H2O}, {"X_CO", CO}, {"X_H2", H2}, {"X_O2", O2}, {"X_N2", N2}, {"X_OH", OH}, {"X_H", H}, {"X_O", O}, {"X_NO", NO}};
  double dT[2] = {0, 0}, big = 0, small = 0, atoms = 0, dp = 0;
  for (size_t r = 0; r < t.rows.size(); r++) {
    const bool uv = t.str(r, "process") == "UV";
    const Moles n0 = fuel_air(t.num(r, "phi"));
    const double T0 = t.num(r, "T0_K"), p0 = t.num(r, "p0_bar") * 1e5;
    const EqResult e = uv ? equilibrium_UV(n0, T0, p0) : equilibrium_HP(n0, T0, p0);
    dT[uv] = std::max(dT[uv], std::fabs(e.T_K - t.num(r, "T_K")));
    dp = std::max(dp, std::fabs(e.p_Pa / 1e5 / t.num(r, "p_bar") - 1));
    for (auto& c : cols) {
      const double x = t.num(r, c.first), y = e.n[size_t(c.second)] / total_mol(e.n), err = std::fabs(y / x - 1);
      if (x > 1e-2) big = std::max(big, err); else if (x > 1e-4) small = std::max(small, err);
    }
    const auto a = element_mol(n0), b = element_mol(e.n);
    for (int i = 0; i < kElements; i++) if (a[size_t(i)] > 0) atoms = std::max(atoms, std::fabs(b[size_t(i)] / a[size_t(i)] - 1));
  }
  note("%zu rows of equilibrium_isooctane_air.csv", t.rows.size());
  check_max("constant pressure, worst temperature error", dT[0], 10, " K");
  check_max("constant volume, worst temperature error", dT[1], 10, " K");
  check_max("worst mole fraction error above 1e-2", 100 * big, 2, "%");
  check_max("worst mole fraction error from 1e-4 to 1e-2", 100 * small, 6, "%");
  check_max("atoms conserved, relative error", atoms, 1e-10);
  note("worst pressure difference %.3f%%", 100 * dp);
}

TEST(1, "Isentropic compression") {
  const Csv t = read_csv("isentropic_compression.csv");
  double dT = 0, dp = 0;
  for (size_t r = 0; r < t.rows.size(); r++) {
    const Moles n = fuel_air(t.str(r, "mixture") == "air" ? 0 : 1);
    const TP e = isentropic_compression(n, t.num(r, "T1_K"), t.num(r, "p1_bar") * 1e5, t.num(r, "volume_ratio"));
    dT = std::max(dT, std::fabs(e.T_K - t.num(r, "T2_K")));
    dp = std::max(dp, std::fabs(e.p_Pa / 1e5 / t.num(r, "p2_bar") - 1));
  }
  check_max("worst temperature error", dT, 2, " K");
  check_max("worst pressure error", 100 * dp, 0.5, "%");
}
