#include "mvr_xchange_tcp_client.h"
#include "mvr_xchange_message.h"
#include "mvr_xchange_transport.h"
#include "../../core/uuidutils.h"
#ifdef _WIN32
#include <winsock2.h>
#else
#include <sys/socket.h>
#include <netinet/in.h>
#endif

using namespace mvr::xchange;

namespace {
// Formats the display name used in outgoing connection diagnostics.
std::string StationDisplayName(const MvrXchangeRemoteStation &station) {
  if (!station.stationName.empty()) return station.stationName;
  if (!station.serviceInstanceName.empty()) return station.serviceInstanceName;
  return station.ipAddress + ":" + std::to_string(station.port);
}
}

// Initializes platform networking once for the outgoing client lifetime.
MvrXchangeTcpClient::MvrXchangeTcpClient() {
#ifdef _WIN32
  WSADATA data;
  networkReady_ = WSAStartup(MAKEWORD(2, 2), &data) == 0;
#endif
}

// Balances platform networking initialization after all transactions finish.
MvrXchangeTcpClient::~MvrXchangeTcpClient() {
#ifdef _WIN32
  if (networkReady_) WSACleanup();
#endif
}



// Sends an outgoing MVR_JOIN and parses the remote station's MVR_JOIN_RET response.
bool MvrXchangeTcpClient::SendJoin(const MvrXchangeRemoteStation &station, const MvrXchangeSettings &settings, const std::vector<MvrXchangeCommit> &localCommits, MvrXchangeRemoteStation &joinedStation, LogCallback logCallback) {
  std::intptr_t fd = -1;
  if (!Connect(station, fd, logCallback)) return false;
  const OwnedSocket socket(fd);
  const bool sent = SendJson(fd, mvr::xchange::BuildJoin(settings.stationUuid, settings.stationName, localCommits));
  if (sent && logCallback) logCallback("MVR-xchange sent outgoing MVR_JOIN to " + StationDisplayName(station) + ", local commits=" + std::to_string(localCommits.size()) + ".");
  std::string response;
  const bool received = sent && ReceiveJson(fd, response);
  if (!sent) { if (logCallback) logCallback("MVR-xchange outgoing MVR_JOIN failed while sending to " + StationDisplayName(station) + "."); return false; }
  if (!received) { if (logCallback) logCallback("MVR-xchange outgoing MVR_JOIN failed because no valid response was received from " + StationDisplayName(station) + "."); return false; }
  auto message = mvr::xchange::ParseMessage(response);
  if (!message) { if (logCallback) logCallback("MVR-xchange outgoing MVR_JOIN received malformed JSON from " + StationDisplayName(station) + "."); return false; }
  if (message->type != "MVR_JOIN_RET") { if (logCallback) logCallback("MVR-xchange outgoing MVR_JOIN expected MVR_JOIN_RET from " + StationDisplayName(station) + " but received " + message->type + "."); return false; }
  const std::string validationError = mvr::xchange::ValidateMessage(*message);
  if (!validationError.empty()) { if (logCallback) logCallback("MVR-xchange rejected MVR_JOIN_RET from " + StationDisplayName(station) + ": " + validationError); return false; }
  if (!message->ok) { if (logCallback) logCallback("MVR-xchange outgoing MVR_JOIN was rejected by " + StationDisplayName(station) + ": " + message->text); return false; }
  joinedStation = station;
  joinedStation.stationUuid = message->stationUuid.empty() ? station.stationUuid : message->stationUuid;
  joinedStation.stationName = message->stationName.empty() ? station.stationName : message->stationName;
  joinedStation.provider = message->provider.empty() ? station.provider : message->provider;
  joinedStation.verMajor = message->verMajor;
  joinedStation.verMinor = message->verMinor;
  joinedStation.commits = std::move(message->commits);
  joinedStation.inventorySpecified = message->inventoryPresence != mvr::xchange::InventoryPresence::Absent;
  joinedStation.outgoingJoined = true;
  if (logCallback) logCallback("MVR-xchange received MVR_JOIN_RET from " + StationDisplayName(joinedStation) + ", ok=true, remote commits=" + std::to_string(joinedStation.commits.size()) + ".");
  return true;
}

// Sends one outgoing MVR_COMMIT announcement to a joined remote station.
bool MvrXchangeTcpClient::SendCommit(const MvrXchangeRemoteStation &station, const MvrXchangeCommit &commit, LogCallback logCallback) {
  std::intptr_t fd = -1;
  if (!Connect(station, fd, logCallback)) return false;
  const OwnedSocket socket(fd);
  const bool sent = SendJson(fd, mvr::xchange::BuildCommit(commit));
  std::string response;
  const bool received = sent && ReceiveJson(fd, response);
  if (!sent) { if (logCallback) logCallback("MVR-xchange failed to send MVR_COMMIT to " + StationDisplayName(station) + "."); return false; }
  if (!received) { if (logCallback) logCallback("MVR-xchange sent MVR_COMMIT to " + StationDisplayName(station) + " but did not receive MVR_COMMIT_RET."); return false; }
  auto message = mvr::xchange::ParseMessage(response);
  const bool ok = message && message->type == "MVR_COMMIT_RET" && mvr::xchange::ValidateMessage(*message).empty() && message->ok;
  if (logCallback) logCallback(ok ? "MVR-xchange sent MVR_COMMIT to " + StationDisplayName(station) + " and received MVR_COMMIT_RET." : "MVR-xchange MVR_COMMIT was not acknowledged by " + StationDisplayName(station) + ".");
  return ok;
}

// Sends one outgoing MVR_LEAVE transaction and validates its acknowledgement.
bool MvrXchangeTcpClient::SendLeave(const MvrXchangeRemoteStation &station, const std::string &stationUuid, LogCallback logCallback) {
  std::intptr_t fd = -1;
  if (!Connect(station, fd, logCallback)) return false;
  const OwnedSocket socket(fd);
  const bool sent = SendJson(fd, mvr::xchange::BuildLeave(stationUuid));
  std::string response;
  const bool received = sent && ReceiveJson(fd, response);
  const auto message = received ? mvr::xchange::ParseMessage(response) : std::nullopt;
  return message && message->type == "MVR_LEAVE_RET" && message->ok && mvr::xchange::ValidateMessage(*message).empty();
}


// Requests one advertised MVR file from a remote MVR-xchange station.
std::optional<MvrXchangeCommit> MvrXchangeTcpClient::RequestCommit(const MvrXchangeRemoteStation &station, const std::string &fileUuid, const std::string &sourceStationUuid, LogCallback logCallback) {
  std::intptr_t fd = -1;
  if (!Connect(station, fd, logCallback)) return std::nullopt;
  const OwnedSocket socket(fd);
  const std::string canonicalFileUuid = CanonicalizeUuid(fileUuid);
  const std::string canonicalSourceStationUuid = CanonicalizeUuid(sourceStationUuid);
  if (logCallback) logCallback("MVR-xchange requesting FileUUID=" + canonicalFileUuid + " from StationUUID=" + canonicalSourceStationUuid + ".");
  const bool sent = SendJson(fd, mvr::xchange::BuildRequest(canonicalFileUuid, {canonicalSourceStationUuid}));
  std::optional<std::uint64_t> advertisedSize;
  for (const auto &metadata : station.commits) {
    if ((!canonicalFileUuid.empty() && metadata.fileUuid == canonicalFileUuid) && metadata.declaredFileSizeSpecified) advertisedSize = metadata.declaredFileSize;
  }
  std::string error;
  auto packet = sent ? ReceiveFramedMessage(fd, true, IncomingPayloadBudget(), {}, error, &stopRequested_)
                     : std::nullopt;
  if (!packet) {
    if (logCallback) logCallback("MVR-xchange request failed for " + StationDisplayName(station) +
                                 ": " + (sent ? error : "request could not be sent"));
    return std::nullopt;
  }
  const auto bytes = packet->payload.Bytes();
  if (packet->type == PacketType::Json) {
    const auto message = ParseMessage(std::string(bytes.begin(), bytes.end()));
    const bool validError = message && message->type == "MVR_REQUEST_RET" &&
                            !message->ok && ValidateMessage(*message).empty();
    if (logCallback) logCallback(validError ? "MVR-xchange request was rejected by " +
                                 StationDisplayName(station) + ": " + message->text :
                                 "MVR-xchange request received an invalid JSON response.");
    return std::nullopt;
  }
  if (bytes.empty() || (advertisedSize && bytes.size() != *advertisedSize)) {
    if (logCallback) logCallback("MVR-xchange rejected an empty payload or a FileSize mismatch.");
    return std::nullopt;
  }
  MvrXchangeCommit commit;
  commit.fileUuid = canonicalFileUuid;
  commit.stationUuid = CanonicalizeUuid(station.stationUuid);
  commit.payload = std::move(packet->payload);
  if (logCallback) logCallback("MVR-xchange received requested MVR payload from " +
                               StationDisplayName(station) + ", bytes=" + std::to_string(bytes.size()) + ".");
  return commit;
}

bool MvrXchangeTcpClient::Connect(const MvrXchangeRemoteStation &station, Socket &fd,
                                  LogCallback logCallback) {
  if (!networkReady_ || stopRequested_) return false;
  OwnedSocket socketOwner(static_cast<Socket>(socket(AF_INET, SOCK_STREAM, 0)));
  const Socket candidate = socketOwner.Get();
  if (candidate == kInvalidSocket || !ConfigureSocket(candidate) ||
      !ConnectIpv4(candidate, station.ipAddress, station.port, Milliseconds{2000}, &stopRequested_)) {
    if (logCallback) logCallback("MVR-xchange connection failed or timed out to " + StationDisplayName(station) + ".");
    return false;
  }
  fd = socketOwner.Release();
  return true;
}

bool MvrXchangeTcpClient::SendJson(Socket fd, const std::string &json) {
  std::string error;
  return SendFramedMessage(fd, PacketType::Json, JsonBytes(json), {}, error, &stopRequested_);
}

bool MvrXchangeTcpClient::ReceiveJson(Socket fd, std::string &json) {
  std::string error;
  const auto message = ReceiveFramedMessage(fd, false, IncomingPayloadBudget(), {}, error, &stopRequested_);
  if (!message) return false;
  const auto bytes = message->payload.Bytes();
  json.assign(bytes.begin(), bytes.end());
  return true;
}
