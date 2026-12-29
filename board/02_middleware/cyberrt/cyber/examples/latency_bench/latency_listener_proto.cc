/******************************************************************************
 * Latency benchmark: listener (protobuf path).
 * Receives Driver messages on /latency_bench/proto, computes
 * (now - msg.timestamp) and periodically writes a CSV stats line.
 *****************************************************************************/

#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "cyber/cyber.h"
#include "cyber/examples/proto/examples.pb.h"
#include "cyber/time/time.h"

namespace {

uint64_t GetEnvUint64(const char* name, uint64_t default_value) {
  const char* v = std::getenv(name);
  if (v == nullptr || *v == '\0') {
    return default_value;
  }
  return std::stoull(v);
}

const char* GetEnvStr(const char* name, const char* default_value) {
  const char* v = std::getenv(name);
  if (v == nullptr || *v == '\0') {
    return default_value;
  }
  return v;
}

struct Stats {
  uint64_t count = 0;
  uint64_t sum_ns = 0;
  uint64_t min_ns = UINT64_MAX;
  uint64_t max_ns = 0;
  std::vector<uint64_t> samples;  // for percentile
};

void ResetStats(Stats* s) {
  s->count = 0;
  s->sum_ns = 0;
  s->min_ns = UINT64_MAX;
  s->max_ns = 0;
  s->samples.clear();
}

void OnMessage(const std::shared_ptr<apollo::cyber::examples::proto::Driver>& msg,
               Stats* stats,
               uint64_t interval_messages) {
  if (msg == nullptr) {
    return;
  }
  const uint64_t send_ns = msg->timestamp();
  const uint64_t now_ns = apollo::cyber::Time::Now().ToNanosecond();
  if (send_ns == 0 || now_ns < send_ns) {
    return;
  }
  const uint64_t latency_ns = now_ns - send_ns;

  stats->count += 1;
  stats->sum_ns += latency_ns;
  if (latency_ns < stats->min_ns) stats->min_ns = latency_ns;
  if (latency_ns > stats->max_ns) stats->max_ns = latency_ns;
  stats->samples.push_back(latency_ns);

  if (stats->count % interval_messages == 0) {
    std::ostringstream out;
    out << "PROTO,count=" << stats->count
        << ",avg_us=" << std::fixed << std::setprecision(2)
        << (static_cast<double>(stats->sum_ns) / stats->count / 1000.0)
        << ",min_us=" << (stats->min_ns / 1000.0)
        << ",max_us=" << (stats->max_ns / 1000.0);
    AINFO << out.str();
    ResetStats(stats);
  }
}

}  // namespace

int main(int argc, char* argv[]) {
  apollo::cyber::Init(argv[0]);

  const uint64_t report_every =
      GetEnvUint64("LATENCY_REPORT_EVERY", 1000);
  const char* csv_path = GetEnvStr("LATENCY_CSV", "");

  auto node = apollo::cyber::CreateNode("latency_listener_proto");
  Stats stats;

  std::shared_ptr<std::ofstream> csv_file;
  if (std::string(csv_path).size() > 0) {
    csv_file = std::make_shared<std::ofstream>(csv_path, std::ios::out);
    if (csv_file->is_open()) {
      *csv_file << "transport,seq,latency_ns,recv_ns\n";
      AINFO << "writing per-message CSV to " << csv_path;
    } else {
      csv_file.reset();
    }
  }

  uint64_t last_seq_seen = 0;
  uint64_t last_seq_log = 0;
  auto reader = node->CreateReader<apollo::cyber::examples::proto::Driver>(
      "/latency_bench/proto",
      [&stats, &last_seq_seen, &last_seq_log, csv_file, report_every](
          const std::shared_ptr<apollo::cyber::examples::proto::Driver>& msg) {
        if (csv_file && csv_file->is_open() && msg != nullptr) {
          const uint64_t send_ns = msg->timestamp();
          const uint64_t now_ns = apollo::cyber::Time::Now().ToNanosecond();
          if (send_ns != 0 && now_ns >= send_ns) {
            *csv_file << "proto," << msg->msg_id() << ","
                      << (now_ns - send_ns) << "," << now_ns << "\n";
          }
        }
        if (msg != nullptr) {
          last_seq_seen = msg->msg_id();
          if (last_seq_seen - last_seq_log >= report_every) {
            AINFO << "listener_proto received up to seq=" << last_seq_seen;
            last_seq_log = last_seq_seen;
          }
        }
        OnMessage(msg, &stats, report_every);
      });

  apollo::cyber::WaitForShutdown();
  if (csv_file && csv_file->is_open()) {
    csv_file->close();
  }
  return 0;
}
