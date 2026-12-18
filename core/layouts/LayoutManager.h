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

#include "LayoutCollection.h"
#include "LayoutElementRef.h"
#include "alignment_geometry.h"
#include <functional>

class ConfigManager;

namespace layouts {

class LayoutManager {
public:
  static LayoutManager &Get();

  const LayoutCollection &GetLayouts() const;

  bool AlignElements(const std::string &name, const std::vector<LayoutElementRef> &refs,
      alignment::Reference reference, alignment::Operation operation,
      bool origins = false, std::string *error = nullptr);
  bool TranslateElements(const std::string &name, const std::vector<LayoutElementRef> &refs,
      double dx, double dy, std::string *error = nullptr);
  std::vector<LayoutElementRef> DuplicateViewsAndLegends(
      const std::string &name, const std::vector<LayoutElementRef> &refs);
  bool DeleteElements(const std::string &name, const std::vector<LayoutElementRef> &refs,
      std::string *error = nullptr);
  bool SetElementFrame(const std::string &page, LayoutElementRef element,
                       ViewportFramePoints frame);
  bool SetElementAppearance(const std::string &page, LayoutElementRef element,
                            LayoutElementAppearance appearance);
  std::optional<int> AddScaleAnnotation(const std::string &page, LayoutScaleAnnotation annotation);
  bool UpdateScaleAnnotation(const std::string &page, const LayoutScaleAnnotation &annotation);
  bool SetElementStackPosition(const std::string &page, LayoutElementRef element,
                               std::size_t position);
  std::size_t Revision() const { return revision; }

  bool CommitLabelPresentation(const std::string &page, const Layout2DViewDefinition &view,
      const FixtureLabelProfiles &profiles);
  bool AddLayout(const LayoutDefinition &layout);
  bool RenameLayout(const std::string &currentName,
                    const std::string &newName);
  bool RemoveLayout(const std::string &name);
  bool SetLayoutGridStep(const std::string &name, double mm);
  bool SetLayoutPageSize(const std::string &name, print::PageSize size);
  bool SetLayoutOrientation(const std::string &name, bool landscape);
  bool UpdateLayout2DView(const std::string &name,
                          const Layout2DViewDefinition &view, bool recordHistory = true);
  bool RemoveLayout2DView(const std::string &name, int viewId);
  bool MoveLayout2DView(const std::string &name, int viewId, bool toFront);
  bool UpdateLayoutLegend(const std::string &name,
                          const LayoutLegendDefinition &legend);
  bool RemoveLayoutLegend(const std::string &name, int legendId);
  bool MoveLayoutLegend(const std::string &name, int legendId, bool toFront);
  bool UpdateLayoutEventTable(const std::string &name,
                              const LayoutEventTableDefinition &table);
  bool RemoveLayoutEventTable(const std::string &name, int tableId);
  bool MoveLayoutEventTable(const std::string &name, int tableId, bool toFront);
  bool UpdateLayoutText(const std::string &name,
                        const LayoutTextDefinition &text);
  bool RemoveLayoutText(const std::string &name, int textId);
  bool MoveLayoutText(const std::string &name, int textId, bool toFront);
  bool UpdateLayoutImage(const std::string &name,
                         const LayoutImageDefinition &image);
  bool RemoveLayoutImage(const std::string &name, int imageId);
  bool MoveLayoutImage(const std::string &name, int imageId, bool toFront);
  bool ExportLayoutTemplate(const std::string &name,
                            const std::string &filePath,
                            std::string *error) const;
  bool ImportLayoutTemplate(const std::string &filePath,
                            const std::string &preferredName,
                            std::string *createdLayoutName,
                            std::string *error);

  bool LoadFromConfig(ConfigManager &cfg);
  void RestoreFromHistory(const std::optional<std::string> &metadata);
  void SaveToConfig(ConfigManager &cfg) const;
  void PrepareImageResourcesForSave();
  void ResetToDefault(ConfigManager &cfg);
  bool LoadDefaultsForNewProject(ConfigManager &cfg);

private:
  bool EditElements(const std::string &name,
      const std::function<LayoutDefinition(const LayoutDefinition &)> &edit,
      const std::string &description, std::string *error, bool presentationOnly = false);
  bool ApplyMutation(const std::string &description,
                     const std::function<bool(LayoutCollection &)> &mutation,
                     bool recordHistory = true, bool presentationOnly = false);
  LayoutManager();
  std::string MakeUniqueLayoutName(const std::string &baseName) const;

  LayoutCollection layouts;
  std::size_t revision = 0;
};

} // namespace layouts
