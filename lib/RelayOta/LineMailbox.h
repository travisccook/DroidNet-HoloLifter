// LineMailbox.h — a fixed-size, single-producer single-consumer queue of text lines.
//
// The core-0 relay OTA task (the producer) pushes its log lines here; the loop task (the
// consumer) pops them and mirrors them to the mesh console, which belongs to the loop.
// Neither side blocks: a push into a full mailbox drops the line and counts it, and a line
// longer than LEN - 1 characters is cut. Lock-free (two atomic indices); pure C++,
// host-tested in test/test_line_mailbox.
// Copyright (c) 2026 Travis Cook. SPDX-License-Identifier: MIT
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace relayota {

template <size_t N, size_t LEN>
class LineMailbox {
  static_assert(N >= 1 && LEN >= 2, "LineMailbox needs at least one line of one character");

 public:
  // Producer only. False if the line was dropped (mailbox full) or null.
  bool push(const char* line) {
    if (!line) return false;
    uint32_t head = head_.load(std::memory_order_relaxed);
    uint32_t tail = tail_.load(std::memory_order_acquire);
    if (head - tail >= N) {
      dropped_.fetch_add(1, std::memory_order_relaxed);
      return false;
    }
    char* slot = lines_[head % N];
    strncpy(slot, line, LEN - 1);
    slot[LEN - 1] = '\0';
    head_.store(head + 1, std::memory_order_release);
    return true;
  }

  // Consumer only. Copies the oldest line into out (cut to outSize - 1) and removes it.
  bool pop(char* out, size_t outSize) {
    uint32_t tail = tail_.load(std::memory_order_relaxed);
    uint32_t head = head_.load(std::memory_order_acquire);
    if (tail == head || !out || outSize == 0) return false;
    strncpy(out, lines_[tail % N], outSize - 1);
    out[outSize - 1] = '\0';
    tail_.store(tail + 1, std::memory_order_release);
    return true;
  }

  // Consumer: the number of lines dropped since the last call.
  uint32_t takeDropped() { return dropped_.exchange(0, std::memory_order_relaxed); }

 private:
  char lines_[N][LEN] = {};
  std::atomic<uint32_t> head_{0}, tail_{0}, dropped_{0};
};

}  // namespace relayota
