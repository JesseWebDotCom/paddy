#!/usr/bin/env bash
# Installs the Paddy server as a service on Linux (systemd). Run it as root.
#
#   curl -fsSL https://github.com/JesseWebDotCom/paddy/releases/latest/download/install.sh | sudo bash
#   sudo bash install.sh --binary ./paddy-linux-arm64
#   sudo bash install.sh --url https://example.com/paddy-linux-arm64 --sha256 <hash>
#   sudo bash install.sh --uninstall
#
# It asks for your printer's address, serial number and access code. To skip
# the questions, set PADDY_PRINTER_IP, PADDY_SERIAL and PADDY_ACCESS_CODE first
# (the access code is never taken as a command-line option, so it does not show
# up in the process list).
#
# Safe to run again: it keeps an existing settings file and your PIN.
# A separate data volume goes at /var/lib/private/paddy (the service uses systemd's state folder, and /var/lib/paddy is a link to it);
# remove the lost+found folder an ext4 volume starts with, or the service stops with status 238.
# --dry-run shows what it would do and changes nothing.
# --root DIR installs into DIR instead of / (for testing; no service is started).
set -euo pipefail

BINARY="" URL="" SHA="" ROOT="" DRY=0 UNINSTALL=0 NAME="" MODEL=""
while [ $# -gt 0 ]; do
  case "$1" in
    --binary) BINARY="$2"; shift 2 ;;
    --url) URL="$2"; shift 2 ;;
    --sha256) SHA="$2"; shift 2 ;;
    --root) ROOT="${2%/}"; shift 2 ;;
    --name) NAME="$2"; shift 2 ;;
    --model) MODEL="$2"; shift 2 ;;
    --dry-run) DRY=1; shift ;;
    --uninstall) UNINSTALL=1; shift ;;
    -h|--help) sed -n '2,18p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) echo "Unknown option: $1. Run with --help." >&2; exit 2 ;;
  esac
done

BIN="$ROOT/usr/local/bin/paddy"
ENVF="$ROOT/etc/paddy.env"
UNIT="$ROOT/etc/systemd/system/paddy.service"
say() { printf '%s\n' "$*"; }
act() { if [ "$DRY" = 1 ]; then say "  [dry run] $*"; else eval "$*"; fi; }

if [ "$UNINSTALL" = 1 ]; then
  say "Removing the Paddy service and program."
  act "systemctl disable --now paddy 2>/dev/null || true"
  act "rm -f '$UNIT' '$BIN'"
  act "systemctl daemon-reload 2>/dev/null || true"
  say "Kept: $ENVF (your printer settings) and /var/lib/paddy (your PIN and signed-in screens). Delete them to remove everything."
  exit 0
fi

if [ -z "$ROOT" ] && [ "$DRY" = 0 ]; then
  [ "$(id -u)" = 0 ] || { say "Run this as root, for example: sudo bash install.sh ..." >&2; exit 1; }
  command -v systemctl >/dev/null || { say "This installer needs systemd. On another system, run the paddy file by hand or use Docker." >&2; exit 1; }
fi

# 1. The program
case "$(uname -m)" in
  aarch64|arm64) ARCH=arm64 ;;
  armv7l|armv6l) ARCH=armv7 ;;
  x86_64|amd64) ARCH=amd64 ;;
  *) say "Unsupported processor: $(uname -m)." >&2; exit 1 ;;
esac
TMP="$(mktemp)"; trap 'rm -f "$TMP"' EXIT
if [ -n "$BINARY" ]; then
  [ -f "$BINARY" ] || { say "No such file: $BINARY" >&2; exit 1; }
  cp "$BINARY" "$TMP"
elif [ -n "$URL" ]; then
  say "Downloading $URL"
  if [ "$DRY" = 1 ]; then say "  [dry run] download"; else curl -fsSL "$URL" -o "$TMP"; fi
else
  # No file given: take the newest release from GitHub and check it against the checksum list published beside it.
  BASE="${PADDY_RELEASE_BASE:-https://github.com/JesseWebDotCom/paddy/releases/latest/download}"
  command -v curl >/dev/null 2>&1 || { say "This installer needs curl to download Paddy. Install it (apt-get install curl) or pass --binary FILE." >&2; exit 1; }
  say "Downloading paddy-linux-$ARCH from $BASE"
  if [ "$DRY" = 1 ]; then
    say "  [dry run] download and check the checksum"
  else
    curl -fsSL "$BASE/paddy-linux-$ARCH" -o "$TMP" || { say "Could not download Paddy. Check this machine's internet connection, or pass --binary FILE." >&2; exit 1; }
    SUMS="$(curl -fsSL "$BASE/SHA256SUMS")" || { say "Could not download the checksum list, so nothing was installed." >&2; exit 1; }
    SHA="$(printf '%s\n' "$SUMS" | awk -v f="paddy-linux-$ARCH" '$2 == f {print $1}')"
    [ -n "$SHA" ] || { say "The checksum list has no entry for paddy-linux-$ARCH. Nothing was installed." >&2; exit 1; }
  fi
fi
if [ -n "$SHA" ] && [ "$DRY" = 0 ]; then
  if command -v sha256sum >/dev/null 2>&1; then GOT="$(sha256sum "$TMP" | cut -d' ' -f1)"; else GOT="$(shasum -a 256 "$TMP" | cut -d' ' -f1)"; fi
  [ "$GOT" = "$SHA" ] || { say "The file's checksum does not match. Not installing." >&2; exit 1; }
  say "Checksum matches."
fi
say "Installing the program to $BIN"
act "mkdir -p '$(dirname "$BIN")' && install -m 0755 '$TMP' '$BIN'"

# 2. Settings (kept if they already exist)
if [ -f "$ENVF" ]; then
  say "Keeping your existing settings in $ENVF"
else
  IP="${PADDY_PRINTER_IP:-}"; SER="${PADDY_SERIAL:-}"; CODE="${PADDY_ACCESS_CODE:-}"
  # Ask on the keyboard even when this script was piped in (curl ... | bash): read from the terminal, not from the pipe.
  TTYIN=""
  if [ -t 0 ]; then TTYIN=/dev/stdin; elif [ -r /dev/tty ] && (: </dev/tty) 2>/dev/null; then TTYIN=/dev/tty; fi
  if [ -n "$TTYIN" ]; then
    [ -n "$IP" ] || read -r -p "Printer IP address (for example 192.0.2.40): " IP <"$TTYIN"
    [ -n "$SER" ] || read -r -p "Printer serial number: " SER <"$TTYIN"
    [ -n "$CODE" ] || { read -r -s -p "Printer access code (hidden): " CODE <"$TTYIN"; echo; }
  fi
  if [ "$DRY" = 0 ] && { [ -z "$IP" ] || [ -z "$SER" ] || [ -z "$CODE" ]; }; then
    say "Missing printer details. Set PADDY_PRINTER_IP, PADDY_SERIAL and PADDY_ACCESS_CODE, or run this in a terminal to be asked." >&2
    exit 1
  fi
  say "Writing $ENVF (readable only by root)"
  if [ "$DRY" = 1 ]; then
    say "  [dry run] write settings for ${IP:-<ip>}"
  else
    mkdir -p "$(dirname "$ENVF")"
    umask 077
    {
      echo "PADDY_PRINTER_IP=$IP"
      echo "PADDY_SERIAL=$SER"
      echo "PADDY_ACCESS_CODE=$CODE"
      echo "PADDY_MODEL=${MODEL:-${PADDY_MODEL:-P1S}}"
      [ -z "$NAME" ] || echo "PADDY_NAME=$NAME"
      echo "PADDY_LISTEN=:8080"
    } > "$ENVF"
    chmod 600 "$ENVF"
  fi
fi

# 3. The service
say "Writing the service file $UNIT"
if [ "$DRY" = 1 ]; then
  say "  [dry run] write service"
else
  mkdir -p "$(dirname "$UNIT")"
  cat > "$UNIT" <<'UNITEOF'
[Unit]
Description=Paddy, a touch screen for Bambu Lab printers
After=network-online.target
Wants=network-online.target

[Service]
EnvironmentFile=/etc/paddy.env
ExecStart=/usr/local/bin/paddy
Restart=always
RestartSec=5
DynamicUser=yes
StateDirectory=paddy
Environment=PADDY_DATA=/var/lib/paddy
NoNewPrivileges=yes
ProtectSystem=strict
ProtectHome=yes
PrivateTmp=yes
PrivateDevices=yes
ProtectKernelTunables=yes
ProtectKernelModules=yes
ProtectControlGroups=yes
RestrictNamespaces=yes
RestrictSUIDSGID=yes
LockPersonality=yes
RestrictAddressFamilies=AF_INET AF_INET6 AF_UNIX AF_NETLINK
SystemCallFilter=@system-service
SystemCallArchitectures=native

[Install]
WantedBy=multi-user.target
UNITEOF
  chmod 644 "$UNIT"
fi

if [ -n "$ROOT" ] || [ "$DRY" = 1 ]; then
  say "Done (no service started: staging or dry run)."
  exit 0
fi

# 4. Start it and say how to open it
systemctl daemon-reload
systemctl enable --now paddy
say "Starting Paddy..."
for _ in $(seq 1 20); do
  # a bare Debian container has no curl: fall back to bash's own network access
  if command -v curl >/dev/null 2>&1; then
    curl -fsS http://127.0.0.1:8080/healthz >/dev/null 2>&1 && { OK=1; break; }
  elif (exec 3<>/dev/tcp/127.0.0.1/8080) 2>/dev/null; then OK=1; break; fi
  sleep 1
done
[ "${OK:-0}" = 1 ] || { say "Paddy did not answer in 20 seconds. See why with: journalctl -u paddy -n 30" >&2; exit 1; }
PIN=""
for _ in $(seq 1 10); do
  PIN="$(cat /var/lib/paddy/pin 2>/dev/null || true)"; [ -n "$PIN" ] && break; sleep 1
done
say ""
say "Paddy is running."
for a in $(hostname -I 2>/dev/null); do say "  Open  http://$a:8080"; done
say "  PIN   ${PIN:-(see /var/lib/paddy/pin)}"
say "Each screen types the PIN once. See the Security page in the docs to use https or Tailscale."
