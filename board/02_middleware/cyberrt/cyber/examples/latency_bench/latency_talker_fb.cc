/******************************************************************************
 * Latency benchmark: talker (flatbuffers path).
 * Stand-alone binary that publishes a FlatBufferMessage every
 * LATENCY_INTERVAL_MS milliseconds on /latency_bench/fb. Pairs with
 * latency_listener_fb.
 *
 *   LATENCY_PAYLOAD_BYTES  default 64   payload string length
 *   LATENCY_INTERVAL_MS    default 1    send period in ms
 *****************************************************************************/

#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "cyber/cyber.h"
#include "cyber/examples/proto/examples_generated.h"
#include "cyber/message/flatbuffers_message.h"
#include "cyber/time/rate.h"
#include "cyber/time/time.h"

namespace {

uint64_t GetEnvUint64(const char* name, uint64_t default_value) {
  const char* v = std::getenv(name);
  if (v == nullptr || *v == '\0') {
    return default_value;
  }
  return std::stoull(v);
}

}  // namespace

int main(int argc, char* argv[]) {
  apollo::cyber::Init(argv[0]);

  const uint64_t kPayloadBytes =
      GetEnvUint64("LATENCY_PAYLOAD_BYTES", 64);
  const uint64_t kIntervalMs =
      GetEnvUint64("LATENCY_INTERVAL_MS", 1);

  auto node = apollo::cyber::CreateNode("talker_fb_latency");
  auto writer = node->CreateWriter<
      apollo::cyber::message::FlatBufferMessage>("/latency_bench/fb");

  std::string payload(kPayloadBytes, 'X');

  apollo::cyber::Rate rate(kIntervalMs == 0 ? 1000.0
                                            : 1000.0 / kIntervalMs);
  uint64_t seq = 0;

  AINFO << "talker_fb_latency start: payload_bytes=" << kPayloadBytes
        << " interval_ms=" << kIntervalMs;

  while (apollo::cyber::OK()) {
    const uint64_t now = apollo::cyber::Time::Now().ToNanosecond();

    flatbuffers::FlatBufferBuilder fbb;
    const auto chatter =
        apollo::cyber::examples::proto::CreateChatterDirect(
            fbb, /*timestamp=*/now, /*lidar_timestamp=*/now,
            /*seq=*/seq, /*content=*/payload.c_str());
    fbb.Finish(chatter);

    auto fbm = std::make_shared<apollo::cyber::message::FlatBufferMessage>(
        "apollo.cyber.examples.proto.Chatter", fbb.GetBufferPointer(),
        fbb.GetSize());
    fbm->set_timestamp(now);

    writer->Write(fbm);
    ++seq;
    rate.Sleep();
  }
  return 0;
}
