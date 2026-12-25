#include "cylinder.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace rl {
// ---- geometry ----
double CrankGeometry::drop(double th) const {
  const double r = stroke_m / 2, top = std::sqrt((rod_m + r) * (rod_m + r) - pin_offset_m * pin_offset_m);
  const double s = r * std::sin(th) - pin_offset_m;
  return top - (r * std::cos(th) + std::sqrt(rod_m * rod_m - s * s));
}
double CrankGeometry::drop_rate(double th) const {
  const double r = stroke_m / 2, s = r * std::sin(th) - pin_offset_m;
  return r * std::sin(th) + s * r * std::cos(th) / std::sqrt(rod_m * rod_m - s * s);
}
double CrankGeometry::drop_accel(double th) const {
  const double r = stroke_m / 2, sn = std::sin(th), cs = std::cos(th), s = r * sn - pin_offset_m, q = std::sqrt(rod_m * rod_m - s * s);
  return r * cs + (r * r * cs * cs - s * r * sn) / q + s * s * r * r * cs * cs / (q * q * q);
}

Chamber::Chamber(const CrankGeometry& g) : bore_(g.bore_m), stroke_(g.stroke_m) {
  // Pent roof: height falls linearly from the ridge to the bore wall. The piston crown follows it with a dome
  // of the size that leaves the right clearance volume above a 1 mm squish gap.
  const double R = bore_ / 2, A = g.area(), shape = kPi - 4.0 / 3;  // integral of (1 - |x|/R) over the disc, per R^2
  roof_ = R * std::tan(g.valve_angle_rad / 2);
  gap_ = 1e-3;
  dome_ = roof_ - (g.clearance() - gap_ * A) / (shape * R * R);
  if (dome_ < 0) { gap_ = (g.clearance() - shape * R * R * roof_) / A; dome_ = 0; }
  if (gap_ < 0.5e-3) { gap_ = 0.5e-3; roof_ = (g.clearance() - gap_ * A) / (shape * R * R); dome_ = 0; }  // roof too tall for this volume
  auto roof = [&](double x) { return roof_ * (1 - std::fabs(x) / R); };           // above the head's lower edge
  auto crown = [&](double x, double s) { return dome_ * (1 - std::fabs(x) / R) - gap_ - s; };
  struct Pt { double x, y, w; };
  std::vector<Pt> disc;
  const int nd = 700;
  for (int i = 0; i < nd; i++) { const double r = R * std::sqrt((i + 0.5) / nd), a = i * 2.399963229728653; disc.push_back({r * std::cos(a), r * std::sin(a), A / nd}); }
  const double wh = std::hypot(1.0, roof_ / R), wp = std::hypot(1.0, dome_ / R);
  head_ = A * wh; piston_ = A * wp;
  const int na = 48, nz = 24;
  liner0_ = 0;
  for (int i = 0; i < na; i++) { const double x = R * std::cos(2 * kPi * (i + 0.5) / na); liner0_ += (roof(x) - crown(x, 0)) / na; }
  const int nr = 90, ndir = 3000;
  const double plug = roof_ - std::min(2e-3, 0.3 * (roof_ + gap_ - dome_));
  t_.assign(size_t(kQ) * kS * 4, 0);
  std::vector<double> dx(ndir), dy(ndir), dz(ndir);
  for (int i = 0; i < ndir; i++) { dz[size_t(i)] = 1 - 2 * (i + 0.5) / ndir; const double c = std::sqrt(1 - dz[size_t(i)] * dz[size_t(i)]), a = i * 2.399963229728653; dx[size_t(i)] = c * std::cos(a); dy[size_t(i)] = c * std::sin(a); }
  for (int is = 0; is < kS; is++) {
    const double f = double(is) / (kS - 1), s = stroke_ * f * f, Vtot = g.clearance() + A * s;
    const double rmax = std::sqrt(R * R + std::pow(plug + gap_ + s, 2)) * 1.001;
    std::vector<double> Af(nr + 1, 0), Vf(nr + 1, 0), wet[3];
    for (auto& w : wet) w.assign(nr + 1, 0);
    for (int ir = 1; ir <= nr; ir++) {
      const double r = rmax * ir / nr;
      int in = 0;
      for (size_t i = 0; i < size_t(ndir); i++) {
        const double x = r * dx[i], y = r * dy[i], z = plug + r * dz[i];
        in += x * x + y * y < R * R && z < roof(x) && z > crown(x, s);
      }
      Af[size_t(ir)] = 4 * kPi * r * r * in / ndir;
      Vf[size_t(ir)] = Vf[size_t(ir) - 1] + 0.5 * (Af[size_t(ir)] + Af[size_t(ir) - 1]) * rmax / nr;
      for (auto& d : disc) {
        wet[0][size_t(ir)] += std::pow(d.x, 2) + d.y * d.y + std::pow(roof(d.x) - plug, 2) < r * r ? d.w * wh : 0;
        wet[1][size_t(ir)] += std::pow(d.x, 2) + d.y * d.y + std::pow(crown(d.x, s) - plug, 2) < r * r ? d.w * wp : 0;
      }
      for (int i = 0; i < na; i++) {
        const double x = R * std::cos(2 * kPi * (i + 0.5) / na), lo = crown(x, s), H = roof(x) - lo;
        for (int j = 0; j < nz; j++) wet[2][size_t(ir)] += R * R + std::pow(lo + H * (j + 0.5) / nz - plug, 2) < r * r ? H / nz * bore_ * kPi / na : 0;
      }
    }
    const double vs = Vtot / Vf[size_t(nr)];  // the sum over rays is within a few percent of the true volume
    int ir = 1;
    for (int iq = 0; iq < kQ; iq++) {
      const double q = double(iq) / (kQ - 1), v = q * q * q * Vtot;
      while (ir < nr && Vf[size_t(ir)] * vs < v) ir++;
      const double a = Vf[size_t(ir) - 1] * vs, b = Vf[size_t(ir)] * vs, w = b > a ? std::clamp((v - a) / (b - a), 0.0, 1.0) : 1;
      auto at = [&](const std::vector<double>& y) { return float(y[size_t(ir) - 1] + w * (y[size_t(ir)] - y[size_t(ir) - 1])); };
      float* o = &t_[4 * (size_t(iq) + size_t(kQ) * size_t(is))];
      // below the first ray shell the flame is a small ball: use its own area law
      o[0] = float(at(Af) * vs); o[1] = at(wet[0]); o[2] = at(wet[1]); o[3] = at(wet[2]);
      if (v < Vf[2] * vs) o[0] = float(Af[2] * vs * std::pow(v / (Vf[2] * vs), 2.0 / 3));
      if (iq == kQ - 1) { o[0] = 0; o[1] = float(head_); o[2] = float(piston_); o[3] = float(liner_area(s)); }
    }
  }
}
Chamber::Areas Chamber::at(double q, double drop) const {
  const double x = std::clamp(q, 0.0, 1.0) * (kQ - 1), y = std::sqrt(std::clamp(drop / stroke_, 0.0, 1.0)) * (kS - 1);
  const int i = std::min(int(x), kQ - 2), j = std::min(int(y), kS - 2);
  const double fx = x - i, fy = y - j;
  const float* a = &t_[4 * (size_t(i) + size_t(kQ) * size_t(j))];
  const float* b = a + 4 * kQ;
  double o[4];
  for (int f = 0; f < 4; f++) {
    const double lo = a[f] + fx * (a[4 + f] - a[f]), hi = b[f] + fx * (b[4 + f] - b[f]);
    o[f] = lo + fy * (hi - lo);
  }
  return {o[0], o[1], o[2], o[3]};
}

// ---- cylinder ----
Cylinder::Cylinder(std::shared_ptr<const WorkingChamber> ch, std::shared_ptr<const Tables> t) : ch_(std::move(ch)), tab_(std::move(t)) {}
void Cylinder::set_gas(std::shared_ptr<const GasModel> gas) { gas_ = std::move(gas); }

void Cylinder::fill(double th, double T0, double p0, double phi, double f, double mean_speed, double u_prime) {
  V = ch_->chamber(th);
  const double Z = phi * kStoichFuelAir / (1 + phi * kStoichFuelAir);
  const auto mx = gas_->mix((1 - f) * Z, f);
  const double M = p0 * V / (mx.R * T0);
  m[kFuel] = M * (1 - f) * Z; m[kBurned] = M * f; m[kAir] = M - m[kFuel] - m[kBurned];
  T = T0; p = p0; U = M * mx.energy(T0);
  for (double& x : mcr) x = 0;
  burned_cr_ = 0;
  K = 0.5 * M * mean_speed * mean_speed; k = 1.5 * M * u_prime * u_prime;
  two_zone = false; was_closed_ = false; nNO = 0; m_b = m_e = 0;
}
double Cylinder::energy() const {
  double e = U;
  for (int l = 0; l < kLumps; l++) if (mcr[l] > 0) e += mcr[l] * gas_->mix(l == kFuel, l == kBurned).energy(T_cr_);
  return e;
}

// The crevices hold gas at chamber pressure and metal temperature. Gas goes in with the enthalpy it has and cools; it
// comes back cold. Fresh gas that comes back into burned gas burns there, because the burned zone is in equilibrium.
double Cylinder::crevice_flow(const Walls& w, double th) {
  const double Vc = ch_->crevice();
  if (Vc <= 0) return 0;
  const double held = crevice_mass();
  if (!was_closed_ && held < 1e-9) return 0;
  double Q = 0;
  if (held <= 0) T_cr_ = 0.5 * (w.K[1] + w.K[2]);
  const double R = held > 0 ? (mcr[kAir] * gas_->R[kAir] + mcr[kFuel] * gas_->R[kFuel] + mcr[kBurned] * gas_->R[kBurned]) / held : fresh_mix().R;
  const double dm = p * Vc / (R * T_cr_) - held;
  auto cold = [&](const double x[kLumps], bool enthalpy) {
    double e = 0;
    for (int l = 0; l < kLumps; l++) if (x[l] != 0) { const auto q = gas_->mix(l == kFuel, l == kBurned); e += x[l] * (enthalpy ? q.enthalpy(T_cr_) : q.energy(T_cr_)); }
    return e;
  };
  if (dm > 0) {
    double in[kLumps] = {}, H = 0;
    const double Mf = m[0] + m[1] + m[2];
    if (!two_zone) {
      for (int l = 0; l < kLumps; l++) { in[l] = dm * m[l] / Mf; }
      H = dm * gas_->mix(m[kFuel] / Mf, m[kBurned] / Mf).enthalpy(T);
      for (int l = 0; l < kLumps; l++) m[l] -= in[l];
      const double keep = 1 - dm / Mf;
      U -= H; k *= keep; K *= keep;
    } else {
      // the gap opens along one wall: it takes burned gas where the flame has reached that
      const double pos = ch_->position(V, th);
      double behind[3] = {0, 0, 0};
      if (m_b > 0) ch_->burned_walls(flame, V_b, V, pos, behind);
      const int side = ch_->crevice_wall();
      const double wet = behind[side] / ch_->wall(side, pos);
      const double m_u = M_ - m_b, fb = m_u < 2 * dm ? 1.0 : std::clamp(wet, 0.0, 1.0), db = std::min(fb * dm, 0.5 * m_b), du = dm - db;
      const double hb = m_b > 0 ? H_b / m_b : 0;
      if (du > m_u) return 0;
      for (int l = 0; l < kLumps; l++) in[l] = du * m[l] / Mf;
      double y[kLumps];
      burned_lumps(y);
      for (int l = 0; l < kLumps; l++) in[l] += db * y[l];
      H = du * h_u + db * hb;
      V_b *= m_b > 0 ? 1 - db / m_b : 1; H_b -= db * hb; m_b -= db; m_e -= db; burned_cr_ += db;
      M_ -= dm; U -= H;
    }
    Q = H - cold(in, false);
    for (int l = 0; l < kLumps; l++) mcr[l] += in[l];
  } else if (dm < 0) {
    const double f = -dm / held;
    double out[kLumps];
    for (int l = 0; l < kLumps; l++) { out[l] = f * mcr[l]; mcr[l] -= out[l]; }
    const double H = cold(out, true);
    Q = cold(out, false) - H;
    if (!two_zone) for (int l = 0; l < kLumps; l++) m[l] += out[l];
    else { m_b -= dm; m_e -= dm; M_ -= dm; H_b += H; }
    U += H;
    burned_cr_ *= 1 - f;
  }
  cyc.heat_J += Q; cyc.heat[2] += 0.5 * Q; cyc.heat[1] += 0.5 * Q;
  return Q;
}

// Burned gas of this cylinder's mixture as shares of the three lumps, with the same atoms.
void Cylinder::burned_lumps(double y[kLumps]) const {
  const double Z = phi_cyl * kStoichFuelAir / (1 + phi_cyl * kStoichFuelAir), Zn = gas_->Z_burned;
  if (Z <= Zn) { y[kBurned] = Z / Zn; y[kAir] = 1 - Z / Zn; y[kFuel] = 0; }
  else { y[kFuel] = (Z - Zn) / (1 - Zn); y[kBurned] = 1 - y[kFuel]; y[kAir] = 0; }
}
bool Cylinder::fuel_burnable() const {
  const double fresh = m[kAir] + m[kFuel];
  if (fresh <= 0 || m[kAir] <= 0) return false;
  return laminar_flame_speed(m[kFuel] / m[kAir] / kStoichFuelAir, std::max(T, 300.0), p, m[kBurned] / (m[0] + m[1] + m[2])) > 0.02;
}

double Cylinder::woschni(double Tm, double rpm, double open, const Calibration& c) const {
  // G. Woschni, SAE 670931, in the form of J. B. Heywood, Internal Combustion Engine Fundamentals, eq. 12.67 to 12.69.
  // Temperature exponent -0.55, which goes with the constant 3.26.
  const double Sp = ch_->speed(rpm);
  double w = (open <= 0 ? 2.28 : open >= 1 ? 6.18 : 2.28 + (6.18 - 2.28) * open) * Sp;
  if (open < 1 && two_zone) {
    const double p_mot = ref_p_ * std::exp(1.32 * std::log(ref_V_ / V));  // V: the chamber now
    w += (1 - std::max(open, 0.0)) * 3.24e-3 * ch_->displacement() * ref_T_ / (ref_p_ * ref_V_) * std::max(0.0, p - p_mot);
  }
  // Knock beats the boundary layer off the walls. Heat flux up to about three times the normal one has been measured (Heywood, ch.
  // 9.6.1). Here it grows to that as the part of the charge that goes off at once grows from 5 to 25%. Estimate.
  const double beaten = knock_heats && open < 1 && cyc.knock > kTraceKnock ? 1 + 2 * std::min((cyc.knock - kTraceKnock) / 0.2, 1.0) : 1;
  return beaten * c.wall_heat * 3.26 * ch_->heat_length_factor(V) * std::exp(0.8 * std::log(p * 1e-3 * w) - 0.55 * std::log(Tm));
}

// Mean flow energy K feeds turbulence energy k, which dissipates (Poulos and Heywood, SAE 830334).
void Cylinder::turbulence(double dt, double rho_ratio, double jet_J, double m_out, const Calibration& c, double driven_J_kg) {
  const double M = chamber_mass();
  K += jet_J;
  k = std::max(k, 1e-4 * K);
  if (M <= 0 || k <= 0) return;
  const double L = ch_->eddy_length(V), u = std::sqrt(2 * k / (3 * M));
  const double prod = std::min(0.3307 * K / L * std::sqrt(k / M) * dt, 0.5 * K);
  const double diss = k * (1 - std::exp(-c.turbulence_decay * (2.0 / 3) * u / L * dt));  // = M u'^3 / L dt for small dt
  // Flow that the walls drive makes turbulence by the same law. Its energy comes from the shaft and is far too small for the gas's heat balance.
  const double slot = driven_J_kg > 0 ? 0.3307 * driven_J_kg * M / L * std::sqrt(k / M) * dt : 0;
  k = (k + prod - diss + slot) * std::cbrt(rho_ratio * rho_ratio);
  K -= prod;
  const double keep = std::max(0.0, 1 - m_out / M);
  k *= keep; K *= keep;
}

void Cylinder::step(double th0, double th1, double dt, bool closed, const Inflow& in, double spark, const Calibration& c, const Walls& w, double rpm) {
  if (closed && !was_closed_) { ref_T_ = T; ref_p_ = p; ref_V_ = V; knock_integral = 0; knock_unburned = -1; }
  if (!closed && two_zone) merge();
  was_closed_ = closed;
  if (dt > 0) crevice_flow(w, th0);
  if (closed && !two_zone && spark >= th0 && spark < th1 && fuel_burnable()) {
    const double f = (spark - th0) / (th1 - th0);
    if (f > 1e-6) step_single(th0, spark, dt * f, true, in, c, w, rpm);
    spark_used = spark;
    ignite_now(spark);
    step_burning(spark, th1, dt * (1 - f), 0, c, w, rpm);
    return;
  }
  // Steps of the live engine are set by the sound, not by the plugs. A second plug that fired only where a step ends would be up
  // to a step late, by a different amount each cycle, and that is heard as aliasing.
  if (live && two_zone) {
    const double at = ch_->next_spark(flame);
    if (at > th0 && at < th1) { const double f = (at - th0) / (th1 - th0); step_burning(th0, at, dt * f, in.open, c, w, rpm); step_burning(at, th1, dt * (1 - f), in.open, c, w, rpm); return; }
  }
  if (two_zone) step_burning(th0, th1, dt, in.open, c, w, rpm);
  else step_single(th0, th1, dt, closed, in, c, w, rpm);
}

void Cylinder::step_single(double, double th1, double dt, bool closed, const Inflow& in, const Calibration& c, const Walls& w, double rpm) {
  const double V1 = ch_->chamber(th1), dV = V1 - V, M0 = chamber_mass();
  const double h = woschni(T, rpm, in.open >= 0 ? in.open : closed ? 0 : 1, c), pos = ch_->position(th1);
  wall_h = h;
  const double qh = h * ch_->wall(0, pos) * (T - w.K[0]) * dt, qp = h * ch_->wall(1, pos) * (T - w.K[1]) * dt, ql = h * ch_->wall(2, pos) * (T - w.K[2]) * dt;
  const double Q = qh + qp + ql;
  for (int l = 0; l < kLumps; l++) m[l] = std::max(m[l] + in.m[l], 0.0);
  const double M = chamber_mass();
  const auto mx = gas_->mix(m[kFuel] / M, m[kBurned] / M);
  const double E = U - Q + in.H;
  double p1 = p * std::pow(V / V1, 1.35) * M / M0, T1 = T;
  for (int i = 0; i < 4; i++) {
    T1 = mx.T_from_energy((E - 0.5 * (p + p1) * dV) / M, T1, live ? 1e-3 : 1e-7);
    const double pn = M * mx.R * T1 / V1;
    const bool done = std::fabs(pn - p1) < (live ? 1e-7 : 1e-9) * pn;
    p1 = pn;
    if (done) break;
  }
  const double W = 0.5 * (p + p1) * dV;
  U = E - W;
  T1 = mx.T_from_energy(U / M, T1); p1 = M * mx.R * T1 / V1;
  turbulence(dt, closed ? V / V1 : 1.0, in.jet_J, in.m_out, c, ch_->driven_flow(th1, rpm / 60 * 2 * kPi));
  p = p1; T = T1; V = V1;
  if (closed && T > 500) {
    if (ign_phi_ < 0 || knock_integral == 0) {
      const double ph = m[kFuel] / std::max(m[kAir], 1e-12) / kStoichFuelAir, f = m[kBurned] / M;
      if (std::fabs(ph - ign_phi_) > 1e-3 || std::fabs(f - ign_res_) > 1e-3) { ign_ = tab_->ignition.slice(ph, f); ign_phi_ = ph; ign_res_ = f; }
    }
    knock_integral += dt * std::exp(-ign_.ln_delay(T, p)) / std::pow(octane / 100, 3.402);
  }
  cyc.work_J += W; cyc.heat_J += Q; cyc.heat[0] += qh; cyc.heat[1] += qp; cyc.heat[2] += ql;
  if (p > cyc.p_max) { cyc.p_max = p; cyc.th_pmax = th1; }
}

void Cylinder::ignite_now(double th) {
  const double M = chamber_mass();
  M_ = M; burned_cr_ = 0;
  mu_ = gas_->mix(m[kFuel] / M, m[kBurned] / M);
  const double Z = (m[kFuel] + m[kBurned] * gas_->Z_burned) / M;
  phi_cyl = Z / (1 - Z) / kStoichFuelAir;
  residual = m[kBurned] / M;
  if (std::fabs(phi_cyl - slice_phi_) > 2e-4) { tab_->burned.slice(phi_cyl, burned_); tab_->burned.slice(phi_cyl + kRichStep, burned_rich_); slice_phi_ = phi_cyl; }
  const double ph = m[kFuel] / m[kAir] / kStoichFuelAir;
  if (std::fabs(ph - ign_phi_) > 1e-3 || std::fabs(residual - ign_res_) > 1e-3) { ign_ = tab_->ignition.slice(ph, residual); ign_phi_ = ph; ign_res_ = residual; }
  two_zone = true;
  T_u = T; h_u = mu_.enthalpy(T); T_b = 2400; H_b = 0; V_b = 0; m_b = 0; nNO = 0;
  m_e = std::min(p / (mu_.R * T) * 4.0 / 3 * kPi * 1e-9, 0.01 * M);  // the spark lights a 1 mm ball
  cyc.fuel_kg = m[kFuel] + mcr[kFuel]; cyc.u_prime_spark = u_prime();
  flame = {};
  ch_->ignite(flame, th, V, mu_.R * T / p, M - m_e, m_e);
}

void Cylinder::step_burning(double th_a, double th1, double dt, double open, const Calibration& c, const Walls& w, double rpm) {
  const double M = M_, M_all = mass(), V1 = ch_->chamber(th1);
  const double m_u = M - m_b, v_u = mu_.R * T_u / p;
  // ---- burning ----
  const double ph = m[kFuel] / m[kAir] / kStoichFuelAir;
  const double SL = laminar_flame_speed(ph, T_u, p, residual), u = c.turbulence_intensity * u_prime() * burn_factor;
  const double pos = ch_->position(V, th_a);
  double dm = 0;
  const double x0 = (m_b + burned_cr_) / M_all;
  const double e0 = m_e;
  if (m_b == 0) {
    dm = m_e;
    // The kernel grows for what is left of the step the spark falls in, over burned gas at the first guess of T_b. Without
    // it the burn starts up to a step late, by a different amount each cycle.
    if (live) {
      const double V0 = m_e * v_u * T_b / T_u;
      const double grown = 0.5 * dt * (u + SL) * ch_->front(flame, V0, V, pos, v_u);
      m_e = std::min(M, m_e + ch_->front(flame, V0, V, pos, v_u, grown) / v_u * (u + SL) * dt);
    }
  }
  else if (m_u > 0) {
    const double V_e = V_b + (m_e - m_b) * v_u;
    double Af = ch_->front(flame, V_e, V, pos, v_u);
    if (live) Af = ch_->front(flame, V_e, V, pos, v_u, 0.5 * dt * (u + SL) * Af);  // at mid step
    const double L = ch_->eddy_length(V), nu = viscosity_Pa_s(T_u) * v_u;
    const double lambda = std::min(std::sqrt(15 * nu * L / std::max(u, 1e-3)), L), tau = lambda / std::max(SL, 1e-6);
    const double held = m_e - m_b, decay = 1 - std::exp(-dt / tau);
    double burn = Af / v_u * SL * dt + held * decay;
    m_e = std::min(M, m_e + Af / v_u * (u + SL) * dt);
    if (knock_unburned >= 0) { burn += m_u * (1 - std::exp(-dt / 5e-5)); }  // end gas goes off within about 50 us
    dm = std::min(burn, m_u);
    if (m_u - dm < 1e-5 * M && SL > 0) dm = m_u;
    m_e = std::max(m_e, m_b + dm);
  }
  ch_->advance(flame, m_e - e0, M - m_e, V, th1, v_u);
  // ---- wall heat, each zone to the wall it touches ----
  const double h = woschni(T, rpm, std::max(open, 0.0), c), a0 = ch_->wall(0, pos), a1 = ch_->wall(1, pos), a2 = ch_->wall(2, pos);
  wall_h = h;
  double behind[3];
  ch_->burned_walls(flame, V_b, V, pos, behind);
  const double wl = std::min(behind[2], a2);
  const double qbh = h * behind[0] * (T_b - w.K[0]) * dt, qbp = h * behind[1] * (T_b - w.K[1]) * dt, qbl = h * wl * (T_b - w.K[2]) * dt;
  const double quh = h * (a0 - behind[0]) * (T_u - w.K[0]) * dt, qup = h * (a1 - behind[1]) * (T_u - w.K[1]) * dt, qul = h * (a2 - wl) * (T_u - w.K[2]) * dt;
  const double Qb = m_b > 0 ? qbh + qbp + qbl : 0, Qu = m_u > 0 ? quh + qup + qul : 0, Q = Qb + Qu;
  // ---- one pressure, two enthalpies. Trapezoidal in pressure, so total energy closes exactly ----
  const double mb1 = m_b + dm, mu1 = M - mb1, mbar = m_u - 0.5 * dm;
  const double Vsum = 0.5 * (V + V1);
  double p1 = p * std::pow(V / V1, 1.3), Tu1 = T_u, Tb1 = T_b, hu1 = h_u, Hb1 = H_b, Vb1 = V_b;
  BurnedTable::State bs{};
  double lr0 = 0, lp0 = 0, power = 1.25;  // r falls as p1^(-1/power); a secant finds the power
  for (int i = 0; i < 24; i++) {
    const double dp = p1 - p;
    double Vu_mid = 0;
    if (mu1 > 0) {
      const double vbar = 0.5 * (v_u + mu_.R * Tu1 / p1);
      hu1 = h_u + vbar * dp - Qu / mbar;
      Tu1 = mu_.T_from_enthalpy(hu1, Tu1, live ? 1e-3 : 1e-7);
      Vu_mid = mu1 * vbar;
      Hb1 = H_b + (Vsum - Vu_mid) * dp + dm * h_u - Q + Qu * mu1 / mbar;
    } else {
      Hb1 = H_b + Vsum * dp + m_u * h_u - Q;
    }
    const double hb = Hb1 / mb1;
    for (int j = 0; j < 6; j++) {
      bs = burned_.state(Tb1, p1);
      const double d = (hb - bs.u - bs.R * Tb1) / (bs.du_dT + bs.R + Tb1 * bs.dR_dT);
      Tb1 = std::clamp(Tb1 + d, 300.0, 4500.0);
      if (std::fabs(d) < (live ? 1e-6 : 1e-9) * Tb1) break;
    }
    bs = burned_.state(Tb1, p1);
    Vb1 = mb1 * bs.R * Tb1 / p1;
    const double r = (Vb1 + mu1 * mu_.R * Tu1 / p1) / V1;
    if (std::fabs(r - 1) < (live ? 1e-8 : 1e-13)) break;
    const double lr = std::log(r), lp = std::log(p1 / p);
    if (i > 0 && lr != lr0) power = std::clamp(-(lp - lp0) / (lr - lr0), 0.8, 2.0);
    lr0 = lr; lp0 = lp;
    p1 *= std::exp(power * lr);
  }
  const double W = 0.5 * (p + p1) * (V1 - V);
  // ---- knock in the unburned zone ----
  if (mu1 > 0 && knock_unburned < 0) {
    knock_integral += dt * std::exp(-ign_.ln_delay(0.5 * (T_u + Tu1), 0.5 * (p + p1))) / std::pow(octane / 100, 3.402);
    if (knock_integral >= 1) { knock_unburned = mu1 / M_all; knock_theta = th1; cyc.knock = knock_unburned; }
  }
  turbulence(dt, mu1 > 0 && m_u > 0 ? (p1 / Tu1) / (p / T_u) : 1.0, 0, 0, c, ch_->driven_flow(th1, rpm / 60 * 2 * kPi));
  // ---- NO in the burned zone ----
  if (Tb1 > 1500 && !live) {  // the live engine shows no NO
    // Oxygen held in NO is missing from the radical pool: same as a slightly richer burned gas.
    double o[5], o2[5];
    burned_.radicals(Tb1, p1, o); burned_rich_.radicals(Tb1, p1, o2);
    const double nO = 2 * M * (1 - phi_cyl * kStoichFuelAir / (1 + phi_cyl * kStoichFuelAir)) / (kSpeciesData[O2].W_kg_mol + 3.76 * kSpeciesData[N2].W_kg_mol) * mb1 / M;
    const double wr = phi_cyl * (1 / std::max(1 - nNO / nO, 0.5) - 1) / kRichStep;
    for (int i = 0; i < 5; i++) o[i] = std::max(0.0, o[i] + wr * (o2[i] - o[i]));
    const double conc = mb1 / Vb1;  // kg/m3
    const NoRates kr = zeldovich_rates(Tb1);
    const double cNO = nNO / Vb1;
    const double r = zeldovich_dNO(kr, o[0] * conc, o[1] * conc, o[2] * conc, o[3] * conc, o[4] * conc, cNO) * Vb1 * dt;
    nNO = std::max(0.0, nNO + r);
  }
  const double x1 = (mb1 + burned_cr_) / M_all, th0 = th1 - rpm / 60 * 2 * kPi * dt;
  auto cross = [&](double lv, double& out) { if (out == 0 && x1 >= lv) out = th0 + (th1 - th0) * std::clamp((lv - x0) / std::max(x1 - x0, 1e-12), 0.0, 1.0); };
  cross(0.1, cyc.th_10); cross(0.5, cyc.th_50); cross(0.9, cyc.th_90);
  p = p1; V = V1; m_b = mb1; T_b = Tb1; H_b = Hb1; V_b = Vb1;
  if (mu1 > 0) { T_u = Tu1; h_u = hu1; }
  U = H_b + (mu1 > 0 ? mu1 * h_u : 0) - p * V;
  T = p * V / (M * ((mb1 * bs.R + mu1 * mu_.R) / M));
  cyc.work_J += W; cyc.heat_J += Q;
  cyc.heat[0] += (m_b > 0 ? qbh : 0) + quh; cyc.heat[1] += qbp + qup; cyc.heat[2] += qbl + qul;
  cyc.T_u_max = std::max(cyc.T_u_max, T_u); cyc.T_b_max = std::max(cyc.T_b_max, T_b);
  cyc.unburned = mu1 / M;
  if (p > cyc.p_max) { cyc.p_max = p; cyc.th_pmax = th1; }
}

// Back to one zone when the exhaust valve opens: same atoms, same energy.
void Cylinder::merge() {
  const double M = M_, Mf = m[0] + m[1] + m[2], mu1 = M - m_b;
  double out[kLumps], y[kLumps];
  burned_lumps(y);
  for (int l = 0; l < kLumps; l++) out[l] = m[l] / Mf * mu1 + m_b * y[l];
  for (int l = 0; l < kLumps; l++) m[l] = out[l];
  two_zone = false;
  const auto mx = gas_->mix(m[kFuel] / M, m[kBurned] / M);
  T = mx.T_from_energy(U / M, T);
  p = M * mx.R * T / V;
  m_b = m_e = 0;
}

// ---- seals ----
Cylinder::Corner Cylinder::corner(int end) const {
  Corner c{};
  const double Mf = m[0] + m[1] + m[2];
  if (end >= 0 && two_zone && m_b > 0 && (flame.left[end ? 2 : 0] <= 1e-3 * M_ || m_b >= M_)) { c.burned = true; c.T = T_b; burned_lumps(c.m); c.h = H_b / m_b; }
  else { c.burned = false; c.T = two_zone ? T_u : T; for (int l = 0; l < kLumps; l++) c.m[l] = m[l] / Mf; c.h = two_zone ? h_u : gas_->mix(c.m[kFuel], c.m[kBurned]).enthalpy(T); }
  const auto x = gas_->mix(c.m[kFuel], c.m[kBurned]);
  c.R = x.R; c.gamma = 1 + x.R / x.cv(c.T);
  return c;
}
void Cylinder::take(double dm, const Corner& c, double H) {
  if (dm <= 0) return;
  if (!two_zone) { const double keep = 1 - dm / chamber_mass(); for (int l = 0; l < kLumps; l++) m[l] *= keep; U -= H; k *= keep; K *= keep; return; }
  const double keep = 1 - dm / M_;
  if (c.burned) { V_b *= 1 - dm / m_b; H_b -= H; m_b -= dm; m_e -= dm; }
  M_ -= dm; U -= H; k *= keep; K *= keep;
}
void Cylinder::give(const double in[kLumps], double H) {
  const double dm = in[0] + in[1] + in[2];
  if (dm <= 0) return;
  if (!two_zone) for (int l = 0; l < kLumps; l++) m[l] += in[l];
  else { m_b += dm; m_e += dm; M_ += dm; H_b += H; }  // it comes in as a jet and mixes with the burned gas, where it burns
  U += H;
}

// ---- spark ----
SparkResult best_spark(const Cylinder& at_ivc, double th0, double th_evo, double rpm, const Calibration& c, const Walls& w, double step) {
  struct Run { double work, knock; };
  const Inflow none;
  auto run_by = [&](double spark, double by) {
    Cylinder z = at_ivc;
    z.begin_cycle(); z.knock_heats = false;
    const int n = std::max(1, int(std::ceil((th_evo - th0) / by)));
    const double d = (th_evo - th0) / n, dt = d / (rpm / 60 * 2 * kPi);
    for (int i = 0; i < n; i++) z.step(th0 + i * d, th0 + (i + 1) * d, dt, true, none, spark, c, w, rpm);
    return Run{z.cyc.work_J - Calibration::friction_B * z.cyc.p_max * z.chamber().displacement(), z.cyc.knock};
  };
  auto run = [&](double spark) { return run_by(spark, step); };
  // Knock needs finer steps than work: in steps of a degree the flame is a little slow, and at 1,500 rpm the limit then came out
  // two degrees too early, which is the difference between trace and heavy knock.
  auto fine = [&](double spark) { return run_by(spark, 0.25 * kDeg); };
  const double tdc = at_ivc.chamber().fire();
  double a = std::max(tdc - 65 * kDeg, th0 + step), b = tdc + 15 * kDeg;
  constexpr double g = 0.6180339887498949;
  double x1 = b - g * (b - a), x2 = a + g * (b - a);
  Run r1 = run(x1), r2 = run(x2);
  while (b - a > 0.6 * kDeg) {
    if (r1.work > r2.work) { b = x2; x2 = x1; r2 = r1; x1 = b - g * (b - a); r1 = run(x1); }
    else { a = x1; x1 = x2; r1 = r2; x2 = a + g * (b - a); r2 = run(x2); }
  }
  SparkResult s;
  s.mbt = s.best = r1.work > r2.work ? x1 : x2;
  s.work_J = s.mbt_work_J = r1.work > r2.work ? r1.work : r2.work;
  if (fine(s.mbt).knock > kTraceKnock) {  // retard until the last of the charge burns before it can go off
    s.knock_limited = true;
    double lo = s.mbt, hi = tdc + 25 * kDeg;  // knocks at lo
    Run rh = fine(hi);
    if (rh.knock > kTraceKnock) { s.best = hi; s.work_J = rh.work; return s; }
    while (hi - lo > 0.4 * kDeg) { const double q = 0.5 * (lo + hi); const Run r = fine(q); if (r.knock > kTraceKnock) lo = q; else { hi = q; rh = r; } }
    s.best = hi; s.work_J = rh.work;
  }
  return s;
}
}  // namespace rl
