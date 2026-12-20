#include "update_channel.h"

#ifdef _WIN32
#include <windows.h>
#include <appmodel.h>
#include <vector>
#endif

namespace gui::update {
Channel ProcessChannel() {
#ifdef _WIN32
  UINT32 size = 0;
  const LONG status = GetCurrentPackageFamilyName(&size, nullptr);
  if (status == APPMODEL_ERROR_NO_PACKAGE) return PackageChannel(true, {});
  if (status != ERROR_INSUFFICIENT_BUFFER || !size) return Channel::Unknown;
  std::vector<wchar_t> family(size);
  if (GetCurrentPackageFamilyName(&size, family.data()) != ERROR_SUCCESS)
    return Channel::Unknown;
  return PackageChannel(false, family.data());
#else
  return Channel::Direct;
#endif
}
} // namespace gui::update
