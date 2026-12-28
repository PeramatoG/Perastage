#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
transport="$root/mvr/xchange"
client="$transport/mvr_xchange_tcp_client.cpp"
server="$transport/mvr_xchange_tcp_server.cpp"

if rg -n '\b(send|recv|select|EncodePacket|DecodePacket)\(' "$client" "$server"; then
  echo "TCP handlers must use the shared socket and framing transport." >&2
  exit 1
fi

rg -q --fixed-strings 'BindSourceIpv4(candidate, source_)' "$client"
if rg -n '\b(bind|connect)\(' "$client"; then
  echo "Outbound TCP must bind and connect through the transport." >&2
  exit 1
fi
rg -q --fixed-strings 'ReceiveFramedMessage(fd, false,' "$server"
rg -q --fixed-strings 'ReceiveFramedMessage(fd, true,' "$client"
rg -q --fixed-strings 'StageReceivedMvr(' "$root/gui/mvrxchange/mvr_xchange_dialog.cpp"
rg -q --fixed-strings 'ImportMvrWithUserChoice(utf8Path)' "$root/gui/mvrxchange/mvr_xchange_dialog.cpp"
