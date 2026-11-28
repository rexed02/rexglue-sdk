// Copyright 2026 Fable II Recomp contributors.
// Released under the BSD license; see LICENSE in the SDK root.
#pragma once

#include <chrono>
#include <cstdint>
#include <memory>

namespace rex::graphics {

// Worker-thread-only host swap limiter. It neither changes the guest clock nor
// advertises a different video mode. Late frames reset the schedule, not burst.
class FrameLimiter {
 public:
  FrameLimiter();  // Out of line: VblankClock is incomplete here.
  ~FrameLimiter();
  FrameLimiter(const FrameLimiter&) = delete;
  FrameLimiter& operator=(const FrameLimiter&) = delete;
  // vblank_sync: instead of a software clock, wait for the display's next real
  // vertical blank (Windows: IDXGIOutput::WaitForVBlank on the game window's
  // monitor), so swaps stay phase-locked to the refresh instead of drifting
  // against it. A frame that arrives after a vblank it hasn't waited for goes
  // through at once (no extra wait), so at most one swap happens per refresh.
  // Falls back to the software clock when no output can be waited on.
  // vblank_offset_ms: release the swap this long after the vblank, so the
  // present lands mid-refresh instead of on the compositor's latch edge.
  void Pace(int frames_per_second, bool vblank_sync = false, int vblank_offset_ms = 0) {
    if (vblank_sync && frames_per_second > 0 && PaceToVblank(frames_per_second, vblank_offset_ms)) {
      rate_ = 0;
      return;
    }
    if (frames_per_second <= 0 || frames_per_second > 240) {
      rate_ = 0;
      return;
    }
    auto now = Clock::now();
    if (rate_ != frames_per_second) {
      previous_ = now;
      rate_ = frames_per_second;
      return;
    }
    auto period = std::chrono::duration_cast<Clock::duration>(
        std::chrono::duration<double>(1.0 / frames_per_second));
    auto deadline = previous_ + period;
    // Advance by the period, not to the wake time, so timer overshoot doesn't
    // add up into a lower rate. Only a whole period late resets the schedule.
    if (now < deadline) {
      WaitUntil(deadline);
      previous_ = deadline;
    } else {
      previous_ = now - deadline < period ? deadline : now;
    }
  }

 private:
  using Clock = std::chrono::steady_clock;
  void WaitUntil(Clock::time_point deadline);
  // Returns false if vblank sync isn't available (then the caller falls back).
  bool PaceToVblank(int frames_per_second, int offset_ms);
  class VblankClock;
  std::unique_ptr<VblankClock> vblank_clock_;
  bool vblank_clock_failed_ = false;
  uint64_t vblank_seen_ = 0;
  void* timer_ = nullptr;
  bool timer_attempted_ = false;
  Clock::time_point previous_{};
  int rate_ = 0;
};

}  // namespace rex::graphics
