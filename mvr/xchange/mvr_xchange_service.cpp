#include "mvr_xchange_service.h"
#include "../mvrexporter.h"
#include "../mvr_export_transport.h"
#include "../../core/uuidutils.h"
#include "../../core/logger.h"
#include "mvr_xchange_publication_policy.h"
#include "mvr_xchange_dns_names.h"
#include <system_error>
#include <algorithm>
#include <chrono>
#include <cctype>
#include <iomanip>
#include <iterator>
#include <sstream>
#include <set>

namespace {
// Formats the current UTC time for commit metadata.
std::string CurrentUtcTimestamp() {
  auto now = std::chrono::system_clock::now();
  std::time_t time = std::chrono::system_clock::to_time_t(now);
  std::tm tm{};
#ifdef _WIN32
  gmtime_s(&tm, &time);
#else
  gmtime_r(&time, &tm);
#endif
  std::ostringstream out;
  out << std::put_time(&tm, "%Y-%m-%dT%H:%M:%SZ");
  return out.str();
}

// Checks that an exported MVR archive has the required scene description entry.
bool ContainsGeneralSceneDescription(const std::vector<uint8_t> &bytes) {
  static constexpr char kEntryName[] = "GeneralSceneDescription.xml";
  return std::search(bytes.begin(), bytes.end(), std::begin(kEntryName), std::end(kEntryName) - 1) != bytes.end();
}

// Converts a display name into a filesystem-friendly MVR base name.
std::string SanitizeMvrFileBaseName(std::string name) {
  for (char &ch : name) {
    const unsigned char value = static_cast<unsigned char>(ch);
    if (!std::isalnum(value) && ch != '-' && ch != '_' && ch != ' ') ch = '-';
  }
  while (!name.empty() && (name.front() == ' ' || name.front() == '-' || name.front() == '_')) name.erase(name.begin());
  while (!name.empty() && (name.back() == ' ' || name.back() == '-' || name.back() == '_')) name.pop_back();
  return name.empty() ? std::string("Perastage") : name;
}

// Builds the user-facing filename announced with an MVR-xchange commit.
std::string BuildCommitFileName(const std::string &displayName, const std::string &timestampUtc) {
  std::string compactTimestamp = timestampUtc;
  for (char &ch : compactTimestamp) {
    if (ch == ':' || ch == '-' || ch == 'T') ch = '_';
  }
  if (!compactTimestamp.empty() && compactTimestamp.back() == 'Z') compactTimestamp.pop_back();
  return SanitizeMvrFileBaseName(displayName) + "-" + compactTimestamp + ".mvr";
}

// Returns a bounded retry identity for one discovered station.
std::string StationRetryKey(const MvrXchangeRemoteStation &station) {
  if (!station.stationUuid.empty()) return "uuid:" + station.stationUuid;
  if (!station.serviceInstanceName.empty()) return "dns:" + mvr::xchange::NormalizeDnsName(station.serviceInstanceName);
  return "endpoint:" + station.ipAddress + ":" + std::to_string(station.port);
}
}

MvrXchangeService::~MvrXchangeService() { Stop(); }

// Starts the TCP publisher and advertises it through the mDNS abstraction.
bool MvrXchangeService::Start(const MvrXchangeSettings &settings, perastage::BackgroundStopToken canceled) {
  std::lock_guard lifecycle(lifecycleMutex_);
  if (IsRunning()) return true;
  if (sessionActive_) StopLocked();
  discoveryStopRequested_ = false;
  tcpClient_.Resume();
  // Stop can precede worker dispatch. Never revive that queued start.
  if (canceled.StopRequested()) {
    RequestStop();
    return false;
  }
  manual_ = false;
  joinRetryAfter_.clear();
  { std::lock_guard lock(statusLogMutex_); lastStationCountsLog_.clear(); }
  settings_ = settings;
  settings_.activeInterface = SelectMvrXchangeNetworkInterface(settings.selectedInterfaceId);
  if (!settings_.activeInterface.isUp) {
    Log("MVR-xchange selected interface unavailable. Refresh interfaces and select the intended network.");
    RequestStop();
    return false;
  }
  tcpClient_.SetSourceAddress(settings_.activeInterface.ipv4Address);
  settings_.stationUuid = CanonicalizeUuid(settings_.stationUuid);
  if (!tcpServer_.Start(settings_,
        [this](const std::string &fileUuid) { return ResolveRequest(fileUuid); }, {},
        [this](const std::string &msg) { Log(msg); },
        [this](MvrXchangeRemoteStation station, auto &inventory) {
          return HandleIncomingJoin(std::move(station), inventory);
        },
        [this](const std::string &stationUuid) { return HandleIncomingLeave(stationUuid); },
        [this](const MvrXchangeCommit &commit) { return HandleIncomingCommit(commit); })) {
    RequestStop();
    Log("MVR-xchange service failed to start.");
    return false;
  }
  settings_.port = tcpServer_.Port();
  sessionActive_ = true;
  if (discoveryStopRequested_) {
    StopLocked();
    return false;
  }
  if (!mdnsService_.Start(settings_, tcpServer_.Port())) {
    Log("MVR-xchange mDNS advertisement failed: " + mdnsService_.LastError());
    StopLocked();
    return false;
  }
  Log("MVR-xchange mDNS backend: " + mdnsService_.BackendName());
  Log("MVR-xchange service type: " + mdnsService_.ServiceType());
  Log("MVR-xchange group service: " + mdnsService_.GroupServiceName());
  Log("MVR-xchange instance: " + mdnsService_.ServiceInstanceName());
  Log("MVR-xchange station UUID: " + settings_.stationUuid);
  Log("MVR-xchange TCP listen: " + tcpServer_.BoundAddress() + ":" + std::to_string(tcpServer_.Port()));
  Log("MVR-xchange selected interface: " + mdnsService_.SelectedInterfaceDescription());
  Log("MVR-xchange advertised A record: " + mdnsService_.AdvertisedIpAddress());
  {
    std::lock_guard lock(mutex_);
    stationRegistry_.SetLocalIdentity(settings_.stationUuid, mdnsService_.ServiceInstanceName(),
                                      mdnsService_.AdvertisedIpAddress(), tcpServer_.Port());
  }
  if (!mdnsDiscovery_.Start(settings_, mdnsService_.ServiceInstanceName(), settings_.stationUuid,
                            [this](const std::string &msg) { Log(msg); })) {
    Log("MVR-xchange persistent discovery is unavailable.");
  }
  if (discoveryStopRequested_) {
    StopLocked();
    return false;
  }
  try {
    discoveryThread_ = std::thread(&MvrXchangeService::DiscoveryLoop, this);
  } catch (const std::system_error &) {
    Log("MVR-xchange could not start the discovery worker.");
    StopLocked();
    return false;
  }
  Log("MVR-xchange active station discovery started.");
  Log("MVR-xchange service started on TCP " + mdnsService_.AdvertisedIpAddress() + ":" + std::to_string(tcpServer_.Port()) + ".");
  return true;
}

void MvrXchangeService::RequestStop() {
  discoveryStopRequested_ = true;
  wake_.notify_all();
  tcpClient_.RequestStop();
  tcpServer_.RequestStop();
}

void MvrXchangeService::Stop() {
  std::lock_guard lifecycle(lifecycleMutex_);
  StopLocked();
}

void MvrXchangeService::StopLocked() {
  const bool wasRunning = sessionActive_.exchange(false);
  RequestStop();
  std::lock_guard command(commandMutex_);
  if (discoveryThread_.joinable()) discoveryThread_.join();
  mdnsDiscovery_.Stop();
  tcpServer_.Stop();
  if (wasRunning) {
    try {
      auto members = stationRegistry_.JoinedStations();
      std::erase_if(members, [this](const auto &station) {
        return stationRegistry_.IsOwnStation(ResolveOutgoingEndpoint(station));
      });
      MvrXchangeTcpClient::NotifyDeparture(members, settings_.stationUuid,
                                          [this](const auto &message) { Log(message); }, settings_.activeInterface.ipv4Address);
    } catch (const std::exception &) {
      Log("MVR-xchange departure notification failed.");
    }
  }
  mdnsService_.Stop();
  {
    std::lock_guard lock(mutex_);
    stationRegistry_ = {};
    // A restart may publish on a different interface or in a different group.
    commits_.Clear();
  }
  if (wasRunning) Log("MVR-xchange service stopped.");
}

// Returns whether the publisher is currently running.
bool MvrXchangeService::IsRunning() const { return sessionActive_ && !discoveryStopRequested_; }

// Returns the active TCP listening port.
int MvrXchangeService::Port() const { return tcpServer_.Port(); }

// Returns the IP address advertised for incoming MVR-xchange connections.
std::string MvrXchangeService::AdvertisedIpAddress() const { return mdnsService_.AdvertisedIpAddress(); }

// Capture only on the scene owner thread. Network work receives owned bytes.
std::optional<MvrXchangeCommit> MvrXchangeService::CaptureCurrentScene(const std::string &comment, const std::string &fileNameBase) {
  if (!IsRunning()) return {};
  std::vector<uint8_t> bytes;
  MvrExporter exporter;
  const auto exported = mvr_export_transport::WriteToBuffer(
      [&](const std::string &path) { return exporter.ExportToFile(path); },
      bytes, mvr::xchange::kMaxMvrPayloadBytes);
  if (!exported.success) {
    Log("MVR-xchange publish failed: " +
        (exported.reason.empty() ? std::string("the current scene could not be exported.") :
                                   exported.reason));
    return {};
  }
  if (!ContainsGeneralSceneDescription(bytes)) {
    Log("MVR-xchange publish failed because the exported MVR archive does not contain GeneralSceneDescription.xml.");
    return {};
  }
  MvrXchangeCommit commit;
  commit.fileUuid = GenerateMvrXchangeUuid();
  commit.stationUuid = CanonicalizeUuid(settings_.stationUuid);
  commit.comment = comment;
  commit.timestampUtc = CurrentUtcTimestamp();
  commit.fileName = BuildCommitFileName(fileNameBase.empty() ? settings_.stationName : fileNameBase, commit.timestampUtc);
  commit.payload = mvr::xchange::Payload(std::move(bytes));
  return commit;
}

MvrXchangeService::PublicationResult MvrXchangeService::Publish(MvrXchangeCommit commit) {
  std::lock_guard command(commandMutex_);
  if (!IsRunning() || commit.stationUuid != settings_.stationUuid) return {};
  std::vector<MvrXchangeRemoteStation> previouslyJoined;
  {
    // Freeze membership and inventory atomically against background discovery JOINs.
    std::lock_guard discoveryLock(discoveryMutex_);
    std::lock_guard lock(mutex_);
    if (discoveryStopRequested_) return {};
    const mvr::xchange::PublicationSession publication(stationRegistry_);
    previouslyJoined = publication.CommitDestinations();
    if (!commits_.Add(commit)) return {};
  }
  // Refresh endpoint evidence without queueing unrelated JOINs before delivery.
  RefreshEndpoints();
  auto result = SendCommitToJoinedStations(commit, previouslyJoined);
  Log("MVR-xchange published revision FileUUID=" + commit.fileUuid + ", bytes=" + std::to_string(commit.FileSize()) + ", created=" + commit.timestampUtc + ".");
  return result;
}

// Returns a snapshot of locally published MVR commits.
std::vector<MvrXchangeCommit> MvrXchangeService::GetLocalCommits() const {
  std::lock_guard lock(mutex_);
  return InventoryLocked();
}

std::vector<MvrXchangeCommit> MvrXchangeService::InventoryLocked() const {
  auto commits = commits_.List();
  for (auto &commit : commits) {
    commit.declaredFileSize = commit.FileSize();
    commit.declaredFileSizeSpecified = true;
    commit.payload = {};
  }
  return commits;
}

// Returns a snapshot of known remote MVR-xchange stations.
std::vector<MvrXchangeRemoteStation> MvrXchangeService::GetKnownStations() const {
  std::lock_guard lock(mutex_);
  return stationRegistry_.List();
}

// Runs an immediate active discovery pass when requested by the user.
MvrXchangeService::DiscoveryResult MvrXchangeService::DiscoverNow() {
  std::lock_guard command(commandMutex_);
  DiscoveryResult result;
  if (!IsRunning()) return result;
  const auto before = GetKnownStations();
  const auto start = std::chrono::steady_clock::now();
  const auto stamp = std::chrono::duration_cast<std::chrono::milliseconds>(start.time_since_epoch()).count();
  Log("MVR-xchange Discover Now on " + InterfaceDescription() + " group=" + mdnsService_.GroupServiceName());
  if (!mdnsDiscovery_.QueryNow()) {
    Log("MVR-xchange discovery socket unavailable.");
    return result;
  }
  // Observe responses on the command worker, never on the GUI or multicast thread.
  {
    std::unique_lock lock(wakeMutex_);
    if (wake_.wait_until(lock, start + std::chrono::seconds(2),
                         [this] { return discoveryStopRequested_.load(); })) return result;
  }
  const auto peers = mdnsDiscovery_.Snapshot();
  {
    std::lock_guard lock(mutex_);
    stationRegistry_.ReconcileDiscovered(peers);
    for (const auto &peer : peers) {
      if (stationRegistry_.IsOwnStation(peer)) continue;
      const auto prior = std::find_if(before.begin(), before.end(), [&](const auto &known) {
        return (!peer.stationUuid.empty() && known.stationUuid == peer.stationUuid) ||
               (known.stationUuid.empty() && mvr::xchange::DnsNamesEqual(known.serviceInstanceName, peer.serviceInstanceName));
      });
      if (prior == before.end() || !prior->discovered) ++result.added;
      else if (peer.lastSeenMonotonicMs >= static_cast<std::uint64_t>(stamp)) ++result.refreshed;
    }
  }
  result.sent = mdnsDiscovery_.QuerySent();
  Log("MVR-xchange Discover Now sent=" + std::to_string(result.sent) +
      " new=" + std::to_string(result.added) + " rediscovered=" + std::to_string(result.refreshed));
  manual_ = true;
  wake_.notify_all();
  return result;
}


// Requests an advertised remote MVR commit payload by station and FileUUID.
std::optional<MvrXchangeCommit> MvrXchangeService::RequestRemoteCommit(const std::string &stationUuid, const std::string &fileUuid) {
  std::lock_guard command(commandMutex_);
  if (!IsRunning()) return {};
  const std::string canonicalStationUuid = CanonicalizeUuid(stationUuid);
  const std::string canonicalFileUuid = CanonicalizeUuid(fileUuid);
  RefreshEndpoints();
  const auto stations = GetKnownStations();
  auto stationIt = std::find_if(stations.begin(), stations.end(), [&](const MvrXchangeRemoteStation &station) {
    return !canonicalStationUuid.empty() && station.stationUuid == canonicalStationUuid &&
           !station.left && (station.incomingJoined || station.outgoingJoined);
  });
  if (stationIt == stations.end()) {
    Log("MVR-xchange request failed because the remote station is no longer known.");
    return std::nullopt;
  }
  const auto endpoint = ResolveOutgoingEndpoint(*stationIt);
  if (endpoint.ipAddress.empty() || endpoint.port <= 0 ||
      (endpoint.ipAddress == AdvertisedIpAddress() && endpoint.port == Port())) {
    Log("MVR-xchange request failed because the remote station has no reachable endpoint.");
    return std::nullopt;
  }
  return tcpClient_.RequestCommit(endpoint, canonicalFileUuid, canonicalStationUuid, [this](const std::string &msg) { Log(msg); });
}

// Installs a log callback for GUI-safe status forwarding.
void MvrXchangeService::SetLogCallback(LogCallback callback) {
  std::lock_guard lock(logCallbackMutex_);
  logCallback_ = std::move(callback);
}

// Resolves a request by FileUUID, treating an empty FileUUID as the latest commit.
std::optional<MvrXchangeCommit> MvrXchangeService::ResolveRequest(const std::string &fileUuid) const {
  std::lock_guard lock(mutex_);
  if (discoveryStopRequested_) return {};
  if (fileUuid.empty()) return commits_.Latest();
  return commits_.FindByFileUuid(fileUuid);
}

// Tracks an incoming MVR_JOIN in the remote station registry.
std::string MvrXchangeService::HandleIncomingJoin(MvrXchangeRemoteStation station, std::vector<MvrXchangeCommit> &inventory) {
  Log("MVR-xchange incoming JOIN StationUUID=" + station.stationUuid + " observed IP=" + station.ipAddress);
  {
    std::lock_guard lock(mutex_);
    if (discoveryStopRequested_ || !stationRegistry_.UpsertIncomingJoin(std::move(station)))
      return "Station admission failed (local identity or remote station limit).";
    // Admission and JOIN_RET inventory share the publication boundary.
    inventory = InventoryLocked();
  }
  LogStationCounts();
  return {};
}

// Applies explicit leave state received from a remote station.
std::string MvrXchangeService::HandleIncomingLeave(const std::string &stationUuid) {
  Log("MVR-xchange MVR_LEAVE StationUUID=" + stationUuid);
  std::lock_guard lock(mutex_);
  return stationRegistry_.MarkLeft(stationUuid) ? std::string{} : "MVR_LEAVE does not belong to a known station.";
}

// Validates targeting and records one incoming remote commit announcement.
std::string MvrXchangeService::HandleIncomingCommit(const MvrXchangeCommit &commit) {
  Log("MVR-xchange incoming MVR_COMMIT StationUUID=" + commit.stationUuid + " FileUUID=" + commit.fileUuid);
  if (!commit.forStationsUuid.empty() && std::find(commit.forStationsUuid.begin(), commit.forStationsUuid.end(), settings_.stationUuid) == commit.forStationsUuid.end())
    return "MVR_COMMIT is not addressed to this station.";
  std::lock_guard lock(mutex_);
  if (discoveryStopRequested_ || !stationRegistry_.ApplyCommit(commit)) return "MVR_COMMIT does not belong to a joined station.";
  return {};
}

// Sends an outgoing MVR_JOIN to a remote station with a resolved service endpoint.
bool MvrXchangeService::TryOutgoingJoin(const MvrXchangeRemoteStation &station) {
  bool selfStation = false;
  bool shouldJoin = false;
  {
    std::lock_guard lock(mutex_);
    selfStation = stationRegistry_.IsOwnStation(station);
    if (!selfStation) shouldJoin = stationRegistry_.ShouldInitiateOutgoingJoin(station);
  }
  if (selfStation) {
    Log("MVR-xchange rejected a self JOIN endpoint for instance=" + station.serviceInstanceName + " at " +
        station.ipAddress + ":" + std::to_string(station.port) + ".");
    return false;
  }
  if (!shouldJoin) return false;
  const auto endpoint = ResolveOutgoingEndpoint(station);
  if (endpoint.ipAddress.empty() || endpoint.port <= 0) return false;
  Log("MVR-xchange resolved StationName=" + station.stationName + " StationUUID=" + station.stationUuid +
      " instance=" + station.serviceInstanceName + " SRV owner=" + station.serviceInstanceName +
      " target=" + station.hostName + " endpoint=" + endpoint.ipAddress + ":" + std::to_string(endpoint.port) +
      " responder=" + (station.mdnsResponderAddress.empty() ? std::string("unknown") : station.mdnsResponderAddress) + ".");
  MvrXchangeRemoteStation joinedStation;
  const auto commits = GetLocalCommits();
  if (!tcpClient_.SendJoin(endpoint, settings_, commits, joinedStation, [this](const std::string &msg) { Log(msg); })) return false;
  std::lock_guard lock(mutex_);
  return stationRegistry_.UpsertOutgoingJoin(joinedStation);
}

// Sends an MVR_COMMIT announcement to all joined remote stations with known endpoints.
MvrXchangeService::PublicationResult MvrXchangeService::SendCommitToJoinedStations(
    const MvrXchangeCommit &commit, const std::vector<MvrXchangeRemoteStation> &destinations) {
  PublicationResult result{true};
  for (const auto &snapshot : destinations) {
    MvrXchangeRemoteStation endpoint;
    {
      std::lock_guard lock(mutex_);
      const auto *current = stationRegistry_.CurrentMember(snapshot);
      if (!current) continue;
      endpoint = ResolveOutgoingEndpoint(*current);
      if (stationRegistry_.IsOwnStation(endpoint)) endpoint.port = 0;
    }
    ++result.eligible;
    if (discoveryStopRequested_ || endpoint.ipAddress.empty() || endpoint.port <= 0) {
      ++result.skipped;
      Log("MVR_COMMIT unavailable StationUUID=" + snapshot.stationUuid);
    } else if (tcpClient_.SendCommit(endpoint, commit, [this](const auto &msg) { Log(msg); })) {
      ++result.acknowledged;
    } else {
      ++result.failed;
    }
  }
  Log("MVR-xchange local revision stored FileUUID=" + commit.fileUuid +
      " MVR_COMMIT eligible=" + std::to_string(result.eligible) +
      " acknowledged=" + std::to_string(result.acknowledged) +
      " failed=" + std::to_string(result.failed) + " skipped=" + std::to_string(result.skipped));
  return result;
}

void MvrXchangeService::RefreshEndpoints() {
  std::lock_guard lock(mutex_);
  stationRegistry_.ReconcileDiscovered(mdnsDiscovery_.Snapshot());
}

// Runs one active mDNS discovery pass and joins newly discovered stations.
void MvrXchangeService::ReconcileDiscoveredStations(bool requestQuery) {
  std::lock_guard discoveryLock(discoveryMutex_);
  if (discoveryStopRequested_) return;
  const auto stations = mdnsDiscovery_.Snapshot();
  {
    std::lock_guard lock(mutex_);
    if (discoveryStopRequested_) return;
    stationRegistry_.ReconcileDiscovered(stations);
  }
  const auto now = std::chrono::steady_clock::now();
  std::set<std::string> currentRetryKeys;
  for (const auto &station : stations) {
    if (discoveryStopRequested_) break;
    const std::string retryKey = StationRetryKey(station) + "@" + station.ipAddress + ":" + std::to_string(station.port);
    currentRetryKeys.insert(retryKey);
    bool shouldJoin = false;
    {
      std::lock_guard lock(mutex_);
      shouldJoin = stationRegistry_.ShouldInitiateOutgoingJoin(station);
    }
    const auto retry = joinRetryAfter_.find(retryKey);
    if (shouldJoin && (requestQuery || retry == joinRetryAfter_.end() || retry->second <= now)) {
      joinRetryAfter_[retryKey] = now + std::chrono::seconds(30);
      if (TryOutgoingJoin(station)) joinRetryAfter_.erase(retryKey);
    }
  }
  for (auto it = joinRetryAfter_.begin(); it != joinRetryAfter_.end();)
    it = currentRetryKeys.count(it->first) == 0 ? joinRetryAfter_.erase(it) : std::next(it);
  LogStationCounts();
  if (trace_) {
    Log("MVR-xchange mDNS " + mdnsDiscovery_.Statistics());
    for (std::size_t i = 0; i < stations.size() && i < 16; ++i) {
      const auto &peer = stations[i];
      Log("MVR-xchange DNS-SD instance=" + peer.serviceInstanceName + " responder=" +
          peer.mdnsResponderAddress + " SRV=" + peer.hostName + " endpoint=" + peer.ipAddress +
          ":" + std::to_string(peer.port) + " StationUUID=" + peer.stationUuid +
          " TTL=" + std::to_string(peer.ttlSeconds));
    }
  }
}

// Reconciles the persistent discovery cache with station state periodically.
void MvrXchangeService::DiscoveryLoop() {
  while (!discoveryStopRequested_) {
    ReconcileDiscoveredStations(manual_.exchange(false));
    std::unique_lock lock(wakeMutex_);
    wake_.wait_for(lock, std::chrono::seconds(3), [this] { return discoveryStopRequested_ || manual_; });
  }
}

// Logs current remote station state counters.
void MvrXchangeService::LogStationCounts() const {
  const auto stations = GetKnownStations();
  const auto discovered = std::count_if(stations.begin(), stations.end(), [](const auto &station) { return station.discovered; });
  const auto incoming = std::count_if(stations.begin(), stations.end(), [](const auto &station) { return station.incomingJoined; });
  const auto outgoing = std::count_if(stations.begin(), stations.end(), [](const auto &station) { return station.outgoingJoined; });
  const std::string message = "MVR-xchange remote stations: discovered=" + std::to_string(discovered) + ", incoming joined=" + std::to_string(incoming) + ", outgoing joined=" + std::to_string(outgoing) + ".";
  {
    std::lock_guard lock(statusLogMutex_);
    if (message == lastStationCountsLog_) return;
    lastStationCountsLog_ = message;
  }
  Log(message);
}

// Writes a service message to the application log and optional callback.
void MvrXchangeService::Log(const std::string &message) const {
  std::string line = message.substr(0, 1536);
  std::replace_if(line.begin(), line.end(), [](unsigned char ch) { return ch < 32; }, ' ');
  Logger::Instance().Log(Logger::Level::Info, line);
  LogCallback callback;
  {
    std::lock_guard lock(logCallbackMutex_);
    callback = logCallback_;
  }
  if (callback) callback(line);
}
