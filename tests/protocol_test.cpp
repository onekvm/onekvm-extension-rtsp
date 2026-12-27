#include "protocol_ipc.hpp"
#include "video_queue.hpp"

#include <cstdint>
#include <iostream>
#include <memory>
#include <vector>

namespace {

using onekvm::rtsp::NalPacket;
using onekvm::rtsp::VideoQueue;

bool TestTrackSelection() {
  using onekvm::rtsp::Codec;
  using onekvm::rtsp::VideoInfo;
  const VideoInfo h264{Codec::kH264, 1920, 1080, 16667, true};
  auto current = h264;
  current.duration_us = 33333;
  if (!current.Supported() || !current.SameTracks(h264))
    return false;
  current.codec = Codec::kH265;
  if (!current.Supported() || current.SameTracks(h264))
    return false;
  current = h264;
  current.audio_available = false;
  if (current.SameTracks(h264))
    return false;
  for (auto codec : {Codec::kMJPEG, Codec::kOpus, static_cast<Codec>(0)}) {
    current.codec = codec;
    if (current.Supported())
      return false;
  }
  return !VideoInfo{}.Supported();
}

std::vector<NalPacket> Picture(bool keyframe, std::vector<std::uint8_t> bytes) {
  auto owner = std::make_shared<std::vector<std::uint8_t>>(std::move(bytes));
  std::vector<NalPacket> packets;
  for (const auto &byte : *owner)
    packets.push_back({owner, &byte, 1, 16667, &byte == &owner->back(), keyframe});
  return packets;
}

bool Read(VideoQueue &queue, std::uint8_t byte, bool last) {
  NalPacket packet;
  return queue.Pop(packet) && packet.size == 1 && *packet.data == byte &&
         packet.end_access_unit == last;
}

bool TestInFlightKeyframe() {
  VideoQueue queue;
  auto frame = Picture(true, {1, 2, 3});
  std::weak_ptr<void> lease = frame.front().owner;
  queue.Push(std::move(frame));
  if (!Read(queue, 1, false))
    return false;
  queue.Push(Picture(false, {4}));
  queue.Push(Picture(true, {5, 6}));
  NalPacket extra;
  return !lease.expired() && Read(queue, 2, false) && Read(queue, 3, true) &&
         lease.expired() && Read(queue, 5, false) && Read(queue, 6, true) &&
         !queue.Pop(extra);
}

bool TestLateJoin() {
  VideoQueue first, second;
  NalPacket extra;
  first.Push(Picture(true, {1, 2}));
  if (!Read(first, 1, false))
    return false;
  auto predicted = Picture(false, {3});
  first.Push(predicted);
  second.Push(std::move(predicted));
  if (second.Pop(extra) || !Read(first, 2, true) || !Read(first, 3, true))
    return false;
  auto key = Picture(true, {4, 5});
  std::weak_ptr<void> lease = key.front().owner;
  first.Push(key);
  second.Push(std::move(key));
  if (!Read(second, 4, false) || !Read(first, 4, false))
    return false;
  first.Clear();
  first.Push(Picture(false, {6}));
  return !first.Pop(extra) && !lease.expired() && Read(second, 5, true) &&
         lease.expired();
}

bool TestQueueOverrun() {
  VideoQueue queue;
  queue.Push(Picture(true, {1}));
  queue.Push(Picture(false, {2, 3}));
  if (!queue.Push(Picture(false, {4})) || queue.Push(Picture(false, {5})))
    return false;
  if (!Read(queue, 1, true) || !Read(queue, 2, false) || !Read(queue, 3, true))
    return false;
  // Draining the queue cannot restore the reference lost at picture 4.
  NalPacket packet;
  if (queue.Push(Picture(false, {6})) || queue.Pop(packet))
    return false;
  queue.Push(Picture(true, {7, 8}));
  queue.Push(Picture(false, {9}));
  if (!Read(queue, 7, false))
    return false;
  queue.Clear();
  queue.Push(Picture(true, {10}));
  return Read(queue, 10, true) && !queue.Pop(packet);
}

bool ExpectSpans(const std::vector<std::uint8_t> &payload,
                 const std::vector<onekvm::rtsp::NalSpan> &expected) {
  const auto actual = onekvm::rtsp::SplitAnnexB(payload);
  if (actual.size() != expected.size())
    return false;
  for (std::size_t index = 0; index < actual.size(); ++index) {
    if (actual[index].offset != expected[index].offset ||
        actual[index].size != expected[index].size) {
      return false;
    }
  }
  return true;
}

} // namespace

int main() {
  if (!TestTrackSelection()) {
    std::cerr << "invalid RTSP track selection from video metadata\n";
    return 1;
  }
  if (!TestInFlightKeyframe() || !TestQueueOverrun() || !TestLateJoin()) {
    std::cerr << "failed to preserve complete access units under backpressure\n";
    return 1;
  }
  if (!ExpectSpans({0, 0, 0, 1, 0x67, 1, 0, 0, 1, 0x68, 2}, {{4, 2}, {9, 2}})) {
    std::cerr << "failed to split four- and three-byte Annex-B prefixes\n";
    return 1;
  }
  if (!ExpectSpans({0x65, 1, 2}, {{0, 3}})) {
    std::cerr << "failed to preserve a discrete NAL unit\n";
    return 1;
  }
  if (!ExpectSpans({0, 0, 1, 0x65, 1, 0, 0}, {{3, 2}})) {
    std::cerr << "failed to trim Annex-B trailing zeros\n";
    return 1;
  }
  return 0;
}
