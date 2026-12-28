#pragma once
#include <string>
#include "mvr_xchange_network_interfaces.h"

struct MvrXchangeSettings {
  std::string stationName;
  std::string groupName = "Default";
  std::string stationUuid;
  int port = 0;
  std::string selectedInterfaceId;
  // Runtime snapshot only. Never persisted with the address preference.
  MvrXchangeNetworkInterface activeInterface;
  MvrXchangeNetworkInterface Interface() const {
    return activeInterface.isUp ? activeInterface : SelectMvrXchangeNetworkInterface(selectedInterfaceId);
  }
};

MvrXchangeSettings LoadMvrXchangeSettings();
void SaveMvrXchangeSettings(const MvrXchangeSettings &settings);
std::string GenerateMvrXchangeUuid();
