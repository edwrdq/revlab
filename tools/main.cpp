// Command line program on the same library as the app.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "app.hpp"
#include "engine.hpp"
#include "prompt.hpp"
#include "scenes.hpp"
#include "sound_check.hpp"
#include "tables.hpp"
#include "waves.hpp"
#include <chrono>
#include <vector>

static int usage() {
  fprintf(stderr, "usage: revlab-tool <command>\n"
                  "  calc <x>                  the self test number\n"
                  "  sweep <engine.json> [from to step]   full-load power and torque\n"
                  "  fingerprint [engine.json...]  solved numbers at full precision, to compare two versions of the code\n"
                  "  solve <engine.json> <rpm> [throttle]  one speed, solved until cycles repeat\n"
                  "  ports <engine.json> <rpm> [header mm]   pressure at the valves over one cycle, as CSV, and the header's echo\n"
                  "  wav <engine.json> <idle|rev|slow|limiter|pull|lift> <out.wav>   the live engine's sound\n"
                  "  live <engine.json> [rpm]  speed of the live engine on this computer\n"
                  "  listen <file.wav> [rpm [degrees per cycle]]   faults in a recording; with a steady speed also aliasing\n"
                  "  tables [out.bin]          solve the chemistry tables again\n"
                  "  frame <out.ppm> [w h]     write a viewport image\n");
  return 2;
}
int main(int argc, char** argv) {
  if (argc < 2) return usage();
  const std::string c = argv[1];
  try {
    if (c == "calc" && argc > 2) { printf("%.17g\n", rl::self_test_value(atof(argv[2]))); return 0; }
    if (c == "sweep" && argc > 2) {  // sweep <engine.json> [from to step]
      const rl::EngineSpec s = rl::EngineSpec::load(argv[2]);
      auto t = std::make_shared<rl::Tables>(rl::Tables::load(std::string(REVLAB_ROOT) + "/data/tables.bin"));
      const double a = argc > 5 && argv[3][0] != '-' ? atof(argv[3]) : 1500, b = argc > 5 && argv[3][0] != '-' ? atof(argv[4]) : s.limit_rpm, d = argc > 5 && argv[3][0] != '-' ? atof(argv[5]) : 500;
      std::vector<double> rpm;
      for (double x = a; x <= b + 1; x += d) rpm.push_back(x);
      const auto t0 = std::chrono::steady_clock::now();
      rl::Calibration cal;
      // for studies: --cal intensity,decay,heat,frictionA_bar,frictionC_bar,discharge
      for (int i = 3; i + 1 < argc; i++) if (!strcmp(argv[i], "--cal")) {
        double v[6];
        if (sscanf(argv[i + 1], "%lf,%lf,%lf,%lf,%lf,%lf", v, v + 1, v + 2, v + 3, v + 4, v + 5) != 6) return usage();
        cal.turbulence_intensity = v[0]; cal.turbulence_decay = v[1]; cal.wall_heat = v[2]; cal.friction_A_Pa = v[3] * 1e5; cal.friction_C_Pa_s_m = v[4] * 1e5; cal.valve_discharge = v[5];
      }
      // for studies: --measured flow,friction, each times the measured law, 0 for the law of before
      for (int i = 3; i + 1 < argc; i++) if (!strcmp(argv[i], "--measured") && sscanf(argv[i + 1], "%lf,%lf", &cal.measured_flow, &cal.measured_friction) != 2) return usage();
      const auto r = rl::sweep(s, t, cal, rpm, 4);
      printf("%s\n%s\n", s.name.c_str(), s.title().c_str());
      printf("  rpm  lb-ft     hp    VE  IMEP  PMEP  FMEP  pmax spark   mbt kn  CA50  burn resid  Texh   BTE  Pcol  Tivc  Pivc  U/Sp uv/Sp us/Sp    NO cyc\n");
      for (auto& e : r) printf("%5.0f %6.1f %6.1f %5.3f %5.2f %5.2f %5.2f %5.1f %5.1f %5.1f %2s %5.1f %5.1f %5.3f %5.0f %5.3f %5.3f %5.0f %5.2f %5.2f %5.2f %5.2f %5.0f %3d\n", e.rpm, e.torque_Nm / 1.355818, e.power_W / 745.7, e.ve, e.imep_Pa / 1e5, e.pmep_Pa / 1e5, e.fmep_Pa / 1e5, e.p_max_Pa / 1e5, e.spark_deg, e.mbt_deg, e.knock_limited ? "KL" : "", e.th_50_deg, e.burn_deg, e.residual, e.T_exhaust_K, e.bte, e.p_collector_Pa / 1e5, e.T_ivc, e.p_ivc / 1e5, e.K_speed, e.u_ivc, e.u_prime / (2 * s.stroke_mm * 1e-3 * e.rpm / 60), e.NO_ppm, e.cycles);
      printf("%.1f s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
      return 0;
    }
    if (c == "fingerprint") {
      const auto t = std::make_shared<const rl::Tables>(rl::Tables::load(std::string(REVLAB_ROOT) + "/data/tables.bin"));
      std::vector<std::string> f(argv + 2, argv + argc);
      if (f.empty()) for (const char* id : {"k20a2", "single", "inline6", "flat4", "v8", "v12"}) f.push_back(std::string(REVLAB_ROOT) + "/data/engines/" + id + ".json");
      for (auto& x : f) {
        const rl::EngineSpec s = rl::EngineSpec::load(x);
        const auto r = rl::sweep(s, t, rl::Calibration(), {2000, 4000, 6000}, 4);
        for (auto& e : r) printf("%s %.0f torque %.12g ve %.12g pmax %.12g Texh %.12g NO %.12g spark %.12g residual %.12g\n", s.id.c_str(), e.rpm, e.torque_Nm, e.ve, e.p_max_Pa, e.T_exhaust_K, e.NO_ppm, e.spark_deg, e.residual);
      }
      return 0;
    }
    if (c == "ports" && argc > 3) {
      rl::EngineSpec s = rl::EngineSpec::load(argv[2]);
      if (argc > 4) s.header_mm = atof(argv[4]);
      rl::Engine* e = nullptr;
      const auto r = rl::solve_speed(s, std::make_shared<const rl::Tables>(rl::Tables::load(std::string(REVLAB_ROOT) + "/data/tables.bin")), rl::Calibration(), atof(argv[3]), {}, &e);
      const std::unique_ptr<rl::Engine> own(e);
      const auto g = rl::log_ports(*e);
      const auto x = rl::header_echo(g);
      printf("# %s, %.0f rpm, header %.0f mm: %.1f N m, filling %.3f, residual gas %.2f%%\n", s.name.c_str(), r.rpm, 1e3 * g.header_m, r.torque_Nm, r.ve, 100 * r.residual);
      printf("# %.2f bar leaves the exhaust valve at %.0f deg, %.2f bar is back at %.0f deg, %.2f ms later. By hand: %.2f ms at u + c and c - u, %.2f ms for 2L/c\n", x.sent_bar, x.sent_deg, x.back_bar, x.back_deg, 1e3 * x.solved_s, 1e3 * x.ridden_s, 1e3 * x.still_s);
      printf("deg,p_cyl_bar,p_exhaust_bar,out_bar,back_bar,T_exhaust_K,u_exhaust_m_s,p_intake_bar,T_intake_K,u_intake_m_s,lift_exhaust,lift_intake\n");
      int last = -1;
      for (auto& q : g.row) if (int(q.deg) != last) { last = int(q.deg); printf("%d,%.4f,%.4f,%.4f,%.4f,%.0f,%.1f,%.4f,%.0f,%.1f,%.3f,%.3f\n", last, q.p_cyl / 1e5, q.p_ex / 1e5, q.out, q.back, q.T_ex, q.u_ex, q.p_in / 1e5, q.T_in, q.u_in, q.lift_ex, q.lift_in); }
      return 0;
    }
    if ((c == "solve" && argc > 3) || (c == "wav" && argc > 4) || (c == "live" && argc > 2)) {
      const rl::EngineSpec s = rl::EngineSpec::load(argv[2]);
      const auto t = std::make_shared<const rl::Tables>(rl::Tables::load(std::string(REVLAB_ROOT) + "/data/tables.bin"));
      if (c == "solve") {
        rl::SteadyOptions o;
        if (argc > 4) o.throttle = atof(argv[4]);
        const auto e = rl::solve_speed(s, t, rl::Calibration(), atof(argv[3]), o);
        printf("%s at %.0f rpm\n  torque %.1f N m (%.1f lb-ft), power %.1f kW (%.1f hp), volumetric efficiency %.3f, brake efficiency %.1f%%\n"
               "  peak pressure %.1f bar, exhaust %.0f K, spark %.1f degrees before top centre%s, NO %.0f ppm, settled after %d cycles\n",
               s.name.c_str(), e.rpm, e.torque_Nm, e.torque_Nm / 1.355818, e.power_W / 1e3, e.power_W / 745.7, e.ve, 100 * e.bte, e.p_max_Pa / 1e5, e.T_exhaust_K, e.spark_deg, e.knock_limited ? " (held back by knock)" : "", e.NO_ppm, e.cycles);
      } else if (c == "wav") {
        rl::Live e(s, t, rl::Live::Spark::Inline, 0);
        const rl::Scene q = rl::play_scene(e, argv[3]);
        rl::write_wav(argv[4], q.sound);
        double hi = 0;
        for (float v : q.sound) hi = std::max(hi, double(std::fabs(v)));
        printf("%s: %.1f s, loudest sample %.2f of full scale\n", argv[4], double(q.sound.size()) / rl::Live::kRate, hi);
      } else {
        rl::run_promptly();  // as the sound thread
        for (int k = 0; k < 6; k++) {
          const int g = k % 3;
          rl::Live e(s, t, rl::Live::Spark::Thread, g, 1 + k / 3);
          e.throttle = 1; e.hold_rpm = argc > 3 ? atof(argv[3]) : s.limit_rpm;
          std::vector<float> b(96);
          for (int k = 0; k < 250; k++) e.generate(b.data(), 96);
          const auto a = std::chrono::steady_clock::now();
          for (int k = 0; k < 500; k++) e.generate(b.data(), 96);
          printf("grid %d, %d gas thread%s: %d cells, %.0f%% of real time at %.0f rpm\n", g, 1 + k / 3, k / 3 ? "s" : "", e.cells(), 100 * std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count(), e.rpm.load());
        }
      }
      return 0;
    }
    if (c == "listen" && argc > 2) {
      const auto x = rl::read_wav(argv[2]);
      const auto q = rl::check_sound(x, argc > 3 ? atof(argv[3]) : 0, 48000, argc > 4 ? atof(argv[4]) : 720);
      printf("%.1f s  peak %.3f  rms %.3f  clipped %zu  jumps %zu (worst %.0f times the usual, %.0f dB)", double(x.size()) / 48000, q.peak, q.rms, q.clipped, q.jumps, q.worst_jump, q.jump_dB);
      if (argc > 3) printf("  between harmonics %.1f dB at %.0f Hz (loudest %.0f Hz)  folded %.1f dB  cycle to cycle %.6f", q.between_dB, q.between_Hz, q.loudest_Hz, q.folded_dB, q.same_cycle);
      printf("\n");
      return 0;
    }
    if (c == "tables") {
      const std::string root = REVLAB_ROOT;
      rl::Tables t;
      t.burned.build(4);
      const auto m = rl::Mechanism::load(root + "/data/mechanism/isooctane_sk143.yaml");
      printf("%zu ignition points\n", t.ignition.size());
      t.ignition.build(m, 4);
      t.save(argc > 2 ? argv[2] : root + "/data/tables.bin");
      return 0;
    }
    if (c == "frame" && argc > 2) {
      const int w = argc > 4 ? atoi(argv[3]) : 720, h = argc > 4 ? atoi(argv[4]) : 540;
      rl::App app(std::string(REVLAB_ROOT) + "/data");
      const rl::Frame& f = app.frame(w, h);
      FILE* o = fopen(argv[2], "wb");
      if (!o) { fprintf(stderr, "cannot write %s\n", argv[2]); return 1; }
      fprintf(o, "P6\n%d %d\n255\n", w, h);
      for (uint8_t p : f.px) fwrite(f.palette + 3 * p, 1, 3, o);
      fclose(o);
      return 0;
    }
  } catch (const std::exception& e) { fprintf(stderr, "revlab-tool: %s\n", e.what()); return 1; }
  return usage();
}
