// Command line program on the same library as the app.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "app.hpp"
#include "engine.hpp"
#include "tables.hpp"
#include <chrono>
#include <vector>

static int usage() {
  fprintf(stderr, "usage: revlab-tool <command>\n"
                  "  calc <x>                  the self test number\n"
                  "  sweep <engine.json> [from to step]   full-load power and torque\n"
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
      const auto r = rl::sweep(s, t, cal, rpm, 4);
      printf("%s\n%s\n", s.name.c_str(), s.title().c_str());
      printf("  rpm  lb-ft     hp    VE  IMEP  PMEP  FMEP  pmax spark   mbt kn  CA50  burn resid  Texh   BTE  Pcol  Tivc  Pivc  U/Sp uv/Sp us/Sp    NO cyc\n");
      for (auto& e : r) printf("%5.0f %6.1f %6.1f %5.3f %5.2f %5.2f %5.2f %5.1f %5.1f %5.1f %2s %5.1f %5.1f %5.3f %5.0f %5.3f %5.3f %5.0f %5.2f %5.2f %5.2f %5.2f %5.0f %3d\n", e.rpm, e.torque_Nm / 1.355818, e.power_W / 745.7, e.ve, e.imep_Pa / 1e5, e.pmep_Pa / 1e5, e.fmep_Pa / 1e5, e.p_max_Pa / 1e5, e.spark_deg, e.mbt_deg, e.knock_limited ? "KL" : "", e.th_50_deg, e.burn_deg, e.residual, e.T_exhaust_K, e.bte, e.p_collector_Pa / 1e5, e.T_ivc, e.p_ivc / 1e5, e.K_speed, e.u_ivc, e.u_prime / (2 * s.stroke_mm * 1e-3 * e.rpm / 60), e.NO_ppm, e.cycles);
      printf("%.1f s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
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
