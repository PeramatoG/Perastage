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
#include <GL/glew.h>
#include <memory>
#include <vector>

namespace glcapture {
// A single transfer owned by the offscreen context. No window callbacks.
class PreviewReadback {
public:
  void Release() {
    if (fence_) glDeleteSync(fence_);
    if (buffer_) glDeleteBuffers(1, &buffer_);
    fence_ = nullptr;
    buffer_ = 0;
    ticket_.reset();
    pixels_.clear();
  }

  bool Begin(int width, int height, std::vector<unsigned char> &pixels,
             std::shared_ptr<const int> &ticket) {
    if (!(GLEW_VERSION_2_1 || GLEW_ARB_pixel_buffer_object) ||
        !(GLEW_VERSION_3_2 || GLEW_ARB_sync)) return false;
    PackBinding guard;
    glGenBuffers(1, &buffer_);
    if (!buffer_) return false;
    glBindBuffer(GL_PIXEL_PACK_BUFFER, buffer_);
    glBufferData(GL_PIXEL_PACK_BUFFER, pixels.size(), nullptr, GL_STREAM_READ);
    if (glGetError() == GL_NO_ERROR) {
      glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
      if (glGetError() == GL_NO_ERROR)
        fence_ = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    }
    if (!fence_) {
      Release();
      return false;
    }
    glFlush();
    ticket = ticket_ = std::make_shared<const int>(0);
    pixels_ = std::move(pixels);
    return true;
  }

  bool Matches(const std::shared_ptr<const int> &ticket) const {
    return ticket && ticket == ticket_;
  }

  bool Poll(std::vector<unsigned char> &pixels, bool &pending) {
    const auto status = glClientWaitSync(fence_, 0, 0);
    pending = status == GL_TIMEOUT_EXPIRED;
    if (pending) return true;
    bool ok = false;
    if (status != GL_WAIT_FAILED) {
      PackBinding guard;
      glBindBuffer(GL_PIXEL_PACK_BUFFER, buffer_);
      glGetBufferSubData(GL_PIXEL_PACK_BUFFER, 0, pixels_.size(), pixels_.data());
      ok = glGetError() == GL_NO_ERROR;
      if (ok) pixels = std::move(pixels_);
    }
    Release();
    return ok;
  }

private:
  struct PackBinding {
    GLint previous = 0;
    PackBinding() { glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &previous); }
    ~PackBinding() { glBindBuffer(GL_PIXEL_PACK_BUFFER, previous); }
  };
  GLuint buffer_ = 0;
  GLsync fence_ = nullptr;
  std::shared_ptr<const int> ticket_;
  std::vector<unsigned char> pixels_;
};
} // namespace glcapture
