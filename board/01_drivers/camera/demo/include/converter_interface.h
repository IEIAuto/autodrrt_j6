/*
 *   Copyright (C) Horizon Robotics 2021 All rights reserved.
 */
#pragma once
#include <cstdint>
#include <string>

namespace hobot {
namespace apa_converter {
class ConverterInterface {
public:
  ConverterInterface() = default;
  virtual int32_t Init(const std::string &config_name) = 0;
  virtual int32_t Convert() = 0;
  virtual int32_t CheckParams() = 0;
  virtual int32_t PrepareForOutput(std::string output) = 0;
  virtual std::string GetDescription() = 0;

  std::string output_ = "outputs";
};
} // namespace apa_converter
} // namespace hobot
