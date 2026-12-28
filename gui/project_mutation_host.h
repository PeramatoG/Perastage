#pragma once

#include "command/command_execution.h"
#include <functional>

class ConfigManager;

class GuiProjectMutationHost final
    : public perastage::command::ProjectMutationHost {
public:
  explicit GuiProjectMutationHost(ConfigManager &config, std::function<void()> afterSnapshot = {});

  std::optional<perastage::command::Diagnostic> CheckTransform(
      std::span<const scene_grouping::SceneTransformTarget> targets) const override;

  std::function<bool()> authorization;
  void PrepareSceneMutation() override;

  perastage::command::MutationPublication
  CommitMutation(const MvrScene &sceneBefore,
                 const scene_grouping::ObjectSelection &selectionBefore,
                 const std::string &undoLabel) override;

private:
  ConfigManager &config_;
  std::function<void()> afterSnapshot_;
  std::vector<scene_grouping::SceneTransformTarget> selectionOrderBefore_;
};
