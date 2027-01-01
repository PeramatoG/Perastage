#include "gdtf_source_fingerprint.h"
#include "gdtf/editor/source_fingerprint.h"

std::string gui::BuildGdtfSourceFingerprint(const std::filesystem::path &path) {
  return gdtf::BuildGdtfSourceFingerprint(path);
}
