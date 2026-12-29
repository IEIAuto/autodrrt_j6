/******************************************************************************
 * Latency benchmark: talker component (protobuf path).
 *****************************************************************************/

#include "cyber/examples/latency_bench/latency_bench.h"

#include <cstdlib>
#include <memory>
#include <string>

#include "cyber/examples/proto/examples.pb.h"
#include "cyber/init.h"
#include "cyber/time/time.h"

namespace apollo {
namespace cyber {
namespace examples {

namespace {

uint64_t GetEnvUint64(const char* name, uint64_t default_value) {
  const char* v = std::getenv(name);
  if (v == nullptr || *v == '\0') {
    return default_value;
  }
  return std::stoull(v);
}

}  // namespace

struct LatencyBenchComponent::Impl {
  std::shared_ptr<
      apollo::cyber::Writer<apollo::cyber::examples::proto::Driver>>
      driver_writer;
  uint64_t seq = 0;
  uint64_t start_ns = 0;
};

LatencyBenchComponent::LatencyBenchComponent()
    : impl_(std::make_unique<Impl>()) {}

LatencyBenchComponent::~LatencyBenchComponent() = default;

bool LatencyBenchComponent::Init() {
  impl_->driver_writer =
      node_->CreateWriter<apollo::cyber::examples::proto::Driver>(
          "/latency_bench/proto");
  impl_->start_ns = apollo::cyber::Time::Now().ToNanosecond();
  AINFO << "LatencyBenchComponent init: writing to /latency_bench/proto"
        << " payload_bytes=" << GetEnvUint64("LATENCY_PAYLOAD_BYTES", 64)
        << " interval_ms=" << GetEnvUint64("LATENCY_INTERVAL_MS", 1);
  return true;
}

bool LatencyBenchComponent::Proc() {
  static const uint64_t kPayloadBytes =
      GetEnvUint64("LATENCY_PAYLOAD_BYTES", 64);

  auto msg = std::make_shared<apollo::cyber::examples::proto::Driver>();
  msg->set_msg_id(impl_->seq);
  msg->set_timestamp(apollo::cyber::Time::Now().ToNanosecond());
  msg->set_content(std::string(kPayloadBytes, 'X'));

  impl_->driver_writer->Write(msg);
  ++impl_->seq;
  return true;
}

}  // namespace examples
}  // namespace cyber
}  // namespace apollo
