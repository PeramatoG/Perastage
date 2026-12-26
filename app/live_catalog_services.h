#pragma once
#include "gdtf/live_catalog.h"

namespace perastage::command::profiles { struct Package; }
class ConfigManager;
perastage::catalog::Input PrepareLiveCatalog(ConfigManager &, const perastage::catalog::Request &,
    std::shared_ptr<perastage::command::profiles::Package> &);
