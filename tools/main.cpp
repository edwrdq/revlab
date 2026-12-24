// Command line program on the same library as the app.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "app.hpp"

static int usage() {
  fprintf(stderr, "usage: revlab-tool <command>\n"
                  "  calc <x>                  the self test number\n"
                  "  frame <out.ppm> [w h]     write a viewport image\n");
  return 2;
}
int main(int argc, char** argv) {
  if (argc < 2) return usage();
  const std::string c = argv[1];
  try {
    if (c == "calc" && argc > 2) { printf("%.17g\n", rl::self_test_value(atof(argv[2]))); return 0; }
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
