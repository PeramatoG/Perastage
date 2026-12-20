#pragma once

#include <string_view>

namespace gui::update {
enum class Channel { Direct, Store, Unknown };

inline constexpr char StoreUri[] = "ms-windows-store://pdp/?ProductId=9NM4CFTK4H6Z";
inline constexpr char StoreWeb[] = "https://apps.microsoft.com/detail/9NM4CFTK4H6Z";

Channel ProcessChannel();

// Only an explicit no-package result permits Windows direct downloads.
inline Channel PackageChannel(bool unpackaged, std::wstring_view family) {
  if (unpackaged) return Channel::Direct;
  if (family == L"LuismaPeramato.Perastage_vrw2ms6ps8f0j") return Channel::Store;
  return Channel::Unknown;
}

enum class Route { Skip, Started, Opened, OfferListing, Unavailable };

template<class Launch, class DirectCheck>
Route RouteCheck(Channel channel, bool manual, Launch launch, DirectCheck direct) {
  if (channel == Channel::Direct) {
    direct();
    return Route::Started;
  }
  if (!manual) return Route::Skip;
  if (channel != Channel::Store) return Route::Unavailable;
  return launch(StoreUri) ? Route::Opened : Route::OfferListing;
}
} // namespace gui::update
