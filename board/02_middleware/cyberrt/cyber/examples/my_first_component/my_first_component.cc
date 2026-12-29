/******************************************************************************
 * Copyright 2024 The Apollo Authors. All Rights Reserved.
 *****************************************************************************/

#include "cyber/examples/my_first_component/my_first_component.h"

#include <chrono>

bool MyFirstComponent::Init() {
  AINFO << "MyFirstComponent init: writing to /my_first_component/out";
  driver_writer_ = node_->CreateWriter<Driver>("/my_first_component/out");
  return true;
}

bool MyFirstComponent::Proc() {
  auto out_msg = std::make_shared<Driver>();
  out_msg->set_msg_id(counter_++);
  out_msg->set_content("hello from my_first_component");
  driver_writer_->Write(out_msg);
  AINFO << "MyFirstComponent: wrote msg " << out_msg->msg_id()
        << " content=" << out_msg->content();
  return true;
}
