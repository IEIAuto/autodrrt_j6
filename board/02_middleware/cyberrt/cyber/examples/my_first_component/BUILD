load("@rules_cc//cc:defs.bzl", "cc_binary", "cc_library")

package(default_visibility = ["//visibility:public"])

cc_binary(
    name = "libmy_first_component.so",
    linkshared = True,
    linkstatic = False,
    deps = [":my_first_component_lib"],
)

cc_library(
    name = "my_first_component_lib",
    srcs = ["my_first_component.cc"],
    hdrs = ["my_first_component.h"],
    visibility = ["//visibility:private"],
    deps = [
        "//cyber",
        "//cyber/examples/proto:examples_cc_proto",
    ],
)

filegroup(
    name = "conf",
    srcs = [
        ":my_first_component.dag",
        ":my_first_component.launch",
    ],
)
