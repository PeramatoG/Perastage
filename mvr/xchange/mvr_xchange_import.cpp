#include "mvr_xchange_import.h"

#include "archive_zip_transfer.h"
#include "mvr_xchange_packet.h"

#include <fstream>

namespace mvr::xchange {

bool StageReceivedMvr(const std::filesystem::path &workspace,
                      const std::filesystem::path &fileName,
                      std::span<const std::uint8_t> bytes) {
  if (workspace.empty() || !fileName.has_filename() || fileName.has_parent_path() ||
      fileName.has_root_path() || fileName == "." || fileName == ".." ||
      bytes.empty() || bytes.size() > kMaxMvrPayloadBytes)
    return false;

  namespace zip = perastage::archive::zip;
  zip::DiskHeadroom disk(workspace);
  if (!disk.Reserve(bytes.size())) return false;

  std::ofstream out(workspace / fileName, std::ios::binary);
  out.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  return zip::FinishOutput(out);
}

} // namespace mvr::xchange
