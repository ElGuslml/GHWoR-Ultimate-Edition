// The driver's flip thread (wsi_common_videoout.c, cut out by driver-completion-test.sh) with a failed frame and a
// refused flip.
#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef int VkResult;
typedef int mtx_t, cnd_t;
enum { VK_SUCCESS = 0, VK_ERROR_DEVICE_LOST = -4, VK_TRUE = 1, PS5_VIDEO_OUT_FLIP_VSYNC = 1 };
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
struct wsi_device { VkResult (*WaitForFences)(int, uint32_t, const int *, int, uint64_t); };
struct wsi_videoout_swapchain { struct { const struct wsi_device *wsi; int device; } base; uint32_t in_flight; };
struct wsi_videoout_present { struct wsi_videoout_swapchain *chain; uint32_t buffer; int fence; };
struct wsi_videoout_output {
  mtx_t lock; cnd_t changed; int handle; int64_t flip_argument;
  struct { int64_t argument; bool held, pending; } buffer[4];
  struct wsi_videoout_present queue[8]; uint32_t queue_head, queue_count;
};
static struct wsi_videoout_output videoout_output;
static jmp_buf empty;
static void mtx_lock(mtx_t *m) { ++*m; }
static void mtx_unlock(mtx_t *m) { --*m; }
static void cnd_wait(cnd_t *c, mtx_t *m) { (void)c, (void)m; longjmp(empty, 1); }
static void cnd_broadcast(cnd_t *c) { ++*c; }
// A fence's number is its result, a buffer's flip is refused when `refused` names it.
static VkResult Wait(int d, uint32_t n, const int *f, int all, uint64_t t) { (void)d, (void)n, (void)all, (void)t; return *f; }
static int64_t flips[8];
static uint32_t flip_count, refused = 99;
static int sceVideoOutSubmitFlip(int h, int32_t b, int m, int64_t a) {
  (void)h, (void)m;
  if ((uint32_t)b == refused) return -1;
  flips[flip_count++] = b * 100 + a;
  return 0;
}
#include "driver-flip.inc"

int main(void) {
  const struct wsi_device wsi = {Wait};
  struct wsi_videoout_swapchain chain = {{&wsi, 0}, 4};
  const int fences[4] = {VK_SUCCESS, VK_ERROR_DEVICE_LOST, VK_SUCCESS, VK_SUCCESS};
  for (uint32_t i = 0; i < 4; ++i) {
    videoout_output.queue[i] = (struct wsi_videoout_present){&chain, i, fences[i]};
    videoout_output.buffer[i].pending = true;
  }
  videoout_output.queue_count = 4;
  refused = 2;
  if (!setjmp(empty)) videoout_flip_thread(NULL);
  int failures = 0;
#define CHECK(ok, what) (printf("%s %s\n", (ok) ? "ok  " : "FAIL", what), failures += !(ok))
  CHECK(flip_count == 2 && flips[0] == 1 && flips[1] == 302, "an unfinished frame is not shown, the next good one is");
  CHECK(videoout_output.buffer[1].argument == 0 && videoout_output.buffer[2].argument == 0, "neither counts as flipped");
  CHECK(chain.in_flight == 0 && videoout_output.queue_count == 0, "all leave the queue: the swapchain can go");
  CHECK(!videoout_output.buffer[1].pending && !videoout_output.buffer[2].pending, "their buffers are free again");
  return failures != 0;
}
