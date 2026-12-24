/* The whole interface between the C++ core and everything else.
   Plain C: no C++ types and no exceptions cross it. All calls are thread safe. */
#ifndef REVLAB_H
#define REVLAB_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct rl_engine rl_engine;

/* data_dir holds the engine files and generated tables. Never returns null unless out of memory;
   a problem with the data is reported by rl_state. */
rl_engine* rl_create(const char* data_dir);
void rl_destroy(rl_engine*);

/* Sends one command line. Writes a JSON reply, always terminated, cut to cap. Returns the full length. */
size_t rl_command(rl_engine*, const char* line, char* out, size_t cap);

/* Writes the current state as JSON. Same rules as rl_command. */
size_t rl_state(rl_engine*, char* out, size_t cap);

/* Draws the viewport. The output is 256 RGB palette entries (768 bytes) and then w*h pixel indices.
   Returns the byte count, or 0 if cap is too small. */
size_t rl_frame(rl_engine*, int w, int h, uint8_t* out, size_t cap);

#ifdef __cplusplus
}
#endif
#endif
