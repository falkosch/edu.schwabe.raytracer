#pragma once

#include "DisplayLine.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

namespace logging {

  class DisplayBuffer {
  public:
    static constexpr std::size_t MAX_LINES = 10000;

    void push(DisplayLine line);

    [[nodiscard]] std::vector<DisplayLine> snapshot() const;

    void clear();

    // Counts the changes of the lines (each push and clear), from any thread and without the lock: a reader keeps
    // its snapshot while the revision stays. Read it before the snapshot it stands for, so that a line pushed in
    // between only costs another snapshot.
    [[nodiscard]] std::uint64_t revision() const noexcept;

  private:
    mutable std::mutex mutex_;
    std::vector<DisplayLine> lines_;
    std::atomic<std::uint64_t> revision_{0};
  };

}
