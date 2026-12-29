load("@rules_cc//cc:defs.bzl", "cc_binary", "cc_library")

package(default_visibility = ["//visibility:public"])

# ----- Loadable component (TimerComponent) for the proto path. -----
cc_binary(
    name = "libproto_talker_component.so",
    linkshared = True,
    linkstatic = False,
    deps = [":proto_talker_lib"],
)

cc_library(
    name = "proto_talker_lib",
    srcs = ["latency_bench.cc"],
    hdrs = ["latency_bench.h"],
    visibility = ["//visibility:private"],
    deps = [
        "//cyber",
        "//cyber/examples/proto:examples_cc_proto",
    ],
)

# ----- Standalone talker for the flatbuffers path. -----
cc_binary(
    name = "talker_fb_latency",
    srcs = ["latency_talker_fb.cc"],
    deps = [
        "//cyber",
        "//cyber/examples/proto:examples_fbs",
        "//cyber/message:flatbuffers_message",
    ],
)

# ----- Listener binaries. -----
cc_binary(
    name = "listener_proto",
    srcs = ["latency_listener_proto.cc"],
    deps = [
        "//cyber",
        "//cyber/examples/proto:examples_cc_proto",
    ],
)

cc_binary(
    name = "listener_fb",
    srcs = ["latency_listener_fb.cc"],
    deps = [
        "//cyber",
        "//cyber/examples/proto:examples_fbs",
        "//cyber/message:flatbuffers_message",
    ],
)

# ----- Dag / launch for the proto TimerComponent. -----
filegroup(
    name = "conf",
    srcs = [
        "latency_bench_proto.dag",
        "latency_bench_proto.launch",
    ],
)
