// The driver's own completion poll and wait (radv_ps5_winsys.c, cut out by driver-completion-test.sh), with the console's
// calls simulated. A hook runs other threads' work exactly between the poll's reads, then real threads race.
#include <inttypes.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define RADV_PS5_MAX_IN_FLIGHT 4096
struct radv_ps5_queue {
  volatile uint32_t *marker;
  uint64_t submitted_seq, completed_seq;
  uint32_t lost;
  pthread_mutex_t sync_lock;
  pthread_cond_t sync_cond;
};
static struct radv_ps5_queue the_queue;
static uint32_t the_marker;
static struct radv_ps5_queue *radv_ps5_queue_get(void) { return &the_queue; }

static _Thread_local void (*between)(void);
static void Hook(void) {
  void (*const run)(void) = between;
  if (run) {
    between = NULL;
    run();
    between = run;
  }
}
// The hook stands right before and right after each read of the poll.
#define p_atomic_read(at) ({ Hook(); __typeof__(*(at)) value_ = __atomic_load_n(at, __ATOMIC_ACQUIRE); Hook(); value_; })
#define p_atomic_set(at, to) __atomic_store_n(at, to, __ATOMIC_RELEASE)
#define p_atomic_cmpxchg(at, old, new) \
  ({ __typeof__(*(at)) old_ = (old); __atomic_compare_exchange_n(at, &old_, new, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE); old_; })
static void radv_ps5_cpu_flush(const void *at, size_t bytes) { (void)at, (void)bytes; Hook(); }
#define mtx_lock pthread_mutex_lock
#define mtx_unlock pthread_mutex_unlock
#define cnd_broadcast pthread_cond_broadcast
#define __builtin_ia32_pause() ((void)0)
static uint64_t skew_ns;
static uint64_t os_time_get_nano(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (uint64_t)t.tv_sec * 1000000000 + (uint64_t)t.tv_nsec + skew_ns;
}
static void radv_ps5_sleep_us(unsigned us) { skew_ns += (uint64_t)us * 1000; }

#include "driver-poll.inc"

static int failures;
static void Check(bool ok, const char *what) {
  printf("%s %s\n", ok ? "ok  " : "FAIL", what);
  failures += !ok;
}
static uint64_t gpu_done;
static void Set(uint64_t submitted, uint64_t done) {
  __atomic_store_n(&the_queue.submitted_seq, submitted, __ATOMIC_SEQ_CST);
  __atomic_store_n(&gpu_done, done, __ATOMIC_SEQ_CST);
  __atomic_store_n(&the_marker, (uint32_t)done, __ATOMIC_SEQ_CST);
}
static void Reset(uint64_t submitted, uint64_t done, uint64_t known) {
  Set(submitted, done);
  the_queue.completed_seq = known;
  the_queue.lost = 0;
}
static void OneMore(void) { Set(the_queue.submitted_seq + 1, the_queue.submitted_seq + 1); }
static void Many(void) { Set(the_queue.submitted_seq + 37, the_queue.submitted_seq + 30); }

// At each point between the poll's reads, let `step` happen once.
static void (*step)(void);
static int countdown;
static void At(void) {
  if (countdown-- == 0) step();
}
static bool EveryPoint(void (*what)(void), uint64_t submitted, uint64_t done) {
  bool ok = true;
  for (int point = 0; point < 12; ++point) {
    Reset(submitted, done, done);
    step = what, countdown = point, between = At;
    const uint64_t got = radv_ps5_queue_poll(&the_queue);
    between = NULL;
    ok &= got <= gpu_done && got >= done && the_queue.completed_seq <= gpu_done;
    ok &= radv_ps5_queue_poll(&the_queue) == gpu_done;
  }
  return ok;
}

static bool racing = true, wrong;
static void *Gpu(void *unused) {
  (void)unused;
  for (uint64_t at = gpu_done; __atomic_load_n(&racing, __ATOMIC_RELAXED);) {
    if (at == __atomic_load_n(&the_queue.submitted_seq, __ATOMIC_ACQUIRE)) continue;
    ++at;
    __atomic_store_n(&gpu_done, at, __ATOMIC_SEQ_CST);
    __atomic_store_n(&the_marker, (uint32_t)at, __ATOMIC_SEQ_CST);
  }
  return NULL;
}
static void *Poller(void *unused) {
  (void)unused;
  uint64_t last = 0;
  while (__atomic_load_n(&racing, __ATOMIC_RELAXED)) {
    const uint64_t got = radv_ps5_queue_poll(&the_queue);
    if (got > __atomic_load_n(&gpu_done, __ATOMIC_SEQ_CST) || got < last) __atomic_store_n(&wrong, true, __ATOMIC_RELAXED);
    last = got;
  }
  return NULL;
}

int main(void) {
  pthread_mutex_init(&the_queue.sync_lock, NULL);
  pthread_cond_init(&the_queue.sync_cond, NULL);
  the_queue.marker = &the_marker;
  const uint64_t wrap = UINT64_C(1) << 32;

  Check(EveryPoint(OneMore, 100, 100), "a submission finishes between the reads");
  Check(EveryPoint(Many, 100, 90), "several are made and finish between the reads");
  Check(EveryPoint(OneMore, wrap - 1, wrap - 1), "the marker's 32 bits roll over between the reads");
  Check(EveryPoint(Many, wrap + 5, wrap - 10), "the marker is before the roll-over, the submissions after");
  Reset(200, 150, 180);
  Check(radv_ps5_queue_poll(&the_queue) == 180, "a marker older than what is known changes nothing");
  Reset(5000, 5000 - RADV_PS5_MAX_IN_FLIGHT, 0);
  Check(radv_ps5_queue_poll(&the_queue) == 5000 - RADV_PS5_MAX_IN_FLIGHT, "the largest lag there can be counts");
#ifdef PATCHED
  Reset(100, 90, 90);
  the_marker = 101;
  Check(radv_ps5_queue_poll(&the_queue) == 90, "a marker past the submissions is refused");
  Reset(100, 90, 90);
  radv_ps5_device_lost();
  const uint64_t before = os_time_get_nano();
  Check(!radv_ps5_queue_wait_seq(&the_queue, 100, UINT64_MAX) && os_time_get_nano() - before < 1000000000,
        "a lost device ends a wait at once");
  Check(radv_ps5_queue_wait_seq(&the_queue, 90, UINT64_MAX), "what was finished stays finished");
#endif
  Reset(100, 90, 90);
  Check(!radv_ps5_queue_wait_seq(&the_queue, 100, UINT64_MAX), "a chip that stands still ends a wait");

  Reset(wrap - 2000, wrap - 2000, wrap - 2000);
  pthread_t gpu, pollers[2];
  pthread_create(&gpu, NULL, Gpu, NULL);
  for (int i = 0; i < 2; ++i) pthread_create(&pollers[i], NULL, Poller, NULL);
  const uint64_t until = os_time_get_nano() + 2000000000;
  while (os_time_get_nano() < until) {
    if (the_queue.submitted_seq - __atomic_load_n(&gpu_done, __ATOMIC_ACQUIRE) < 64)
      __atomic_store_n(&the_queue.submitted_seq, the_queue.submitted_seq + 1, __ATOMIC_RELEASE);
  }
  __atomic_store_n(&racing, false, __ATOMIC_RELAXED);
  pthread_join(gpu, NULL);
  for (int i = 0; i < 2; ++i) pthread_join(pollers[i], NULL);
  Check(!wrong, "two pollers against a running chip: never past it, never back");
  printf("%" PRIu64 " submissions raced, %d failures\n", the_queue.submitted_seq - (wrap - 2000), failures);
  return failures != 0;
}
