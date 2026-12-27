#pragma once

#include "protocol_ipc.hpp"

#include <deque>
#include <utility>

namespace onekvm::rtsp {

// Protected by EncodedHub's mutex. A Live555 read consumes one NAL, while
// Core leases a complete access unit. Do not evict a partially sent picture.
class VideoQueue {
public:
  // Return true once per gap to request a random access point from Core.
  bool Push(std::vector<NalPacket> packets) {
    if (packets.empty())
      return false;
    if (packets.front().keyframe) {
      // Only the front access unit can already be on the wire.
      while (units_.size() > (next_ == 0 ? 0U : 1U))
        units_.pop_back();
      waiting_for_keyframe_ = false;
    } else if (waiting_for_keyframe_) {
      return false;
    } else if (units_.size() == kCapacity) {
      // Keep the intact prefix. Later inter pictures can depend on the
      // rejected picture even after the reader catches up.
      waiting_for_keyframe_ = true;
      return true;
    }
    units_.push_back(std::move(packets));
    return false;
  }

  bool Pop(NalPacket &packet) {
    if (units_.empty())
      return false;
    auto &unit = units_.front();
    packet = std::move(unit[next_++]);
    if (next_ == unit.size()) {
      units_.pop_front();
      next_ = 0;
    }
    return true;
  }

  void Clear() {
    units_.clear();
    next_ = 0;
    waiting_for_keyframe_ = true;
  }

private:
  static constexpr std::size_t kCapacity = 2;
  std::deque<std::vector<NalPacket>> units_;
  std::size_t next_ = 0;
  // The encoder may already be running for another viewer when we join.
  bool waiting_for_keyframe_ = true;
};

} // namespace onekvm::rtsp
