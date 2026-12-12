// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "LinearDimension.h"

namespace dimensions {

enum class Stage { FirstPoint, SecondPoint, Offset };

class Gesture {
public:
  Stage CurrentStage() const { return stage_; }
  const LinearDimension &Draft() const { return draft_; }
  void Cancel() { stage_ = Stage::FirstPoint; }

  void Begin(Kind kind, Plane plane, const World &point) {
    draft_ = {};
    draft_.kind = kind;
    draft_.plane = plane;
    draft_.first = draft_.second = point;
    stage_ = Stage::SecondPoint;
  }

  bool SetSecondPoint(const World &point) {
    if (stage_ != Stage::SecondPoint) return false;
    draft_.second = point;
    if (!Measure(draft_)) return false;
    stage_ = Stage::Offset;
    return true;
  }

  void PreviewAt(const World &point) {
    if (stage_ == Stage::SecondPoint) {
      draft_.second = point;
    } else if (stage_ == Stage::Offset) {
      if (const auto measure = Measure(draft_)) {
        const auto p = Project(point, draft_.plane);
        const auto &a = measure->first, &b = measure->second, &n = measure->normal;
        draft_.offset = (p[0] - (a[0] + b[0]) / 2) * n[0] +
                        (p[1] - (a[1] + b[1]) / 2) * n[1];
      }
    }
  }

  std::optional<LinearDimension> Confirm() {
    if (stage_ != Stage::Offset || !Valid(draft_)) return {};
    Cancel();
    return draft_;
  }

private:
  LinearDimension draft_;
  Stage stage_ = Stage::FirstPoint;
};

} // namespace dimensions
