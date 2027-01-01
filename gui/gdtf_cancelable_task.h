/*
 * This file is part of Perastage.
 * Copyright (C) 2026 Luisma Peramato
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
#include <atomic>
#include <future>
#include <wx/progdlg.h>
#include <wx/msgdlg.h>

namespace gui {
// The caller owns the inputs until the worker finishes. Only the modal
// progress loop touches wx controls, including when a transfer is stopping.
template<class Work>
bool RunGdtfTask(wxWindow *parent, const wxString &message, Work work,
                 const wxString &title = _("GDTF Share")) {
  std::atomic<bool> stop{false};
  wxProgressDialog progress(title, message, 100, parent,
                            wxPD_APP_MODAL | wxPD_CAN_ABORT | wxPD_SMOOTH);
  try {
    auto task = std::async(std::launch::async, [&] {
      work([&stop] { return stop.load(); });
    });
    while (task.wait_for(std::chrono::milliseconds(25)) != std::future_status::ready) {
      if (!progress.Pulse(stop ? _("Canceling...") : message))
        stop = true;
    }
    task.get();
    return !stop;
  } catch (const std::exception &error) {
    wxMessageBox(wxString::FromUTF8(error.what()), title,
                 wxOK | wxICON_ERROR, &progress);
    return false;
  }
}
} // namespace gui
