/******************************************************************************
 * Copyright 2024 The Apollo Authors. All Rights Reserved.
 *****************************************************************************/

#ifndef CYBER_EXAMPLES_MY_FIRST_COMPONENT_MY_FIRST_COMPONENT_H_
#define CYBER_EXAMPLES_MY_FIRST_COMPONENT_MY_FIRST_COMPONENT_H_

#include <memory>

#include "cyber/class_loader/class_loader.h"
#include "cyber/component/component.h"
#include "cyber/component/timer_component.h"
#include "cyber/examples/proto/examples.pb.h"

using apollo::cyber::ComponentBase;
using apollo::cyber::TimerComponent;
using apollo::cyber::Writer;
using apollo::cyber::examples::proto::Driver;

class MyFirstComponent : public TimerComponent {
 public:
  bool Init() override;
  bool Proc() override;

 private:
  std::shared_ptr<Writer<Driver>> driver_writer_ = nullptr;
  uint64_t counter_ = 0;
};
CYBER_REGISTER_COMPONENT(MyFirstComponent)

#endif  // CYBER_EXAMPLES_MY_FIRST_COMPONENT_MY_FIRST_COMPONENT_H_
