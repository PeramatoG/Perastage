#pragma once
#include "truss.h"

namespace rigging {
enum class PipeError {
  None,
  InvalidDimensions,
  InvalidPose,
  NotNative,
  ResourceFailure
};
struct PipeResult {
  Truss instance;
  PipeError error = PipeError::None;
  explicit operator bool() const { return error == PipeError::None; }
};
std::string PipeKey(const PipeParameters &dimensions);
PipeResult PreparePipe(PipeParameters dimensions, Matrix pose, std::string name,
                       std::string layer, std::string position);
PipeResult ResizePipe(const Truss &source, PipeParameters dimensions);
} // namespace rigging
