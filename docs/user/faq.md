# FAQ

## Is Perastage a real-time DMX visualizer?

No. It focuses on scene editing, MVR review and technical documentation. See the [Feature Overview](features.md).

## What is the difference between PSTG and MVR?

PSTG preserves Perastage project context, layouts and project symbols for continued editing. MVR exchanges scene data with other applications. See [Opening MVR Files](opening-mvr-files.md).

## Which desktop platforms are supported?

Windows, macOS and Linux. See [Installation](installation.md) and the packages available for your release.

## Can Perastage import and export MVR?

Yes, including opening a new project or merging into the current project. See [Opening MVR Files](opening-mvr-files.md).

## What is the MVR / GDTF Inspector? Is it read-only?

It browses project snapshots or external packages, definitions, resources and diagnostics without modifying the project or file. See [Inspector](inspector.md).

## Can Perastage download GDTFs?

Yes, through **Tools → Download GDTF**, with a GDTF Share account and network access. See [GDTF Download](gdtf-download.md).

## Can I browse the cached GDTF catalog offline?

Yes, if a usable cache already exists. Downloading still requires online authentication. See [cached browsing](gdtf-download.md#cached-and-offline-browsing).

## Are layouts and PDF supported?

Yes. Compose printable pages and export the selected layout with **File → Print Layout...**. See [Layouts and PDF](layouts.md).

## Where are logs? How do I report a useful problem?

Use **Help → Open Logs Folder** and **Help → Export Diagnostic Report...**. Include reproduction steps and review files before sharing. See [Troubleshooting](troubleshooting.md#logs-and-diagnostic-reports).

## Is external automation available?

OSC and MCP integration are experimental local integrations requiring separate setup. See the developer [integration documentation](../developer/index.md) and [MCP adapter](../developer/mcp_adapter.md). For everyday embedded commands, see [Shortcuts and Command Bar](shortcuts-and-command-bar.md).

Standalone packages include MCP. Enable access under Preferences → Interface → External Control for this session and copy the configuration. Try `discover_capabilities` first. Live commands require Perastage on `127.0.0.1:49155` by default. Check the port, exit code, JSON diagnostics and stderr on failure. After a timeout, check the scene before repeating an edit. The Microsoft Store alias is experimental. Check App execution aliases in Windows Settings if copying is unavailable.

Offline CLI commands work with live access off. For live MCP, authorize a trusted client for the current project. Start with read-only access and grant editing and catalog access separately.

## How do I exchange MVR files on a local network?

Use MVR-xchange only on a trusted network. Anyone who can reach the TCP service can request published files without signing in. Auto chooses one active IPv4 address. With Ethernet and Wi-Fi enabled, select the show network explicitly. Stop and use Refresh to update the list. An unavailable saved address prevents startup. Stopping clears the publication history, so publish again after restarting.

On a trusted network, open **File → MVR-xchange...** on both stations. Choose the interface connected to the same network and use the same group. Click **Start**, then **Discover Now**. Allow two seconds for replies. Check **Trace discovery** and the application log if a station is missing. A notification acknowledgement confirms the announcement only. The receiver still needs to request and import the file. A failed announcement leaves the local publication available. Publish on one station and request the advertised file on the other. Preparing the export may briefly pause the interface. **Stop** or closing the dialog cancels pending transfers. Check the log and firewall, restart and request again if needed.
