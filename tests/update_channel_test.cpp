#include "update/app_update_service.h"
#include "update/update_channel.h"
#include <cassert>

int main() {
  using namespace gui::update;
  const auto packaged = PackageChannel(false, L"LuismaPeramato.Perastage_vrw2ms6ps8f0j");
  const auto direct = PackageChannel(true, {});
  assert(packaged == Channel::Store && direct == Channel::Direct);
  assert(PackageChannel(false, L"other") == Channel::Unknown);
  assert(PackageChannel(false, {}) == Channel::Unknown);
  int launches = 0;
  auto launch = [&](std::string_view uri) {
    assert(uri == StoreUri);
    return ++launches == 1;
  };
  int requests = 0;
  auto request = [&] { ++requests; };
  assert(RouteCheck(packaged, false, launch, request) == Route::Skip);
  assert(RouteCheck(Channel::Unknown, false, launch, request) == Route::Skip);
  assert(RouteCheck(Channel::Unknown, true, launch, request) == Route::Unavailable);
  assert(launches == 0);
  assert(RouteCheck(packaged, true, launch, request) == Route::Opened);
  assert(RouteCheck(packaged, true, launch, request) == Route::OfferListing);
  assert(requests == 0 && launches == 2);
  assert(RouteCheck(direct, true, launch, request) == Route::Started);
  assert(RouteCheck(direct, false, launch, request) == Route::Started);
  assert(requests == 2 && launches == 2);

  const AppUpdateService service;
  const auto status = [&](const char *json) {
    return service.EvaluateRelease("1.7.87", json).status;
  };
  assert(status(R"({"tag_name":"v1.7.99"})") == CheckStatus::UpToDate);
  assert(status(R"({"tag_name":"v1.8.0"})") == CheckStatus::UpdateAvailable);
  assert(status(R"({"tag_name":"v1.8.0","draft":true})") == CheckStatus::CheckFailed);
  assert(status(R"({"tag_name":"v1.8.0","prerelease":true})") == CheckStatus::CheckFailed);
}
