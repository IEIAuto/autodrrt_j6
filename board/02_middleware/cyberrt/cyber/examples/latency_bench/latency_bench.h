/******************************************************************************
 * Latency benchmark: talker component (protobuf path).
 * Publishes Driver messages to /latency_bench/proto with sequence + send ts.
 *
 * Implementation note: keep generated .pb.h includes confined to the .cc.
 * protoc 5.x emits `#include "google/protobuf/port_undef.inc"` INSIDE the
 * header guard of each generated header. The .pb.h therefore can only be
 * safely included once per translation unit, which means it must not live
 * in a public header. We use pImpl to keep the proto types out of the ABI.
 *
 * Class registration: the class must live in the namespace passed to
 * CYBER_REGISTER_COMPONENT (the macro stringises the parameter). Here we
 * register the fully-qualified name to avoid conflicts with other
 * example components loaded in the same process.
 *****************************************************************************/

#ifndef CYBER_EXAMPLES_LATENCY_BENCH_LATENCY_BENCH_H_
#define CYBER_EXAMPLES_LATENCY_BENCH_LATENCY_BENCH_H_

#include <cstdint>
#include <memory>

#include "cyber/class_loader/class_loader.h"
#include "cyber/component/component.h"
#include "cyber/component/timer_component.h"

namespace apollo {
namespace cyber {
namespace examples {

class LatencyBenchComponent : public TimerComponent {
 public:
  LatencyBenchComponent();
  ~LatencyBenchComponent() override;
  bool Init() override;
  bool Proc() override;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace examples
}  // namespace cyber
}  // namespace apollo

CYBER_REGISTER_COMPONENT(apollo::cyber::examples::LatencyBenchComponent)

#endif  // CYBER_EXAMPLES_LATENCY_BENCH_LATENCY_BENCH_H_
