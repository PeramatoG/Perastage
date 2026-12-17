/*
 * This file is part of Perastage.
 * Copyright (C) 2025 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Perastage is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Perastage. If not, see <https://www.gnu.org/licenses/>.
 */
#pragma once
#include <chrono>
#include <optional>

namespace gui::layoutpreview {
class Schedule {
public:
  using Clock = std::chrono::steady_clock;
  static constexpr int DelayMs = 180;

  void Wheel(Clock::time_point now) {
    deadline_ = now + std::chrono::milliseconds(DelayMs);
  }
  int WaitMs(Clock::time_point now, bool gesture) const {
    if (gesture) return DelayMs;
    if (!deadline_ || now >= *deadline_) return 0;
    return static_cast<int>(
        std::chrono::ceil<std::chrono::milliseconds>(*deadline_ - now).count());
  }
  bool Pending() const { return deadline_.has_value(); }
  void Reset() { deadline_.reset(); }

private:
  std::optional<Clock::time_point> deadline_;
};
} // namespace gui::layoutpreview
