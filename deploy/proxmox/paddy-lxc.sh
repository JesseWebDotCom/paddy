#!/usr/bin/env bash
# Creates a small Debian container on a Proxmox VE host and installs Paddy in it.
# Run it as root in the Proxmox shell (Datacenter > your node > Shell):
#
#   bash -c "$(curl -fsSL https://github.com/JesseWebDotCom/paddy/releases/latest/download/paddy-lxc.sh)"
#
# It asks for your printer's address, serial number and access code, then prints the address to open and the PIN.
# Change the defaults by setting these first (all optional):
#   CTID=120 PADDY_HOSTNAME=paddy CORES=1 RAM=256 DISK=2 BRIDGE=vmbr0 STORAGE=local-lvm TEMPLATE_STORAGE=local
#   PADDY_PRINTER_IP, PADDY_SERIAL, PADDY_ACCESS_CODE   skip the questions
#   PADDY_MODEL=P1S  PADDY_NAME="Workshop"
#   PADDY_LOCAL_DIST=/root/dist   use a dist/ folder from 'make release' instead of downloading (for testing)
#   PADDY_RELEASE_BASE=URL        download from another place
# Safe to read first: nothing changes until you answer the questions. Remove it later with: pct stop CTID && pct destroy CTID
set -euo pipefail
export LC_ALL=C LANG=C # the host's language setting would only make the container print locale warnings

say() { printf '%s\n' "$*"; }
die() { printf '%s\n' "$*" >&2; exit 1; }

command -v pct >/dev/null || die "This script runs on a Proxmox VE host. Open the Proxmox shell and run it there."
[ "$(id -u)" = 0 ] || die "Run this as root."

CTID="${CTID:-$(pvesh get /cluster/nextid)}"
HOSTNAME="${HOSTNAME_OVERRIDE:-${PADDY_HOSTNAME:-paddy}}"
CORES="${CORES:-1}"
RAM="${RAM:-256}"
DISK="${DISK:-2}"
BRIDGE="${BRIDGE:-vmbr0}"
STORAGE="${STORAGE:-local-lvm}"
TEMPLATE_STORAGE="${TEMPLATE_STORAGE:-local}"
BASE="${PADDY_RELEASE_BASE:-https://github.com/JesseWebDotCom/paddy/releases/latest/download}"

pct status "$CTID" >/dev/null 2>&1 && die "Container $CTID already exists. Pick another with CTID=NUMBER."

IP="${PADDY_PRINTER_IP:-}"; SER="${PADDY_SERIAL:-}"; CODE="${PADDY_ACCESS_CODE:-}"
if [ -t 0 ]; then
  [ -n "$IP" ] || read -r -p "Printer IP address (for example 192.0.2.40): " IP
  [ -n "$SER" ] || read -r -p "Printer serial number: " SER
  [ -n "$CODE" ] || { read -r -s -p "Printer access code (hidden): " CODE; echo; }
fi
[ -n "$IP" ] && [ -n "$SER" ] && [ -n "$CODE" ] || die "Missing printer details. Set PADDY_PRINTER_IP, PADDY_SERIAL and PADDY_ACCESS_CODE, or run this in a terminal to be asked."

say "Looking for a Debian 12 template..."
pveam update >/dev/null 2>&1 || true
TEMPLATE="$(pveam list "$TEMPLATE_STORAGE" 2>/dev/null | awk '/debian-12-standard/ {print $1}' | sed 's|.*/||' | sort | tail -1)"
if [ -z "$TEMPLATE" ]; then
  TEMPLATE="$(pveam available --section system | awk '/debian-12-standard/ {print $2}' | sort | tail -1)"
  [ -n "$TEMPLATE" ] || die "Could not find a Debian 12 template. Check the Proxmox node's internet connection."
  say "Downloading $TEMPLATE..."
  pveam download "$TEMPLATE_STORAGE" "$TEMPLATE" >/dev/null
fi

say "Creating container $CTID ($HOSTNAME)..."
pct create "$CTID" "$TEMPLATE_STORAGE:vztmpl/$TEMPLATE" \
  --hostname "$HOSTNAME" --cores "$CORES" --memory "$RAM" --swap 128 \
  --rootfs "$STORAGE:$DISK" --net0 "name=eth0,bridge=$BRIDGE,ip=dhcp" \
  --unprivileged 1 --features nesting=1 --onboot 1 --ostype debian \
  --description "Paddy, a touch screen for Bambu Lab printers" >/dev/null
pct start "$CTID"

say "Waiting for the container's network..."
for _ in $(seq 1 30); do
  if pct exec "$CTID" -- getent hosts deb.debian.org >/dev/null 2>&1; then OK=1; break; fi
  sleep 2
done
[ "${OK:-0}" = 1 ] || die "The container has no network. Check the bridge ($BRIDGE) and that it hands out addresses (DHCP). The container is still there as $CTID."

# The container starts in UTC. Give it the same time zone as this Proxmox host, so the clock on the screens is right at once
# (it can still be changed later in Paddy's Settings).
HOSTTZ="$(timedatectl show -p Timezone --value 2>/dev/null || cat /etc/timezone 2>/dev/null || true)"
if [ -n "$HOSTTZ" ] && [ -e "/usr/share/zoneinfo/$HOSTTZ" ]; then
  pct exec "$CTID" -- bash -c "ln -sf '/usr/share/zoneinfo/$HOSTTZ' /etc/localtime && echo '$HOSTTZ' > /etc/timezone" || true
fi

say "Installing the tools Paddy needs..."
pct exec "$CTID" -- bash -c "apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq curl ca-certificates >/dev/null"

# The settings go in as a file only root can read, so the access code never shows up in a process list.
SETUP="$(mktemp)"; trap 'rm -f "$SETUP"' EXIT
chmod 600 "$SETUP"
{
  echo "export PADDY_PRINTER_IP='$IP'"
  echo "export PADDY_SERIAL='$SER'"
  echo "export PADDY_ACCESS_CODE='$CODE'"
  echo "export PADDY_MODEL='${PADDY_MODEL:-P1S}'"
  [ -z "${PADDY_NAME:-}" ] || echo "export PADDY_NAME='$PADDY_NAME'"
  echo "export PADDY_RELEASE_BASE='$BASE'"
} > "$SETUP"
pct push "$CTID" "$SETUP" /root/paddy-setup.env --perms 600

say "Installing Paddy..."
if [ -n "${PADDY_LOCAL_DIST:-}" ]; then
  case "$(pct exec "$CTID" -- uname -m | tr -d '\r')" in aarch64) A=arm64 ;; *) A=amd64 ;; esac
  pct push "$CTID" "$PADDY_LOCAL_DIST/install.sh" /root/install.sh
  pct push "$CTID" "$PADDY_LOCAL_DIST/paddy-linux-$A" /root/paddy-linux --perms 755
  pct exec "$CTID" -- bash -c ". /root/paddy-setup.env && bash /root/install.sh --binary /root/paddy-linux"
else
  pct exec "$CTID" -- bash -c ". /root/paddy-setup.env && curl -fsSL '$BASE/install.sh' | bash"
fi
pct exec "$CTID" -- bash -c "shred -u /root/paddy-setup.env 2>/dev/null || rm -f /root/paddy-setup.env; rm -f /root/install.sh /root/paddy-linux"

ADDR="$(pct exec "$CTID" -- hostname -I | awk '{print $1}')"
PIN="$(pct exec "$CTID" -- cat /var/lib/paddy/pin 2>/dev/null || true)"
say ""
say "Paddy is running in container $CTID."
say "  Open  http://$ADDR:8080"
say "  PIN   ${PIN:-(see /var/lib/paddy/pin inside the container)}"
say "Each screen types the PIN once. To keep the same address, set a fixed address for the container in Proxmox or on your router."
