#pragma once
#include "gdtf/live_catalog.h"

class ConfigManager;
perastage::catalog::Input PrepareLiveCatalog(ConfigManager &, const perastage::catalog::Request &);
