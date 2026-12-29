/*
 *   Copyright (C) Horizon Robotics 2021 All rights reserved.
 */
#pragma once

#include "converter_interface.h"
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace hobot {
namespace apa_converter {

using spConverter = std::shared_ptr<ConverterInterface>;
using Creator = std::function<spConverter()>;

class ConverterFactory {
public:
  ConverterFactory();
  spConverter CreateConverter(const std::string &type);
  int32_t RegisterCreator(const std::string &type, Creator creator);
  std::vector<std::string> GetCreatorNames() const;

private:
  std::map<std::string, Creator> creator_map_;
};
} // namespace apa_converter
} // namespace hobot