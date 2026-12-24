// For the calling thread: run as soon as there is work, as sound programs do. Real-time priority where the system
// allows it, else a better nice value, else nothing. On processors with fast and slow cores it stays on the fast ones:
// a slow core takes up to twice as long as the sound lasts. Every step may be refused, and that is fine.
#pragma once
namespace rl {
void run_promptly();
// Numbers below 1e-38 become zero on this thread. Traces of fuel in the exhaust pipes shrink that far, and arithmetic on
// them is a hundred times slower.
void flush_tiny_numbers();
}
