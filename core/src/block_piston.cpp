// The piston engine as solid bodies. Proportions that the model does not give are estimates after common practice, and give
// way where the model's own numbers leave less room.
#include <algorithm>
#include <cmath>
#include "block.hpp"
#include "turbo.hpp"

namespace rl {
namespace {
constexpr int kBore = 32;                        // sides of everything round about a bore, so that a piston follows its bore evenly
Loop web(double r, double rc, double rm, double Rc) {  // one cheek of the crank with its counterweight, pin upwards. The section view's shape
  const double Rp = 1.3 * rc, Rm = 1.25 * rm, top = r + 0.93 * Rp, low = -0.97 * Rc; Loop o;
  auto half = [&](double y) {
    double w = 0;
    if (std::fabs(y - r) < Rp) w = std::max(w, std::sqrt(Rp * Rp - (y - r) * (y - r)));
    if (std::fabs(y) < Rm) w = std::max(w, std::sqrt(Rm * Rm - y * y));
    if (y > 0 && y < r) w = std::max(w, (Rm + (Rp - Rm) * y / r) * 0.98);
    if (y < 0) w = std::max(w, std::min(std::sqrt(std::max(Rc * Rc - y * y, 0.0)), Rm - 0.9 * y));
    return w;
  };
  const int n = 20; for (int i = 0; i <= n; i++) { const double y = low + (top - low) * (0.5 - 0.5 * std::cos(kPi * i / n)); o.push_back({half(y), y}); }
  for (int i = n; i >= 0; i--) o.push_back({-o[size_t(i)].x, o[size_t(i)].y});
  return o;
}
Loop turned(Loop l, double clockwise) { const double c = std::cos(clockwise), s = std::sin(clockwise); for (auto& p : l) p = {c * p.x + s * p.y, -s * p.x + c * p.y}; return l; }
}  // namespace

void Block::piston_engine() {
  const EngineSpec& s = shape_->spec; const auto& mesh = static_cast<const PistonMesh&>(*shape_->mesh);
  const double B = s.bore_mm, S = s.stroke_mm, R = B / 2, r = S / 2, L = s.rod_mm; const bool two = s.layout != Layout::Inline, flat = s.layout == Layout::Flat;
  const auto& crank_pose = shape_->metal.find("crank")->pose; const auto& piston_pose = shape_->metal.find("piston")->pose; const auto& rod_pose = shape_->metal.find("rod")->pose;
  const double H = -1e3 * crank_pose[0].y, offset = -1e3 * crank_pose[0].x;  // crank centre to deck; bore beside the crank
  const metal::Rod rod = metal::rod_size(B, L);
  const double theta = two ? (s.bank_deg[1] - s.bank_deg[0]) / 2 * kDeg : 0;  // half the bank angle
  const int n = s.cylinders, per = two ? n / 2 : n, banks = two ? 2 : 1;

  // ---- along the engine ----
  const double P = B + std::max(0.09 * B, 7.0);
  bool shared = two; if (two) for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) if (shape_->place[size_t(i)].col == shape_->place[size_t(j)].col && std::fabs(std::remainder(s.pin_deg[size_t(i)] - s.pin_deg[size_t(j)], 360)) > 0.5) shared = false;
  const double wr = (!two ? 0.24 : shared ? 0.20 : 0.18) * P, ww = (!two ? 0.17 : shared ? 0.13 : 0.12) * P, wm = 0.10 * P;
  const double off = !two ? 0 : shared ? wr + 0.5 : wr + wm, pin_len = wr + 1 + off, main_len = P - pin_len - 2 * ww;
  const double zf = 0.6 * B, zr = -(per - 1) * P - off - 0.6 * B;
  auto zc = [&](int i) { const auto& p = shape_->place[size_t(i)]; return -p.col * P - (p.row ? off : 0); };
  auto throw_z = [&](int k) { return -k * P - off / 2; };
  spacing_mm = P; deck_mm = H;
  phase_deg_ = s.bank_deg[size_t(s.bank[0])] - s.pin_deg[0];

  // ---- frames of the banks: a across, b up the bore, c towards the front; and the same with the bore as the third axis ----
  std::vector<Frame3> bank, plan; std::vector<double> ex;  // ex: which way across the exhaust leaves
  for (int b = 0; b < banks; b++) {
    const double d = s.bank_deg[size_t(b)] * kDeg; Frame3 f; f.a = {std::cos(d), -std::sin(d), 0}; f.b = {std::sin(d), std::cos(d), 0}; f.o = f.a * offset;
    bank.push_back(f); plan.push_back({f.o, f.c, f.a, f.b}); ex.push_back(two && b == 0 ? -1 : 1);
  }
  for (int i = 0; i < n; i++) { Frame3 f = bank[size_t(shape_->place[size_t(i)].row)]; f.o = f.at(0, H, zc(i)); unit_.push_back(f); }

  // ---- sizes that must leave room for the motion ----
  const double rm = 0.32 * B, pin_y = -0.36 * B - std::max(1e3 * (mesh.crown(R * 1e-3, 0) - mesh.crown(0, 0)), 0.0);  // below the crown's edge
  double pin_low = 1e9; for (auto& p : piston_pose) pin_low = std::min(pin_low, H + 1e3 * p.y + pin_y);  // height of the wrist pin above the crank at the bottom
  const double Rc = std::max(1.25 * rm + 1, std::min(r + 0.25 * B, pin_low - 0.26 * B - 2));
  double skirt = std::min(0.26 * B, pin_low - Rc - 2);   // below the wrist pin
  if (flat) skirt = std::min(skirt, pin_low - r - std::max(rod.R_big * 1.02, 1.3 * rod.r_big) - 2);  // the opposite rod's big end comes up from below
  if (two && theta < 1.5) for (; skirt > 0.04 * B; skirt -= 0.01 * B) {  // pistons of the two banks pass each other
    bool meet = false;
    for (int k = 0; k < per && !meet; k++) for (int q = std::max(0, k - 1); q <= std::min(per - 1, k + 1) && !meet; q++) {
      int A = -1, C = -1; for (int i = 0; i < n; i++) { if (shape_->place[size_t(i)].col == k && !shape_->place[size_t(i)].row) A = i; if (shape_->place[size_t(i)].col == q && shape_->place[size_t(i)].row) C = i; }
      const double dz = std::fabs(zc(A) - zc(C)); if (dz >= B) continue;
      const double w = std::sqrt(R * R - dz * dz / 4);   // half width of both where they are nearest
      for (int d = 0; d < 720 && !meet; d += 4) {
        const double ha = H + 1e3 * piston_pose[size_t(shape_->local_deg(A, d))].y + pin_y - skirt, hc = H + 1e3 * piston_pose[size_t(shape_->local_deg(C, d))].y + pin_y - skirt;
        // the inner lower corner of one, in the frame of the other
        auto in = [&](double h, double other) { const double x = h * std::sin(theta) - w * std::cos(theta), y = h * std::cos(theta) + w * std::sin(theta); return x * std::sin(theta) * -1 + y * std::cos(theta) > other - 1 && x * -std::cos(theta) - y * std::sin(theta) > -w - 1 && x < 0.8; };
        meet = in(ha, hc) || in(hc, ha);
      }
    }
    if (!meet) break;
  }
  const double Re = std::max({Rc, r + rod.R_big * 1.02, r + 1.3 * rod.r_big});  // all that turns with the crank
  const double jacket = 0.16 * B, ub = R + jacket, t = 0.07 * B;
  const double web_end = 0.5 * pin_len + ww + 0.5 * off, open_u = std::max(0.0, std::sqrt(std::max(0.0, R * R - web_end * web_end)) - std::fabs(offset) - 1);  // the bore's half width over the outer face of a web
  double hb = std::max(H - S - 0.45 * B, std::sqrt(std::max(0.0, (Re + 2) * (Re + 2) - open_u * open_u)));  // lower end of the bores
  if (two && theta < 1.5) hb = std::max(hb, (R + 3) / std::tan(theta));
  for (int d = 0; d < 720; d += 6) {             // the rod leans out below the bore
    const auto& q = rod_pose[size_t(d)]; const double c = std::cos(q.turn), sn = std::sin(q.turn);
    for (int k = 0; k <= 40; k++) for (int e : {-1, 1}) {
      const double y = L * k / 40, w = y < 0.4 * L ? std::max(0.5 * rod.w_big, y < rod.R_big ? std::sqrt(rod.R_big * rod.R_big - y * y) : 0) : 0.5 * rod.w_big, x = e * w;
      const double u = 1e3 * q.x + c * x - sn * y, v = H + 1e3 * q.y + sn * x + c * y; if (std::fabs(u) > R - 1.5 && v + 1 > hb) hb = v + 1;
    }
  }
  const double ub_in = two && theta < 1.5 ? std::clamp(hb * std::tan(theta), R + 2.5, ub) : ub;
  const double boss = std::min(1.35 * rod.r_small, std::max(rod.r_small + 0.6, flat ? skirt + 1 : pin_low - Rc - 1.5));  // round the wrist pin
  const double skirt_low = pin_low - std::max(skirt, boss), hs = std::min(hb, skirt_low - 1.5);  // what stands between the cylinders at the mains stays below

  // ---- head, valves and cams ----
  const double roof = 1e3 * mesh.roof(0), alpha = std::atan2(roof, R), sa = std::sin(alpha), ca = std::cos(alpha);
  const int nv[2] = {s.intake_valves, s.exhaust_valves}; double rv[2], xs[2], sz[2];
  auto lift = [&](int side, double th) { return 12.0 * (side ? valves_->exhaust_lift(th) : valves_->intake_lift(th)); };
  double overlap = 0, most[2] = {0, 0};
  for (int d = 0; d < 720; d++) { const double a = lift(0, d * kDeg), b = lift(1, d * kDeg); overlap = std::max(overlap, std::min(a, b)); most[0] = std::max(most[0], a); most[1] = std::max(most[1], b); }
  for (int k = 0; k < 2; k++) {                  // heads are drawn smaller where they would touch each other or the bore
    const double gap = overlap * sa + 1.2; rv[k] = 0.5 * (k ? s.exhaust_valve_mm : s.intake_valve_mm);
    for (;; rv[k] -= 0.25) { sz[k] = 2 * rv[k] + 2; xs[k] = rv[k] * ca + gap; const double z = 0.5 * (nv[k] - 1) * sz[k]; if (std::hypot(xs[k], z) + rv[k] < R - 0.8 || rv[k] < 4) break; }
  }
  const double hh = roof + 0.42 * B, rs = std::max(2.4, 0.032 * B), bucket_h = 0.10 * B; double R0[2], lv[2], uc[2], vc[2], rb[2];
  for (int k = 0; k < 2; k++) {
    rb[k] = std::min(0.17 * B, nv[k] > 1 ? 0.5 * sz[k] - 0.6 : 0.2 * B); R0[k] = 0.16 * B;
    for (;; R0[k] -= 0.5) {
      const double ys = roof * (1 - xs[k] / R); lv[k] = (hh + 1.5 + rb[k] * sa - ys) / ca + bucket_h + most[k];
      uc[k] = xs[k] + (lv[k] + 0.15 + R0[k]) * sa; vc[k] = ys + (lv[k] + 0.15 + R0[k]) * ca;
      if ((uc[k] - R0[k] - most[k] > 0.06 * B + 2 && (!two || flat || uc[k] + R0[k] + most[k] + 15 < H * std::tan(theta) - 2)) || R0[k] < 6) break;  // between the plugs and the other bank
    }
  }
  const double Ro = std::max(R0[0] + most[0], R0[1] + most[1]) + 4, wall = 4, ue = std::max(uc[0], uc[1]), ve = std::max(vc[0], vc[1]);
  const double uh = std::max(ub, ue + Ro + wall), uf = uh + 7;

  auto add = [&](const char* name, const char* with, int tree, Mat mat, Solid solid, int cut = -1) -> Body& { Body b; b.name = name; b.with = with; b.tree = tree; b.mat = mat; b.solid = std::move(solid); b.cut = cut; body.push_back(std::move(b)); return body.back(); };
  const Mat metal_block = flat ? Mat::Aluminium : Mat::Iron;
  const double D0 = 0.5 * (B + S);               // unit of the exploded view

  // ---- planes of the cut view: through the bores ----
  if (flat) plane = {{{0, 1, 0}, 0}}; else if (!two) plane = {{{1, 0, 0}, offset}}; else plane = {{bank[0].a, 0}, {bank[1].a, 0}};
  auto cut_of = [&](int b) { return flat ? 0 : b; };

  // ---- cylinder banks ----
  for (int b = 0; b < banks; b++) {
    const double sh = b ? off : 0; Solid q; std::vector<Loop> holes; for (int k = 0; k < per; k++) holes.push_back(circle(R, kBore, -k * P - sh));
    auto sides = [&](double lo, double hi) { return ex[size_t(b)] > 0 ? std::pair{-lo, hi} : std::pair{-hi, lo}; };  // inner and outer half width to coordinates
    const auto [i0, i1] = sides(ub_in, ub); const auto [d0, d1] = sides(ub, ub);
    const double foot = 1.6 * t, deck = 0.13 * B;
    q.add(prism(plan[size_t(b)], {{zr, i0}, {zf, i0}, {zf, i1}, {zr, i1}}, holes, hb, hb + foot));
    Loop bulge; const double Rj = R + jacket; const int nz = 7 * per + 8;
    auto width = [&](double z) { double w = 0.74 * Rj; for (int k = 0; k < per; k++) { const double x = z + k * P + sh; if (std::fabs(x) < Rj) w = std::max(w, std::sqrt(Rj * Rj - x * x)); } return w; };
    for (int e : {-1, 1}) for (int k = 0; k <= nz; k++) {
      const double z = e < 0 ? zr + (zf - zr) * k / nz : zf - (zf - zr) * k / nz, w = width(z); bulge.push_back({z, e < 0 ? -std::min(w, -i0) : std::min(w, i1)});
    }
    q.add(prism(plan[size_t(b)], bulge, holes, hb + foot, H - deck));
    q.add(prism(plan[size_t(b)], {{zr, d0}, {zf, d0}, {zf, d1}, {zr, d1}}, holes, H - deck, H));
    for (int k = 0; k < per; k++) {              // freeze plugs on the outer side
      const double z = -k * P - sh, v = 0.5 * (hb + foot + H - deck); if (H - deck - hb - foot < 0.36 * B) continue;
      Frame3 f; f.o = bank[size_t(b)].at(ex[size_t(b)] * (Rj - 1.5), v, z); f = Frame3::along(f.o, bank[size_t(b)].a * ex[size_t(b)]);
      q.add(lathe(f, {{0, 0}, {0.16 * B, 0}, {0.16 * B, 3}, {0.12 * B, 3}, {0.11 * B, 1.8}, {0, 1.8}}, 18));
    }
    add("cylinder block", "block", 0, metal_block, std::move(q), cut_of(b));
  }
  // ---- crankcase: walls from the pan rails up to the banks ----
  Solid cc; Frame3 across;                       // world x, y, along z
  Loop shell;                                    // all corners seen from the front, for the end plates
  const double Wc = Re + 3; double yr = -1.4 * rm;
  auto corner = [&](int b, double u, double v) { const V3 q = bank[size_t(b)].at(u, v, 0); return Xy{q.x, q.y}; };
  const Xy C = corner(banks - 1, ub, hb), Cu = corner(banks - 1, ub, hb + 1.5 * t); yr = std::min(yr, C.y);
  double xr = two ? std::max(Wc, std::min(C.x, 1.15 * Wc)) : Wc; if (flat || C.y <= yr + 0.5) xr = C.x;
  const double pan_top = yr;
  if (C.y > yr + 0.5) for (int e : {-1, 1}) {
    Loop w; const double x0 = two ? 0 : offset, cx = C.x - x0;
    if (cx < xr) w = {{xr, yr}, {xr + t, yr}, {xr + t, C.y + t}, {cx, C.y + t}, {cx, C.y}, {xr, C.y}};
    else { const double k = std::hypot(cx - xr, C.y - yr); const Xy m{(C.y - yr) / k * t, -(cx - xr) / k * t}; w = {{xr, yr}, {xr + m.x, yr}, {cx + m.x, C.y + m.y}, {Cu.x - x0, Cu.y}, {cx, C.y}}; }
    for (auto& p : w) { p.x = e * p.x + (e > 0 ? x0 : (two ? 0 : x0)); shell.push_back(p); }
    cc.add(prism(across, w, {}, zr, zf));
  } else for (int e : {-1, 1}) { shell.push_back({e * C.x, C.y}); shell.push_back({e * Cu.x, Cu.y}); }
  if (two) {                                     // between the banks
    const Xy I = corner(1, -ub_in, hb), Iu = corner(1, -ub_in, hb + 1.5 * t);
    if (I.x > 0.5) {
      const double y = std::max(I.y, Re + 3); Loop w;
      if (flat) w = {{I.x, I.y}, {I.x + t, I.y}, {I.x + t, y + t}, {-I.x - t, y + t}, {-I.x - t, I.y}, {-I.x, I.y}, {-I.x, y}, {I.x, y}};
      else w = {{I.x, I.y}, {Iu.x, Iu.y}, {-Iu.x, Iu.y}, {-I.x, I.y}};
      if (flat && y - I.y < 0.5) w = {{I.x, I.y}, {I.x + t, I.y}, {I.x + t, I.y + t}, {-I.x - t, I.y + t}, {-I.x - t, I.y}, {-I.x, I.y}};
      for (auto& p : w) shell.push_back(p);
      cc.add(prism(across, w, {}, zr, zf));
    } else shell.push_back({0, Iu.y});
  } else { shell.push_back(corner(0, -ub, hb + t)); shell.push_back(corner(0, ub, hb + t)); }
  auto bulkhead = [&](double top) { const double lid = flat ? std::max(ub, Re + 3) : 3 * H; Loop o{{-xr, -1.45 * rm}, {xr, -1.45 * rm}, {xr, lid}, {-xr, lid}}; for (int b = 0; b < banks; b++) o = clip(o, bank[size_t(b)].b.x, bank[size_t(b)].b.y, top); return o; };
  const Loop journal = circle(rm + 0.6, 28);
  const double bw = std::max(main_len - 1.6, 3.0);
  for (int k = 0; k + 1 < per; k++) {
    const double z = 0.5 * (throw_z(k) + throw_z(k + 1)); cc.add(prism(across, bulkhead(hs), {journal}, z - bw / 2, z + bw / 2));
    for (int e : {-1, 1}) for (int q : {0, 1}) cc.add(hex(Frame3::along({e * 1.28 * rm, -1.45 * rm, z + (q - 0.5) * 0.5 * bw}, {0, -1, 0}), 0.26 * rm, 0.16 * rm));
  }
  const double te = std::min(8.0, 0.08 * B);
  Loop ends = hull(shell);
  for (double z : {zf - te, zr}) cc.add(prism(across, ends, {journal}, z, z + te));
  for (int e : {-1, 1}) if (!flat && C.y - yr > 0.3 * B) for (int k = 0; k <= per; k++) {  // ribs
    const double z = std::clamp(-(k - 0.5) * P - off / 2, zr + 3, zf - 7), x0 = two ? 0 : offset; const bool in = C.x - x0 < xr; const double top = in ? C.y : yr + 0.9 * (C.y - yr), xt = in ? xr : xr + (C.x - x0 - xr) * 0.9;
    Loop w{{xr + 0.6 * t, yr + 2}, {xr + t + 3.5, yr + 2}, {xt + t + 3.5, top}, {xt + 0.6 * t, top}}; for (auto& p : w) p.x = e * p.x + x0; cc.add(prism(across, w, {}, z, z + 4));
  }
  add("crankcase", "block", 0, metal_block, std::move(cc), flat ? 0 : two ? 1 : 0);

  // ---- oil pan ----
  {
    const double x0 = two ? 0 : offset, x1 = xr + t, y1 = std::min(-(Re + 4), yr - 10), y2 = y1 - 0.42 * B, deep = std::min(0.55 * (zf - zr), 330.0); const Frame3 up{{x0, 0, 0}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}};
    Solid q; const Loop out = rounded_box(zr, -x1, zf, x1, 12), in = rounded_box(zr + 3, -x1 + 3, zf - 3, x1 - 3, 9);
    q.add(prism(up, rounded_box(zr, -x1 - 5, zf, x1 + 5, 6), {in}, yr - 4, yr)); q.add(prism(up, out, {in}, y1, yr - 4));
    const double sx = 0.82 * x1; const Loop so = rounded_box(zr + 6, -sx, zr + 6 + deep, sx, 14), si = rounded_box(zr + 9, -sx + 3, zr + 3 + deep, sx - 3, 11);
    q.add(prism(up, out, {si}, y1 - 3, y1)); q.add(prism(up, so, {si}, y2, y1 - 3)); q.add(prism(up, so, {}, y2 - 3, y2));
    q.add(hex(Frame3::along({x0 + sx, y2 + 14, zr + 6 + 0.3 * deep}, {1, 0, 0}), 17, 9));
    const int nb = std::max(3, int((zf - zr) / 60)); for (int k = 0; k < nb; k++) for (int e : {-1, 1}) q.add(hex(Frame3::along({x0 + e * (x1 + 1), yr - 4, zr + 14 + (zf - zr - 28) * k / (nb - 1)}, {0, -1, 0}), 7, 4));
    Body& b = add("oil pan", "block", 0, Mat::Aluminium, std::move(q)); b.apart = {0, -1.9 * D0, 0};
  }

  // ---- heads and covers ----
  const double pd = std::min(0.29 * B, 0.46 * hh), pv = H + 0.5 * hh, pi = two && !flat ? H + hh - pd - 1 : pv, fi = two && !flat ? 1.5 : 6;  // port flange radius and height; intake ports sit high in a V
  for (int b = 0; b < banks; b++) {
    const double sh = b ? off : 0; const Frame3& f = bank[size_t(b)]; const Frame3& pf = plan[size_t(b)]; const V3 up = f.b;
    {                                            // head: a slab whose underside opens into the roofs
      Solid q; const Loop out = rounded_box(zr, -uf, zf, uf, 6); std::vector<Loop> holes; for (int k = 0; k < per; k++) { holes.push_back(circle(R, kBore, -k * P - sh)); std::reverse(holes.back().begin(), holes.back().end()); }
      Loop all = out; for (auto& h : holes) all.insert(all.end(), h.begin(), h.end());
      for (auto& p : all) q.p.push_back(pf.at(p.x, p.y, H));
      for (auto x : triangulate(out, holes)) q.tri.push_back({x[0], x[2], x[1]});
      const int base = int(q.p.size()), m = int(out.size()); for (double v : {H, H + hh}) for (auto& p : out) q.p.push_back(pf.at(p.x, p.y, v));
      for (int i = 0; i < m; i++) { const int j = (i + 1) % m; q.tri.push_back({base + i, base + j, base + m + j}); q.tri.push_back({base + i, base + m + j, base + m + i}); }
      for (auto x : triangulate(out, {})) q.tri.push_back({base + m + x[0], base + m + x[1], base + m + x[2]});
      for (int k = 0; k < per; k++) {
        std::vector<std::vector<V3>> row; auto ring = [&](double rr, bool low) { std::vector<V3> o; for (int i = 0; i < kBore; i++) { const double a = 2 * kPi * i / kBore, z = rr * std::cos(a), u = rr * std::sin(a); o.push_back(pf.at(z - k * P - sh, u, H + (low ? 0 : roof * (1 - std::fabs(u) / R)))); } return o; };
        row.push_back(ring(R, true)); for (double x : {1.0, 0.75, 0.5, 0.25, 0.0}) row.push_back(ring(x * R, false));
        const Solid d = revolve(row); const int b0 = int(q.p.size()); q.p.insert(q.p.end(), d.p.begin(), d.p.end()); for (auto x : d.tri) q.tri.push_back({b0 + x[0], b0 + x[2], b0 + x[1]});  // seen from inside
      }
      // revolve() left the rims' normals; everything is shaded together here
      Solid h = shaded(q);
      for (int k = 0; k < per; k++) for (int e : {-1, 1}) h.add(lathe(Frame3::along(f.at(e * (uf - 1), e == ex[size_t(b)] ? pv : pi, -k * P - sh), f.a * e), {{0, 0}, {pd, 0}, {pd, e == ex[size_t(b)] ? 7 : fi + 1}, {0, e == ex[size_t(b)] ? 7 : fi + 1}}, 20));
      Body& w = add("head", b ? "top 1" : "top 0", 0, Mat::Aluminium, std::move(h), cut_of(b)); w.apart = up * (2.3 * D0);
    }
    {                                            // cover over the cams
      const double v0 = H + hh, top = H + ve; auto arch = [&](double rr, double foot) { const int m = n > 8 ? 16 : 24; Loop p = circle(rr, m, -ue, top); for (auto& x : circle(rr, m, ue, top)) p.push_back(x); p.push_back({-foot, v0}); p.push_back({foot, v0}); return clip(hull(p), 0, -1, -v0); };
      const Loop outer = arch(Ro + wall, uh), inner = arch(Ro, uh - wall); Solid q;
      auto shell_of = [&](const Loop& o, const Loop& i) {  // both start and end on the floor: a bridge of even thickness
        auto from_right = [&](Loop l) { size_t k = 0; for (size_t j = 0; j < l.size(); j++) if (l[j].y < v0 + 1e-6 && l[j].x > l[k].x - (l[k].y < v0 + 1e-6 ? 0 : 1e9)) k = j; std::rotate(l.begin(), l.begin() + long(k), l.end()); return l; };
        Loop a = from_right(o), c = from_right(i); std::reverse(c.begin(), c.end()); a.insert(a.end(), c.begin(), c.end()); return a;
      };
      q.add(prism(f, shell_of(outer, inner), {}, zr + wall, zf - wall)); q.add(prism(f, outer, {}, zf - wall, zf)); q.add(prism(f, outer, {}, zr, zr + wall));
      const int ribs = std::max(4, 2 * per + 1); for (int k = 0; k < ribs; k++) { const double z = zr + 10 + (zf - zr - 20) * k / (ribs - 1); q.add(prism(f, shell_of(arch(Ro + wall + 3, uh), outer), {}, z - 1.6, z + 1.6)); }
      for (int e : {-1, 1}) { Loop l{{e * uh, v0}, {e * uf, v0}, {e * uf, v0 + 6}, {e * (uh - 0.5), v0 + 6}}; q.add(prism(f, l, {}, zr, zf)); }
      const int bolts = 2 * per + 1; for (int k = 0; k < bolts; k++) for (int e : {-1, 1}) q.add(hex(Frame3::along(f.at(e * (uh + 3.5), v0 + 6, zr + 9 + (zf - zr - 18) * k / (bolts - 1)), up), 6.5, 5));
      if (b == 0) q.add(lathe(Frame3::along(f.at(-ex[size_t(b)] * ue, top + Ro + wall - 2, -sh + 0.5 * P * (per > 1 ? -1 : 0.7)), up), {{0, 0}, {0.17 * B, 0}, {0.17 * B, 14}, {0.13 * B, 18}, {0, 18}}, 12));
      Body& w = add("cam cover", b ? "top 1" : "top 0", 2, Mat::Paint, std::move(q), cut_of(b)); w.apart = up * (4.6 * D0);
    }
    {                                            // spark plugs with their coils, down the middle
      const double free = std::min(uc[0] - R0[0] - most[0], uc[1] - R0[1] - most[1]) - 1, tr = std::clamp(free, 2.0, 0.13 * B), top = H + ve + Ro + wall; Solid q, c;
      for (int k = 0; k < per; k++) {
        const Frame3 w = Frame3::along(f.at(0, H + roof, -k * P - sh), up);
        q.add(lathe(w, {{0, 0}, {5, 0}, {5, 14}, {9, 14}, {9, 24}, {4.5, 26}, {4.5, 0.75 * hh}, {tr, 0.75 * hh}, {tr, top - H - roof}, {0, top - H - roof}}, n > 8 ? 10 : 14));
        c.add(prism({w.o + up * (top - H - roof), f.c, f.a, f.b}, rounded_box(-0.20 * B, -0.13 * B, 0.20 * B, 0.13 * B, 5), {}, 3.2, 17));
      }
      Body& w = add("spark plugs", b ? "top 1" : "top 0", 5, Mat::Steel, std::move(q)); w.apart = up * (3.4 * D0);
      Body& v = add("coils", b ? "top 1" : "top 0", 5, Mat::Rubber, std::move(c)); v.apart = up * (5.2 * D0);
    }
    for (int k = 0; k < 2; k++) {                // camshafts: the outline whose flat follower rises with the solver's lift
      const double e = k ? ex[size_t(b)] : -ex[size_t(b)]; const V3 axis = f.a * (e * sa) + f.b * ca, from = f.at(e * uc[k], H + vc[k], 0); const double dir = std::atan2(-axis.x, -axis.y);  // clockwise from up, towards the valve
      Solid q; Frame3 own; q.add(lathe(own, {{0, zr + 8}, {std::max(5.0, 0.55 * R0[k]), zr + 8}, {std::max(5.0, 0.55 * R0[k]), zf - 8}, {0, zf - 8}}, 16));
      for (int i = 0; i < n; i++) if (shape_->place[size_t(i)].row == b) {
        Loop l; const int m = 60; auto sup = [&](double w) { double a = std::fmod(2 * (dir - w) / kDeg - shape_->fire_deg[size_t(i)], 720); if (a < 0) a += 720; return R0[k] + lift(k, a * kDeg); };
        l = circle(5 * R0[k] + 5 * most[k], 8); for (int j = 0; j < m; j++) { const double w = 2 * kPi * j / m; l = clip(l, std::sin(w), std::cos(w), sup(w)); }  // cut to shape by the follower in every position
        for (int j = 0; j < nv[k]; j++) { const double z = zc(i) + (j - 0.5 * (nv[k] - 1)) * sz[k]; q.add(prism(own, l, {}, z - 0.055 * B, z + 0.055 * B)); }
      }
      Body& w = add("camshaft", "", 2, Mat::Steel, std::move(q)); w.motion = Body::Cam; w.rest.o = from; w.apart = up * (3.8 * D0); w.side = k;
    }
  }

  // ---- what moves in every cylinder ----
  const double Rp = R - 0.5, Ri = 0.41 * B, gap_pin = 0.5 * rod.t_small + 1.2;
  Solid piston;
  {
    const double edge = -1e3 * piston_pose[0].y; (void)edge;
    auto crown = [&](double z, double u) {      // the solver's crown, with pockets as deep as the valves need
      double y = 1e3 * (mesh.crown(u * 1e-3, 0) - mesh.crown(R * 1e-3, 0));
      for (int k = 0; k < 2; k++) for (int j = 0; j < nv[k]; j++) {
        const double e = k ? 1 : -1, zv = (j - 0.5 * (nv[k] - 1)) * sz[k], ys = roof * (1 - xs[k] / R);
        for (int d = -80; d <= 80; d += 2) {
          const double l = lift(k, std::fmod(d + 720, 720) * kDeg); if (l < 0.05) continue;
          const double cu = e * xs[k] - e * sa * l, cv = ys - ca * l, du = u - cu, dz = z - zv; if (std::hypot(du / ca, dz) > rv[k] + 0.075 * B) continue;
          y = std::min(y, cv - e * du * sa / ca - 1.3 - 1e3 * piston_pose[size_t((d + 720) % 720)].y);
        }
      }
      return y;
    };
    std::vector<std::vector<V3>> row; double low = 0;
    auto ring = [&](double rr, double h) { std::vector<V3> o; for (int i = 0; i < kBore; i++) { const double a = 2 * kPi * i / kBore; o.push_back({rr * std::sin(a), h, rr * std::cos(a)}); } return o; };
    // from the ceiling inside down the skirt, up the outside and over the crown
    std::vector<std::vector<V3>> tops; for (double x : n > 8 ? std::vector<double>{1.0, 0.82, 0.58, 0.32, 0.0} : std::vector<double>{1.0, 0.86, 0.7, 0.52, 0.34, 0.17, 0.0}) { auto o = ring(x * Rp, 0); for (auto& p : o) { p.y = crown(p.z, x == 1.0 ? p.x * R / Rp : p.x); low = std::min(low, p.y); } tops.push_back(std::move(o)); }
    double rim = 0; for (auto& p : tops[0]) rim = std::min(rim, p.y);
    const double ceiling = std::max(std::min(low - 0.05 * B, -0.09 * B), pin_y + rod.R_small + 1.2), floor = pin_y - skirt, belt = -0.30 * B;
    row = {ring(0, ceiling), ring(Ri, ceiling), ring(Ri, 0.5 * (belt + ceiling)), ring(R - 0.05 * B, std::max(belt, floor + 2)), ring(R - 0.05 * B, floor), ring(Rp, floor)};
    for (int k = 2; k >= 0; k--) { const double v = rim - 0.075 * B - 0.058 * B * k; row.push_back(ring(Rp, v - 0.03 * B)); row.push_back(ring(Rp - 2.2, v - 0.03 * B)); row.push_back(ring(Rp - 2.2, v)); row.push_back(ring(Rp, v)); }
    for (auto& o : tops) row.push_back(o);
    for (auto& o : row) std::reverse(o.begin(), o.end());  // rows run round the way that makes the outside face out
    piston = revolve(row); if (piston.volume() < 0) { for (auto& o : row) std::reverse(o.begin(), o.end()); piston = revolve(row); }
    for (int e : {-1, 1}) { Frame3 f; f.o = {0, pin_y, e > 0 ? gap_pin : -0.40 * B}; piston.add(prism(f, circle(boss, 20), {}, 0, 0.40 * B - gap_pin)); }
    Solid rings; for (int k = 0; k < 3; k++) { const double v = rim - 0.075 * B - 0.058 * B * k; Frame3 f; f.a = {0, 0, 1}; f.b = {1, 0, 0}; f.c = {0, 1, 0}; rings.add(lathe(f, {{Rp - 2.6, v - 0.027 * B}, {R - 0.2, v - 0.027 * B}, {R - 0.2, v - 0.003 * B}, {Rp - 2.6, v - 0.003 * B}}, kBore, true)); }
    Solid pin; Frame3 f; f.o = {0, pin_y, 0}; pin.add(prism(f, circle(rod.r_small * std::cos(kPi / 24) - 0.4, 24), {}, -0.39 * B, 0.39 * B));
    Solid rs_; const double w = wr - 0.6, ts = pin_low - rod.R_small > Rc + 1 ? std::min(rod.t_small, w + 6) : w;
    rs_.add(prism({}, circle(rod.R_big, 28), {circle(rod.r_big, 28)}, -w / 2, w / 2));
    { Frame3 q; q.o = {0, L, 0}; rs_.add(prism(q, circle(rod.R_small, 24), {circle(rod.r_small, 24)}, -ts / 2, ts / 2)); }
    const double y0 = std::sqrt(std::max(rod.r_big * rod.r_big, rod.R_big * rod.R_big - 0.25 * rod.w_big * rod.w_big)) * 0.98, y1 = L - std::sqrt(std::max(rod.r_small * rod.r_small, rod.R_small * rod.R_small - 0.25 * rod.w_small * rod.w_small)) * 0.98;
    const double wt = 0.36 * w; rs_.add(prism({}, {{-0.5 * rod.w_big, y0}, {0.5 * rod.w_big, y0}, {0.5 * rod.w_small, y1}, {-0.5 * rod.w_small, y1}}, {}, -wt / 2, wt / 2));
    for (int e : {-1, 1}) rs_.add(prism({}, e < 0 ? Loop{{-0.5 * rod.w_big, y0}, {-0.32 * rod.w_big, y0}, {-0.30 * rod.w_small, y1}, {-0.5 * rod.w_small, y1}} : Loop{{0.32 * rod.w_big, y0}, {0.5 * rod.w_big, y0}, {0.5 * rod.w_small, y1}, {0.30 * rod.w_small, y1}}, {}, -0.42 * w, 0.42 * w));
    Solid one[2];
    for (int k = 0; k < 2; k++) { const double rr = rv[k], l = lv[k]; one[k] = lathe({}, {{0, 0}, {rr, 0}, {rr, 1.4}, {0.55 * rr, 1.4 + 0.30 * rr}, {1.25 * rs, 0.75 * rr + 1.4}, {rs, 1.2 * rr + 2}, {rs, l - bucket_h}, {rb[k], l - bucket_h}, {rb[k], l}, {0, l}}, n > 8 ? 10 : 14); }
    for (int i = 0; i < n; i++) {
      const int b = shape_->place[size_t(i)].row; const std::string with = "piston " + std::to_string(i); const V3 up = bank[size_t(b)].b;
      auto moving = [&](const char* name, Mat m, const Solid& q) { Body w; w.name = name; w.with = with; w.tree = 1; w.mat = m; w.solid = q; w.motion = Body::Piston; w.unit = i; w.rest = unit_[size_t(i)]; w.apart = up * (1.15 * D0); body.push_back(std::move(w)); };
      Solid own = piston; if (ex[size_t(b)] < 0) { for (auto& p : own.p) p.x = -p.x; for (auto& p : own.n) p.x = -p.x; for (auto& x : own.tri) std::swap(x[1], x[2]); }  // pockets on the side of their valves
      moving("piston", Mat::Piston, own); moving("rings", Mat::Iron, rings); moving("wrist pin", Mat::Steel, pin);
      Body w; w.name = "rod"; w.tree = 0; w.mat = Mat::Steel; w.solid = rs_; w.motion = Body::Rod; w.unit = i; w.rest = unit_[size_t(i)]; w.apart = up * (1.15 * D0); body.push_back(w);
      for (int k = 0; k < 2; k++) {
        const double e = k ? ex[size_t(b)] : -ex[size_t(b)]; const Frame3& u = unit_[size_t(i)]; Solid q;
        for (int j = 0; j < nv[k]; j++) { Solid v = one[k]; Frame3 at; at.o = {(j - 0.5 * (nv[k] - 1)) * sz[k], 0, 0}; v.move(at); q.add(v); }
        Body v; v.name = "valves"; v.tree = 2; v.mat = Mat::Steel; v.solid = std::move(q); v.motion = Body::Valve; v.unit = i; v.side = k; v.apart = up * (3.1 * D0);
        const V3 axis = u.a * (e * sa) + u.b * ca; v.rest = {u.at(e * xs[k], roof * (1 - xs[k] / R), 0), u.c, cross(axis, u.c), axis}; body.push_back(std::move(v));
      }
    }
  }

  // ---- crank ----
  {
    Solid q; const double rp = rod.r_big * std::cos(kPi / 28) - 0.35; const double nose = zf + 40;
    auto main = [&](double z0, double z1) { q.add(prism({}, circle(rm, 24), {}, z0, z1)); };
    for (int k = 0; k < per; k++) {
      double pin[2] = {0, 0}; for (int i = 0; i < n; i++) if (shape_->place[size_t(i)].col == k) pin[shape_->place[size_t(i)].row] = s.pin_deg[size_t(i)] * kDeg;
      const double z = throw_z(k), h = pin_len / 2, last = two ? pin[1] : pin[0];
      auto at = [&](double a, double z0, double z1) { Frame3 f; f.o = {r * std::sin(a), r * std::cos(a), 0}; q.add(prism(f, circle(rp, 24), {}, z0, z1)); };
      if (!two || shared) at(pin[0], z - h - 1, z + h + 1);
      else {
        const double m0 = z + h - wr - 0.5, m1 = m0 - wm + 0.5; at(pin[0], m0 - 1, z + h + 1); at(pin[1], z - h - 1, m1 + 1);
        Loop c; for (double a : {pin[0], pin[1]}) for (auto& p : circle(1.12 * rod.r_big, 24, r * std::sin(a), r * std::cos(a))) c.push_back(p); for (auto& p : circle(0.8 * rm, 24)) c.push_back(p);
        q.add(prism({}, hull(c), {}, m1, m0));
      }
      q.add(prism({}, turned(web(r, rod.r_big, rm, Rc), pin[0]), {}, z + h, z + h + ww)); q.add(prism({}, turned(web(r, rod.r_big, rm, Rc), last), {}, z - h - ww, z - h));
      if (k + 1 < per) main(throw_z(k + 1) + h + ww - 1, z - h - ww + 1);
    }
    main(throw_z(0) + pin_len / 2 + ww - 1, zf - 0.2); main(zr - 6, throw_z(per - 1) - pin_len / 2 - ww + 1);
    q.add(prism({}, circle(0.55 * rm, 20), {}, zf, nose));
    Body& b = add("crankshaft", "crank", 0, Mat::Iron, std::move(q)); b.motion = Body::Crank; b.apart = {0, -0.9 * D0, 0}; if (flat) b.apart = {0, 0, 0};
  }
  // ---- flywheel, front cover, pulleys, alternator, belt ----
  {
    Solid q = flywheel(std::max(1.12 * Re, 105.0), rm, zr - 6);
    Body& b = add("flywheel", "crank", 0, Mat::Steel, std::move(q)); b.motion = Body::Crank; b.apart = {0, flat ? 0 : -0.9 * D0, -1.4 * D0};
  }
  const double zp = zf + 14;
  {
    Loop o = shell; for (int b = 0; b < banks; b++) for (double u : {-0.62 * uh, 0.62 * uh}) o.push_back(corner(b, u, H + 0.8 * hh));
    Solid q; q.add(prism(across, hull(o), {circle(0.62 * rm, 24)}, zf, zp));
    Body& b = add("front cover", "block", 0, Mat::Aluminium, std::move(q), flat ? 0 : two ? 1 : 0); b.apart = {0, 0, 1.5 * D0};
  }
  {
    const double Rk = std::clamp(0.8 * Re, 50.0, 80.0), z0 = zp + 4, ra = 34, rap = 28; Xy al = two ? (flat ? Xy{0.0, std::max(ub, Re + 3) + t + ra + 20} : Xy{-(xr + t + ra + 16), 0.1 * Re}) : Xy{offset - (std::max(xr + t, uf) + ra + 6), 0.55 * Re};
    if (two && !flat) al = {0, H * std::cos(theta) + 0.55 * B};
    if (flat) al.y = std::max(al.y, Rk + 1.8 * rap + 45);
    const double wf = std::max(1.1 * Re, Rk + 42);
    const Xy wp = two ? (flat ? Xy{0.7 * wf, 0.72 * wf} : Xy{0.55 * Re, 0.62 * H}) : Xy{offset * 1.0 + 0.12 * B, 0.62 * H};
    auto pulley = [&](double rr) { return pulley_profile(rr, z0); };
    { Body& b = add("crank pulley", "crank", 0, Mat::Steel, lathe({}, pulley(Rk), 32)); b.motion = Body::Crank; b.apart = {0, flat ? 0 : -0.9 * D0, 2.6 * D0}; for (int k = 0; k < 4; k++) b.solid.add(hex(Frame3::along({0.5 * Rk * std::cos(k * kPi / 2), 0.5 * Rk * std::sin(k * kPi / 2), z0 + 13}, {0, 0, 1}), 10, 5)); }
    { Solid q; Frame3 f; f.o = {al.x, al.y, 0}; const double back = two ? zp + 27 : zp - 46;  // over two banks it hangs in front, else beside the block
      q.add(lathe(f, pulley(rap), 24));
      if (two) q.add(lathe(f, {{0, zp + 27.5}, {ra - 6, zp + 27.5}, {ra, zp + 33}, {ra, zp + 78}, {ra - 8, zp + 84}, {0, zp + 84}}, 24));
      else { q.add(lathe(f, {{0, back}, {ra - 8, back}, {ra, back + 7}, {ra, zp - 5}, {ra - 6, zp + 1}, {8, zp + 1}, {8, z0 + 1}, {0, z0 + 1}}, 24)); }
      if (two) q.add(prism(f, circle(8, 12), {}, zp + 0.1, z0 + 1)); else { Loop arm = circle(9, 10, al.x, al.y); const Xy to{offset - 0.75 * std::max(ub, Wc), al.y}; for (auto& p : circle(16, 10, to.x, to.y)) arm.push_back(p); q.add(prism(across, hull(arm), {}, zp + 0.05, zp + 3.2)); }
      Body& b = add("alternator", "front", 5, Mat::Aluminium, std::move(q)); b.apart = {0, 0, 2.6 * D0}; b.away = flat; }
    { Frame3 f; f.o = {wp.x, wp.y, 0}; Solid q = lathe(f, pulley(30), 24); q.add(prism(f, circle(9, 12), {}, zp + 0.05, z0 + 1)); Body& b = add("water pump", "front", 0, Mat::Steel, std::move(q)); b.apart = {0, 0, 2.6 * D0}; b.away = flat; }
    { Loop in, out; for (auto [c, rr] : {std::pair{Xy{0, 0}, Rk}, {al, rap}, {wp, 30.0}}) { for (auto& p : circle(rr + 0.5, 48, c.x, c.y)) in.push_back(p); for (auto& p : circle(rr + 4.5, 48, c.x, c.y)) out.push_back(p); }
      Body& b = add("belt", "belt", 0, Mat::Rubber, prism(across, hull(out), {hull(in)}, z0 + 4.5, z0 + 17.5)); b.apart = {0, 0, 2.6 * D0}; b.away = flat; }
  }

  // ---- headers and collectors ----
  const double De = s.header_d0_mm + 3, floor_y = pan_top - 0.9 * B - Re; std::vector<std::pair<V3, V3>> outlet;
  header_mm.assign(size_t(n), 0); runner_mm.assign(size_t(n), 0);
  for (int b = 0; b < banks; b++) {
    const Frame3& f = bank[size_t(b)]; const V3 o = f.a * ex[size_t(b)]; std::vector<int> cyl; for (int i = 0; i < n; i++) if (shape_->place[size_t(i)].row == b) cyl.push_back(i);
    std::sort(cyl.begin(), cyl.end(), [&](int x, int y) { return zc(x) > zc(y); });
    size_t at = 0; int size = std::min(4, per); if (per == 5 || per == 6) size = 3;
    Solid pipes; std::vector<Fan> fans;
    while (at < cyl.size()) {
      FanTask k; k.out = o; if (two) k.bulge = {b ? 1.0 : -1.0, 0, 0}; k.d = De; k.length = s.header_mm; k.first = 0.75 * De + (flat ? 0 : std::max(0.0, xr + t + 6 - uf) * (two ? 0 : 1)); Fan fan; bool ok = false; int m = std::min(size, int(cyl.size() - at));
      const double sd = b ? 1 : -1; k.way = flat ? std::vector<V3>{{-0.2 * sd, -0.5, -1}, {0, -0.7, -1}, {-0.3 * sd, -0.8, -1}, {0, -1, -0.8}, {0, -0.3, -1}} : std::vector<V3>{{0, -1, -0.62}, {0.12 * ex[size_t(b)], -1, -0.35}, {0, -1, -1}, {0, -1, 0}, {0.25 * ex[size_t(b)], -1, 0.0}, {0.5 * ex[size_t(b)], -1, 0.3}};
      for (; m >= 1 && !ok; m--) {
        k.port.clear(); for (int j = 0; j < m; j++) k.port.push_back(f.at(ex[size_t(b)] * (uf + 6.2), pv, zc(cyl[at + size_t(j)])));
        k.far = flat ? 200 + 0.5 * m * P : std::max(3.0 * De, (k.port[0].y - floor_y) * 1.1 - 2 * De); ok = solve_fan(k, fan);
        if (!ok && m == 1) { k.far = 2000; ok = solve_fan(k, fan); }
      }
      m = int(fan.pipe.size()); if (!m) break;
      for (int j = 0; j < m; j++) { header_mm[size_t(cyl[at + size_t(j)])] = path_length(fan.pipe[size_t(j)]); pipes.add(tube(fan.pipe[size_t(j)], [&](double x) { return 0.5 * (s.header_d0_mm + (s.header_d1_mm - s.header_d0_mm) * x) + 1.5; }, n > 8 ? 10 : 14)); }
      at += size_t(m); fans.push_back(fan);
    }
    for (auto& fan : fans) { const double pd1 = std::max(s.pipe_d_mm * (fans.size() > 1 || (banks > 1 && s.exhausts == 1) ? 0.75 : 1.0), 0.9 * De) + 3; add_collector(pipes, fan, s.header_d1_mm + 1, pd1, s.boost_bar > 0 ? 0 : 0.9 * B); outlet.push_back({fan.at + fan.dir * std::max(1.6 * (s.header_d1_mm + 1), 0.9 * fan.gap * double(fan.pipe.size())), fan.dir}); }
    Body& w = add("headers", b ? "exhaust 1" : "exhaust 0", 3, Mat::Header, std::move(pipes)); w.away = !flat; w.apart = f.b * (2.3 * D0) + o * (2.0 * D0);
    if (s.boost_bar > 0 && s.exhausts == 1) w.with = "exhaust 0";
    if (s.boost_bar > 0 && (b + 1 == banks || s.exhausts > 1)) {  // one for every exhaust system, with all of its collectors led into it
      const TurboSize z = TurboSize::fit(s, s.exhausts); const size_t before = body.size(); const V3 off = banks > 1 && s.exhausts == 1 ? V3{0, -2.3 * D0, 0} : w.apart; const std::string with = w.with;
      std::pair<V3, V3> to = outlet.back();
      if (outlet.size() > 1) { Solid q; to = add_join(q, outlet, std::max(0.75 * s.pipe_d_mm, 0.9 * De) + 3, s.pipe_d_mm + 3); add("crossover", with.c_str(), 3, Mat::Header, std::move(q)); }
      add_turbo(body, to.first, to.second, 1e3 * z.wheel_m, 1e4 * z.turbine_m2, off); for (size_t q = before; q < body.size(); q++) { body[q].with = with; body[q].apart = off; body[q].away = !flat; }
      outlet.clear();
    }
  }

  // ---- intake: runners of the model's length to a plenum of its volume ----
  {
    Solid pipes; const double Di = s.runner_d1_mm + 4; std::vector<std::vector<V3>> path; double far = 0, low = 1e9;
    const V3 o_in = bank[0].a * -ex[0];
    const double room = two && !flat ? std::min(1.2 * Di, std::max(14.0, (H + hh) * std::sin(theta) - uf * std::cos(theta) - 3)) : 0;  // from the middle of the V to a cover
    double slim = 1e9;                           // half the width of a runner in the V, so that its bend does not fold
    if (two && !flat) { const V3 p = bank[0].at(uf + fi + 0.2, pi, 0); const double out = std::max(4.0, (std::fabs(p.x) - 0.5 * room) / std::max(0.2, o_in.x)); slim = std::max(6.0, std::min(0.5 * room - 3, 0.75 * std::min(0.8 * Di, 0.85 * out / std::tan(0.5 * std::acos(o_in.y))))); }
    const double half = 0.62 * Di + 8;           // of the plenum, across
    for (int i = 0; i < n; i++) {
      const int b = shape_->place[size_t(i)].row; const Frame3& f = bank[size_t(b)]; const double e = -ex[size_t(b)]; const V3 p = f.at(e * (uf + fi + 0.2), pi, zc(i)), o = f.a * e; std::vector<V3> q;
      if (flat) {                                // up from the port, then in to the plenum over the crankcase
        const double side = b ? 1 : -1, x1 = std::min(half + 10, std::max(0.3 * half, std::fabs(p.x) - 1.2 * Di)); double a = 0.6 * Di, c = 1500;
        auto go = [&](double h) { return bent_path({p, p + o * h, V3{side * x1, p.y + h, p.z}}, 0.9 * Di); };
        if (path_length(go(a)) < s.runner_mm) { for (int k = 0; k < 50; k++) { const double h = 0.5 * (a + c); (path_length(go(h)) < s.runner_mm ? a : c) = h; } q = go(a); }
        else { double x0 = std::fabs(p.x) - 1.5 * Di, xa = x1, xb = x0; for (int k = 0; k < 50; k++) { const double x = 0.5 * (xa + xb); (path_length(bent_path({p, p + o * (0.6 * Di), V3{side * x, p.y + 0.6 * Di, p.z}}, 0.9 * Di)) > s.runner_mm ? xa : xb) = x; } q = bent_path({p, p + o * (0.6 * Di), V3{side * xa, p.y + 0.6 * Di, p.z}}, 0.9 * Di); }
        far = std::max(far, std::fabs(q.back().x)); low = std::min(low, q.back().y);
      } else if (!two) {                         // out of the port and up at a slant
        const V3 k = p + o * (0.32 * s.runner_mm), d = unit(o * 0.86 + V3{0, 0.5, 0}); double a = 0, c = 1500;
        for (int j = 0; j < 50; j++) { const double h = 0.5 * (a + c); (path_length(bent_path({p, k, k + d * h}, 1.2 * Di)) < s.runner_mm ? a : c) = h; } q = bent_path({p, k, k + d * a}, 1.2 * Di);
      } else {                                   // out of the port, then up
        const double out = std::max(4.0, (std::fabs(p.x) - 0.5 * room) / std::max(0.2, std::fabs(o.x))); const V3 k = p + o * std::min(out, 0.7 * s.runner_mm); double a = 0.2 * Di, c = 1500;
        auto go = [&](double h) { return bent_path({p, k, k + V3{0, h, 0}}, 0.8 * Di); };
        for (int j = 0; j < 50; j++) { const double h = 0.5 * (a + c); (path_length(go(h)) < s.runner_mm ? a : c) = h; } q = go(a); far = std::max(far, std::fabs(q.back().x)); low = std::min(low, q.back().y);
      }
      runner_mm[size_t(i)] = path_length(q); const double len = path_length(q);
      pipes.add(oval_tube(q, [&](double x) {     // flat enough to pass between the covers, with the area of the round pipe
        const double ro = 0.5 * (s.runner_d1_mm + (s.runner_d0_mm - s.runner_d1_mm) * x) + 2, u = room < 1.19 * Di ? 1.0 : std::min(1.0, x * len / (0.45 * Di)), a = std::min(ro, slim), across = ro + (a - ro) * u; return std::pair{across, std::min(ro * ro / across, 0.47 * P)};
      }, 14)); path.push_back(q);
    }
    const double z0 = zr + 6, z1 = zf - 6, len = z1 - z0, sec = s.plenum_L * 1e6 / len; Solid box; V3 end; double w, h;
    if (flat) { w = far; h = std::max(sec / (2 * w), 1.15 * Di); Frame3 f; box.add(prism(f, rounded_box(-w, low - h / 2, w, low + h / 2, 0.25 * h), {}, z0, z1)); end = {0, low, z0}; }
    else if (!two) {                             // its floor stands across the runners
      const V3 e = path[0].back(), d = unit(o_in * 0.86 + V3{0, 0.5, 0}); Frame3 f; f.o = {e.x, e.y, 0}; f.b = d; f.a = cross(d, f.c); w = half - 4; h = std::max(sec / (2 * w), 0.8 * Di);
      box.add(prism(f, rounded_box(-w, 0, w, h, 0.24 * std::min(h, 2 * w)), {}, z0, z1)); end = f.at(0, h / 2, z1);
    } else { w = far + half - 4; h = std::max(sec / (2 * w), 0.6 * Di); Frame3 f; double top = 0; for (auto& q : path) top = std::max(top, q.back().y); box.add(prism(f, rounded_box(-w, top, w, top + h, 0.24 * std::min(h, 2 * w)), {}, z0, z1)); end = {0, top + h / 2, z1};
      for (auto& q : path) if (q.back().y < top - 0.05) { const double ro = s.runner_d0_mm / 2 + 2, a = std::min(ro, slim); pipes.add(oval_tube({q.back(), {q.back().x, top, q.back().z}}, [&](double) { return std::pair{a, std::min(ro * ro / a, 0.47 * P)}; }, 14)); } }
    const double rt0 = std::min(0.5 * s.throttle_mm, 0.5 * std::min(h, 2 * w) - 9); Frame3 f = Frame3::along(end, {0, 0, flat ? -1.0 : 1.0}); const V3 lever = V3{0, 0, flat ? -20.0 : 20.0};  // a boxer breathes from the back, clear of the belt
    box.add(lathe(f, {{0, 0}, {rt0 + 9, 0}, {rt0 + 9, 6}, {rt0 + 3, 8}, {rt0 + 3, 34}, {rt0 + 8, 36}, {rt0 + 8, 42}, {rt0, 42}, {rt0, 20}, {0, 20}}, 24));  // throttle body, open to its plate
    box.add(lathe(Frame3::along(end + V3{rt0 + 3, 0, 0} + lever, {1, 0, 0}), {{0, 0}, {7, 0}, {7, 10}, {12, 10}, {12, 14}, {0, 14}}, 12));
    pipes.add(box); Body& v = add("intake", "intake", 3, Mat::Aluminium, std::move(pipes)); v.away = two; v.apart = two ? V3{0, (flat ? 3.0 : 6.4) * D0, 0} : bank[0].a * (-2.0 * D0) + bank[0].b * (2.3 * D0);
  }
}
}  // namespace rl
