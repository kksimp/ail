// Runs a program and prints the energy, cycles and instructions its process used (Apple silicon, no root needed).
// usage: energy PROGRAM ARGS...   prints: wall_ms W cpu_ms C energy_mj E cycles_m Y instr_m I
#include <libproc.h>
#include <mach/mach_time.h>
#include <spawn.h>
#include <stdio.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
extern char **environ;
static double now(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1e6; }
int main(int argc, char **argv) {
  if (argc < 2) return 2;
  posix_spawn_file_actions_t fa;
  posix_spawn_file_actions_init(&fa);
  posix_spawn_file_actions_addopen(&fa, 1, "/dev/null", 1, 0);
  double t0 = now();
  pid_t pid;
  if (posix_spawn(&pid, argv[1], &fa, NULL, argv + 1, environ)) return 3;
  struct rusage_info_v6 r = {0}, s;
  int st = 0, seen = 0;
  // The counters are gone once the child is reaped: keep the last sample taken while it ran.
  while (waitpid(pid, &st, WNOHANG) == 0) {
    if (proc_pid_rusage(pid, RUSAGE_INFO_V6, (rusage_info_t *)&s) == 0 && s.ri_cycles >= r.ri_cycles) { r = s; seen++; }
    usleep(2000);
  }
  double wall = now() - t0;
  if (!seen || st) { fprintf(stderr, "energy: no sample or status %d\n", st); return 4; }
  mach_timebase_info_data_t tb;
  mach_timebase_info(&tb);
  double cpu = (double)(r.ri_user_time + r.ri_system_time) * tb.numer / tb.denom / 1e6;
  printf("wall_ms %.0f cpu_ms %.0f energy_mj %.1f cycles_m %.0f instr_m %.0f\n", wall, cpu, r.ri_energy_nj / 1e6,
         r.ri_cycles / 1e6, r.ri_instructions / 1e6);
  return 0;
}
