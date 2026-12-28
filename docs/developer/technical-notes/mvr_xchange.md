# MVR-xchange TCP Mode publisher

MVR-xchange lets compatible applications discover each other on a local network and exchange MVR revisions. Perastage's current integration acts as a minimal TCP Mode station and publisher for the current scene.

The TCP listener and outgoing connections use one selected IPv4 address, including in Auto mode. A missing explicit interface prevents startup. Group discovery and MVR_JOIN provide no access control. Clients should send JOIN on connection. The server also accepts a request on a fresh transfer connection. An empty or omitted FileUUID resolves only the latest manually published snapshot. It never exports current edits on demand. Invalid and unknown UUIDs cannot select the latest snapshot. Stopping clears all published snapshots before another session can start.

## Supported in this version

- Manual TCP Mode service start and stop from **File → MVR-xchange...**.
- mDNS/DNS-SD advertisement for `_mvrxchange._tcp.local.` using the vcpkg `mdns` backend when MVR-xchange discovery is enabled.
- Group discovery through `<group>._mvrxchange._tcp.local.` responses, for example `Default._mvrxchange._tcp.local.`.
- TXT records containing `StationName` and `StationUUID`.
- Manual **Publish Current MVR** revisions using the existing Perastage MVR exporter.
- In-memory history for the most recent published revisions.
- Basic TCP Mode handling for `MVR_JOIN`, `MVR_JOIN_RET`, `MVR_LEAVE`, `MVR_COMMIT`, and `MVR_REQUEST` message flows.
- Remote station tracking for discovered, incoming joined, and outgoing joined station states.
- Distinct station instances in the `<station>.<group>._mvrxchange._tcp.local.` form, discovered through the selected group PTR owner.
- Active mDNS discovery of stations in the selected group and outgoing `MVR_JOIN` attempts to resolved stations.
- Outgoing `MVR_JOIN` message construction and TCP client support for station handshakes and commit announcements.
- Canonical lowercase UUID handling for local and remote MVR-xchange `StationUUID` and `FileUUID` values using Perastage's shared UUID utilities.
- Requests for a known `FileUUID` return the matching non-empty MVR binary packet. Requests with an empty `FileUUID` use the specification-defined latest-revision behavior and return the latest published revision when one exists.
- Requested remote MVR payloads keep the advertised MVR file name when opened as a new project, while merge imports preserve the current project name.

## Discovery requirements

Perastage uses the vcpkg `mdns` port for MVR-xchange discovery. The CMake option `PERASTAGE_ENABLE_MVR_XCHANGE_MDNS` defaults to `ON`; when it is enabled, CMake requires the `mdns` package and links the `mdns::mdns` target. If the option is turned `OFF`, Perastage builds a disabled backend that reports a clear runtime error instead of pretending discovery is active.

The dialog log reports the service type, group service name, station name, station UUID, advertised TCP port, backend name (`mdns`), host name, selected interface, advertised address, discovered stations, resolved endpoints, failed resolutions, and transfer byte counts. These diagnostics are written to the dialog log and application log without blocking modal message boxes. Use this information to compare Perastage's advertised interface with the interface selected in the receiving application.

## Build dependency

Install the vcpkg `mdns` port before configuring Perastage with MVR-xchange discovery enabled:

```bash
vcpkg install mdns:x64-windows
vcpkg install mdns:x64-linux
vcpkg install mdns:x64-osx
```

The intended backend does not require a manual Bonjour or Avahi installation. If you explicitly configure with `-DPERASTAGE_ENABLE_MVR_XCHANGE_MDNS=OFF`, the TCP publisher can still be compiled, but network discovery is unavailable and the dialog reports that state clearly.

## How to use

1. Open or create a scene in Perastage.
2. Choose **File → MVR-xchange...**.
3. Review the station name, group name, station UUID, and port. New/default installations use a station label like `Perastage on PERAMATO - DESKTOP`, preferring the full host name when available; custom station names are preserved.
4. Click **Start** to start the TCP Mode service and mDNS advertisement. The dialog status shows the advertised IP address and TCP port, for example `Running on 192.168.1.50:42424`.
5. Click **Publish Current MVR** to export the current scene into memory and announce it as a new MVR revision. Perastage announces a user-friendly file name based on the current project name and UTC publish timestamp instead of exposing the internal `FileUUID` in the suggested file name.
6. In a compatible client such as grandMA3, open the MVR-xchange view, select the same group name, select the same physical network interface, enable MVR-xchange, and request the published MVR revision.


7. Select an advertised file and choose **Request Selected MVR**. A complete staged download opens the existing import choice. Stop or close the dialog to cancel pending work. After Stop finishes, start again, discover and explicitly repeat any interrupted request.

## TCP Mode join flow

The current MVR-xchange specification says TCP Mode uses mDNS discovery, the `_mvrxchange._tcp.local.` service, a group subservice such as `Default._mvrxchange._tcp.local.`, TXT records with `StationName` and `StationUUID`, and peer-to-peer `MVR_JOIN` messages to stations registered in the same group. Perastage follows that flow for the minimal publisher path:

1. Perastage publishes PTR records owned by `_mvrxchange._tcp.local.` and the selected group service, such as `Default._mvrxchange._tcp.local.`, targeting one distinct station instance. SRV and TXT records are owned by that exact station instance; SRV targets a stable, station-specific `.local.` host name, and A resolves that host on the selected interface. TXT carries the user-facing `StationName` and persistent `StationUUID`.
2. Perastage tracks remote stations that are discovered through mDNS or that send an incoming `MVR_JOIN`.
3. Perastage keeps one UDP socket bound to multicast port 5353 on the selected interface, continuously consumes responses and unsolicited announcements, and periodically queries the base service. Its TTL cache associates PTR, SRV, TXT, A, and AAAA records even when answer and additional records arrive out of order, while retaining the responder and interface origin so records from independent stations cannot be combined.
4. Perastage answers incoming `MVR_JOIN` with `MVR_JOIN_RET` including local station identity and current commit metadata.
5. Perastage sends outgoing `MVR_JOIN` and parses `MVR_JOIN_RET` for resolved remote stations.
6. Incoming TCP connections may remain open after `MVR_JOIN` until the idle deadline and carry additional JOIN, COMMIT, REQUEST, or LEAVE messages using the normal packet framing. This supports peers that retain their joined connection, while peers that close after a response and reconnect for a later operation remain supported. An incoming JOIN receives one JOIN_RET and never causes a reciprocal JOIN. A publication freezes its destination set before adding the new revision to JOIN inventory: stations already joined in either direction receive one COMMIT and are never sent a reciprocal discovery JOIN, while a station joined by discovery during that publication learns the revision only through JOIN inventory. There is no socket broadcast or periodic TCP heartbeat. The narrow grandMA3 port `42424` fallback remains isolated to endpoint resolution and is used only when an identified grandMA3 station omitted its SRV port.

The dialog uses a compact two-column settings area so the remote content remains visible without enlarging the window. It shows every known remote station separately from its advertised files, including discovery/membership state, endpoint, and StationUUID. Both remote lists scroll independently when their contents exceed the available area. These fields distinguish a raw discovery record from a completed MVR-xchange handshake. The recent protocol log can be copied with **Copy Log**. Use **Discover Now** to run an immediate discovery pass instead of waiting for the periodic discovery loop. Automatic failed JOIN attempts use a 30-second per-station retry delay, manual discovery bypasses that delay, and unchanged station counters are not logged repeatedly. If a non-grandMA3 remote station only opens an incoming join connection and does not advertise a reachable TCP endpoint, Perastage cannot push a later `MVR_COMMIT` to that station through standard TCP Mode; the latest commit list is still returned on the station's next `MVR_JOIN`.

UUID text is canonicalized to lowercase by Perastage. UUID hexadecimal digits are case-insensitive, so an uppercase grandMA3 display and a lowercase Perastage display represent the same UUID; comparison and deduplication use the canonical value rather than display casing.


## Compliance and hardening notes

Perastage implements the official TCP Mode exchange path conservatively:

- Supported official flows: mDNS/DNS-SD service advertisement, same-group discovery, `MVR_JOIN`, `MVR_JOIN_RET`, `MVR_LEAVE`, `MVR_COMMIT`, `MVR_COMMIT_RET`, `MVR_REQUEST`, and `MVR_REQUEST_RET` error responses.
- Supported packet payloads: JSON UTF-8 packets for protocol messages and MVR file packets for successful file requests. Ordinary output remains a canonical single package. Incoming multipart payloads are reassembled in zero-based order on their dedicated transaction connection with stable count/type, duplicate, overflow, cumulative-size, and missing-fragment checks.
- Message parsing rejects malformed JSON, missing required identity fields, invalid UUIDs in required UUID fields, and unsupported message types without crashing the service. JOIN and JOIN_RET emit only the canonical `Commits` member and always include `Provider`. The parser accepts legacy `Files` only when `Commits` is absent, distinguishes absent inventory from a present empty inventory, deduplicates metadata by FileUUID and StationUUID, and never allocates payload storage from a remote FileSize declaration. At the input boundary only, a JOIN_RET without `Provider` is accepted because the adjusted official MVR 1.6 response example omits that field despite Table 69 declaring it non-optional; MVR_JOIN still requires it. JOIN and JOIN_RET accept the specification-defined `0.0` new-member version used by grandMA3-class senders, while mixed `0.x` versions remain invalid and local output stays canonical 1.6. One malformed embedded commit rejects the entire JOIN or JOIN_RET with a typed error; valid entries require canonicalizable UUIDs, unsigned FileSize, supported version fields, and valid target UUIDs. Commit metadata accepts canonical 1.0–1.6 versions and the specification-defined 0/0 marker used when joining as a new member. Unsupported official session migration messages are not acted on by the TCP publisher.
- Published revisions are kept in a bounded in-memory history. Each revision records the canonical `FileUUID`, local `StationUUID`, user-friendly file name, comment, creation timestamp, file size, and MVR payload.
- Perastage only serves already-published in-memory MVR payloads. It does not export a new MVR from a network worker, and it refuses empty payloads. Manual publishing validates that the exported archive contains `GeneralSceneDescription.xml` before the revision is announced.
- Unknown `FileUUID` requests receive a standard `MVR_REQUEST_RET` error. Empty `FileUUID` requests use the specification-defined latest-file behavior and return an error when no revision is available.
- MVR 1.6 Table 74 defines `MVR_REQUEST.FromStationUUID` as an array of UUIDs, while the official request example inconsistently shows a single string. Perastage therefore emits only the normative array form, using an empty array when there is no source station, and accepts either an array or the documented string form at the input boundary. A non-empty legacy string is normalized to a one-element list, and the example's empty string is normalized to an empty list. Every non-empty UUID is validated and canonicalized before the request is handled. This compatibility does not apply to `MVR_LEAVE`: Table 70 defines its `FromStationUUID` separately as one UUID, so LEAVE output and canonical parsing remain singular.
- For outgoing requests, each `FromStationUUID` value identifies the remote station from which the advertised MVR is retrieved. Perastage uses the selected remote commit owner's StationUUID in this array, not its own local StationUUID, and logs both the requested FileUUID and remote source StationUUID for interoperability diagnostics.

The following items are intentionally outside this implementation:

- WebSocket Mode and DNS-routable session hosting.
- `MVR_NEW_SESSION_HOST` based migration or mode switching.
- Proprietary Peraviz Live Link, incremental synchronization, private messages, automatic Peraviz launch, or automatic scene-change publishing.

If a specification detail is ambiguous in the local copy of the MVR documentation, Perastage keeps the behavior conservative and documents the assumption here instead of adding private behavior to the official MVR-xchange layer.

### Resource limits and lifecycle

The wire format follows [MVR TCP Mode, Tables 66 and 67](https://github.com/mvrdevelopment/spec/blob/main/mvr-spec.md#tcp-mode-1). The listener reads and validates the 28-byte header before reserving body storage and accepts only JSON. The client accepts binary data only as a file-request response. Limits remain 1 MiB for JSON, 512 MiB for MVR, and 1,024 zero-based packages per message. Package type and count must agree, and the total size is checked before each fragment. JSON parsing also bounds nesting and parser events before reading metadata. Outgoing messages keep the existing single-package framing. If an explicit request has advertised `FileSize` metadata, the completed response must match it.

| Resource | Policy |
| --- | --- |
| TCP workers | Up to 16 server connections. The listener reaps finished workers even if no new peers connect. |
| Receive storage | A shared 1 GiB process budget covers allocated capacity, including retained downloads and both allocations during multipart growth. |
| Active MVR sends | A separate 1 GiB process budget accounts for payload capacity pinned by active sends. A valid request receives a standard error response when the budget is busy. |
| Local publication | Up to five revisions and 1 GiB of retained payloads. Old revisions are evicted first. An MVR is sized before it is read back from the exporter’s temporary archive. Socket workers share immutable bytes, and JOIN advertisements carry metadata only. |
| Remote and discovery metadata | Up to 64 stations, up to 512 revisions and 512 KiB of estimated inventory storage per station, and 4,096 cached mDNS records. An expired or inactive station can make room for a new one. Recent revision entries take precedence when an inventory fills. |
| Diagnostic delivery | TCP diagnostics are rate-limited to 128 per second. The dialog keeps a bounded queue and refreshes it in batches on the GUI thread. |

The server closes a connection after 120 seconds without the next header, or after 15 seconds without receive progress during a command. An incomplete control message also has a 30-second total deadline. A server write must make progress within 5 seconds. The client retains its 2-second connect and I/O timeouts. File transfers have a 20-minute overall deadline from first progress, so a sequence of partial reads or writes cannot hold a reservation indefinitely. Stop cancels outgoing discovery transactions and closes the server’s active connections before joining workers.

A completed file is written to a temporary workspace using the same disk-headroom and checked-close helpers as ordinary MVR import. **Open as New Project** and **Merge into Current Project** still run the standard validated archive pipeline. An interrupted or size-mismatched transfer never reaches the import dialog.

Station membership is independent of socket lifetime. Incoming and outgoing handshake facts are retained in the station registry; explicit MVR_LEAVE is wired to the registry and suppresses publication and automatic discovery JOINs until a later valid JOIN initiated by the remote station, and inventory replacement happens only when the JOIN inventory member was present. Incoming targeted MVR_COMMIT metadata updates the associated joined station without erasing unrelated history. Canonical MVR_LEAVE output uses `FromStationUUID`; `StationUUID` is accepted only as a read-only legacy alias. DNS identities compare ASCII case-insensitively without requiring a trailing root dot. A valid StationUUID promotes and merges provisional DNS identity; endpoint reuse never merges two different known StationUUID values, and incoming COMMIT metadata is accepted only for an active protocol membership.

### Multicast discovery and DNS-SD cache

The browser owns a reusable UDP 5353 socket, joins `224.0.0.251` on the selected IPv4 interface, receives answer and additional records continuously, and uses an immediate query, one fast three-second refresh, then thirty-second steady refreshes. Background station reconciliation never forces a query; only the explicit **Discover Now** action does. Stop waits for the bounded receive poll before closing the socket, and restart creates a fresh cache for the newly selected interface. TCP listener shutdown likewise uses a bounded readiness poll rather than relying on platform-specific interruption of a blocking `accept()`. `SO_REUSEADDR` is required and `SO_REUSEPORT` is enabled where supported. Builds with `PERASTAGE_ENABLE_MVR_XCHANGE_MDNS=OFF` retain an explicit disabled backend.

PTR, SRV, TXT, A, and AAAA records retain their owner, target or address, TTL, interface identifier, responder address, last-seen time, and calculated expiry. Resolution requires SRV and TXT ownership to match the exact station instance named by PTR; it never substitutes records owned by the group service while waiting for station records. Multiple responders and multiple station instances therefore remain separate cache origins, preventing one station's TXT identity, SRV port, or host address from being combined with another station. Both group-owned and base-service PTR discovery are accepted when their target is visibly a concrete instance in the selected group. Separate TXT strings in one DNS message merge case-insensitive keys, while a refreshed TXT RRset replaces the previous set. DNS identity is ASCII case-insensitive and ignores an optional trailing root dot while display spelling is preserved. TTL zero schedules the RFC 6762 one-second goodbye grace period; expiry removes the record from resolution, and station reconciliation clears stale incoming/outgoing handshake state. Absence is determined by TTL evidence rather than one unanswered query. IPv6 records are cached and displayed, although the current TCP transport still opens IPv4 sockets, so an AAAA-only peer is not yet reachable.

The group service and concrete station instance are deliberately different names; startup refuses an ambiguous configuration if they ever compare equal. StationUUID remains the protocol identity once TXT or JOIN data is available. Perastage's SRV host label is derived from the application name, machine name, and a stable StationUUID suffix rather than the user-facing StationName, avoiding collisions with another application on the same machine without changing the persisted StationUUID. As a second defensive layer, the registry rejects its own StationUUID or exact advertised IP-and-port endpoint and uses the service name when identity and endpoint are incomplete while allowing other applications on the same IP when their TCP ports differ.

## UUID policy

MVR-xchange station and file identifiers use Perastage's shared `core/uuidutils.h` helpers. Locally generated `StationUUID` and `FileUUID` values are canonical lowercase UUID strings in `8-4-4-4-12` form. UUIDs read from settings, JSON messages, and mDNS TXT records are canonicalized before storage and comparison so uppercase or dashless remote station UUIDs still deduplicate correctly. Invalid UUIDs are rejected for protocol fields where the official message requires a UUID, including `StationUUID` in JOIN messages, canonical `FromStationUUID` in LEAVE/REQUEST messages, and `FileUUID`/`StationUUID` in COMMIT messages. The legacy LEAVE `StationUUID` alias is canonicalized and validated only at the input boundary.

## Network interface and port debugging

The **Network interface** selector resolves one IPv4 address at Start. Auto considers active adapters, prefers non-loopback, then sorts by display name and IPv4 text. It cannot infer the intended show network or exclude VPN adapters. With multiple networks, choose the correct address explicitly. Stop and use **Refresh** after an address change. The local preference `/MvrXchange/SelectedInterfaceId` remains address-based. A missing address stays selected and prevents startup until restored or changed.

The listener, outbound TCP source (including LEAVE), advertised A record and multicast interface use the same snapshot. The SRV port comes from the actual listener. UDP multicast reception uses a shared socket with membership on that interface. Linux disables multicast delivery from other memberships where supported. This does not isolate all unicast UDP traffic. On a shared Windows host, verify coexistence with other mDNS responders.

**Discover Now** requests group and base PTR records and observes replies for two seconds in a worker. Missing SRV, TXT or IPv4 records trigger bounded follow-up questions. The counts distinguish new stations and fresh PTR responses for known stations. Cached stations can remain visible without replying. Discovery can retry a failed JOIN early. Existing incoming membership suffices, and explicit LEAVE remains in force. There is no reciprocal JOIN loop.

An incoming TCP peer address alone does not identify a listener. Prefer the exact instance SRV and host A record associated with StationUUID. Never use the incoming ephemeral port. The existing grandMA3 compatibility path tries TCP 42424 only when a port is missing and logs the fallback. Other peers without a listening endpoint remain unavailable for outgoing transfers.

Publication freezes eligible memberships when the local revision enters the inventory. JOIN admission snapshots the inventory under the same lock. Delivery checks current membership and endpoint again. Newly joined stations receive inventory through JOIN. Acknowledgements count positive MVR_COMMIT_RET replies only. A failed or partial announcement leaves the local revision available. File transfer and desktop import are separate subsequent operations.


MVR-xchange TCP Mode is intended for a trusted local network. Access to the listener allows requests for published MVRs. The mDNS group organizes discovery and does not provide authentication. Restrict exposure using the interface selector and operating-system firewall.

The TCP port can stay on **Auto** because the mDNS SRV record advertises the effective port. For repeatable debugging, set a fixed port such as `42424`, restart the service, and allow that port through Windows Firewall for private networks.

After Start, check the log for `MVR-xchange TCP listen`, `MVR-xchange selected interface`, `MVR-xchange advertised A record`, and `MVR_JOIN_RET`. If only a raw TCP connection appears and no `MVR_JOIN` follows, the client connected but did not complete the MVR-xchange handshake.

## Manual interoperability checklist

Run this checklist with Perastage on Windows, Linux and macOS. Pair it with a second Perastage station and repeat the standard publication and import steps with grandMA3 and Peraviz releases that implement MVR-xchange TCP Mode. Record application versions, interface, group, file size and any reconnect behavior.

1. Start both stations in the same group, first with Auto and then with a specific Ethernet or Wi-Fi address. Confirm the advertised A and SRV records, discovery in both directions and successful JOIN inventory. On a multihomed system, verify that TCP is available on the explicitly selected address. On Windows, allow inbound traffic on the intended private network.
2. Publish and request a small MVR in both directions. Repeat with a large real project. Compare file size, fixture identities, transforms, hierarchy and embedded resources. Confirm that existing stations receive one COMMIT and a newly joining peer sees the revision in its JOIN inventory.
3. Open and merge a remote revision, then save and reopen the PSTG. Also cancel an import and confirm the active project and selection remain intact.
4. Let a persistent peer sit idle for two minutes and request a revision after it reconnects. Confirm that another station can still exchange a revision, including during simultaneous requests.
5. Interrupt a large download by stopping the publishing station. Verify that the receiver reports a failed request and keeps the current project. Restart the service, publish again, discover it again, and request a complete revision.
6. Stop during a download, then close during discovery. Confirm that no stale import opens. Check for one canonical LEAVE per reachable membership within the departure budget, including incoming-only membership with a resolved endpoint. Verify the listener closes and the DNS-SD advertisement disappears. Repeat Start/Stop and close the dialog with a connected peer. Repeat a same-machine exchange using explicit loopback.

## Interoperability evidence

The [MVR specification](https://github.com/mvrdevelopment/spec/blob/098d379/mvr-spec.md) describes the group service, PTR, SRV, TXT and address records and JOIN on discovery. [BlenderDMX](https://github.com/open-stage/blender-dmx/blob/3f1cd94/mvrxchange/mvrx_message.py) also builds an array for request sources. [libMVRgdtf issue 46](https://github.com/mvrdevelopment/libMVRgdtf/issues/46) reports asymmetric Windows discovery in the opposite direction with an earlier grandMA3 version. It does not establish a shared cause.

Repeat the checklist with two Perastage stations, grandMA3 2.5.1.1 and BlenderDMX where available. Try each cold startup order on one Windows host and separate computers, with Ethernet and Wi-Fi active. Publish three distinct revisions per direction without reconnecting. Check immediate inventory, each file download, import and embedded GDTFs. Then test LEAVE, a new JOIN, dialog close/reopen, restart and a missing saved IP. Record exact versions, addresses, listening ports and membership direction.

Enable **Trace discovery** temporarily. It records counts and up to 16 resolved records per pass. The dialog replays MVR-xchange entries from the last 256 application log lines. The diagnostic report includes a recent log tail. Save the application log before rotation. Closing the dialog stops the service and cancels outstanding transfers.

For an authorized capture on the selected interface, start before either application. Use Wireshark display filter `udp.port == 5353 || tcp.port == 42424 || tcp.port == 54755` with both actual listener ports substituted. Compare cold failure and successful retry for the same station. Check PTR owner and target, SRV target and port, TXT UUID, A, TTL, source address, JOIN direction and reply. Compare the first COMMIT and REQUEST with their responses, FIN/RST and elapsed times. If there is no remote PTR response on the wire, investigate the peer advertisement and interface before blaming the parser. Captures may contain complete scene files. Share only redacted metadata.

## Troubleshooting

- **Windows Firewall prompt appears:** Allow Perastage on the intended private network so grandMA3 can connect to the TCP listener.
- **Service is not visible:** Check that the dialog reports the `mdns` backend, matching group name, matching selected interface, and no disabled-backend error. Also check for `MVR-xchange discovered station` logs; if grandMA3 shows only its own service, active discovery did not resolve Perastage or the selected group/interface does not match.
- **Wrong interface:** Make sure grandMA3 is watching the same Ethernet/Wi-Fi or loopback interface selected in Perastage, and that the logged advertised A record matches that interface.
- **Loopback vs LAN:** A loopback advertisement is not visible to another computer. Use loopback only for same-machine tests and a real LAN interface for cross-device testing.
- **No published files:** Start the service and click **Publish Current MVR** before requesting a file. Empty `FileUUID` requests return the latest published revision when one exists; if no revision exists, Perastage returns an error instead of exporting from the network thread. Literal placeholder values such as `latest` are not treated as a standard FileUUID request.
- **Incoming join but no visible station:** Check whether the log also shows an outgoing `MVR_JOIN`, a `MVR_JOIN_RET OK=true`, different station UUIDs, the same group name, and a matching interface. If only an incoming `MVR_JOIN` is visible, Perastage can answer the client but may not yet have a resolved endpoint for the reverse join.

## Settings

Perastage persists the station name, group name, station UUID, and optional port. The default station name is `Perastage`, the default group name is `Default`, and the station UUID is generated once when no saved UUID exists.

## Limitations

The dialog serializes actions and drains log messages and finished jobs on its owner timer. The canonical exporter still reads the live scene on that thread, so preparing a large revision can briefly occupy the dialog. Reconciliation, announcements, requests, staging and shutdown run on owned workers. The received payload reservation and workspace survive the GUI import choice. A changed project epoch or pending stop invalidates a queued import.

Stop and close cancel normal transactions and quiesce discovery and TCP workers. A separate client attempts one LEAVE per distinct joined remote StationUUID with a resolved endpoint, in either direction. Acknowledgements use the existing LEAVE_RET validation. Each attempt gets at most 250 ms within a shared one-second departure window. Local teardown and mDNS shutdown take additional time. Unreachable peers, missing endpoints and a depleted budget can prevent delivery. A failed notification never forces a JOIN or a retry.

- TCP Mode publisher/server only.
- Manual publishing only; scene edits and saves do not publish automatically.
- WebSocket Mode is not implemented.
- Object-level live synchronization is not implemented.
- Builds configured with `PERASTAGE_ENABLE_MVR_XCHANGE_MDNS=OFF` cannot advertise through mDNS and must report that discovery is unavailable.
