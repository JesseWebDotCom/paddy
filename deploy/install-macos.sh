#!/usr/bin/env bash
# Installs the Paddy server on a Mac as a background program that starts when you log in (launchd). No sudo needed.
#
#   curl -fsSL https://github.com/JesseWebDotCom/paddy/releases/latest/download/install-macos.sh | bash
#   bash install-macos.sh --binary ./paddy-darwin-arm64
#   bash install-macos.sh --uninstall
#
# It asks for your printer's address, serial number and access code. To skip the questions, set
# PADDY_PRINTER_IP, PADDY_SERIAL and PADDY_ACCESS_CODE first (the access code is never a command-line option).
# Safe to run again: it keeps your settings and your PIN. --dry-run shows what it would do and changes nothing.
# --root DIR installs into DIR instead of your home folder (for testing; nothing is started).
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
    -h|--help) sed -n '2,10p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) echo "Unknown option: $1. Run with --help." >&2; exit 2 ;;
  esac
done

H="${ROOT:-$HOME}"
BIN="$H/.local/bin/paddy"
CONF="$H/.config/paddy"
ENVF="$CONF/paddy.env"
DATA="$H/Library/Application Support/paddy"
PLIST="$H/Library/LaunchAgents/com.paddy.server.plist"
LABEL="com.paddy.server"
say() { printf '%s\n' "$*"; }
act() { if [ "$DRY" = 1 ]; then say "  [dry run] $*"; else eval "$*"; fi; }

if [ "$UNINSTALL" = 1 ]; then
  say "Removing the Paddy background program."
  act "launchctl bootout gui/$(id -u)/$LABEL 2>/dev/null || true"
  act "rm -f '$PLIST' '$BIN'"
  say "Kept: $ENVF (your printer settings) and '$DATA' (your PIN and signed-in screens). Delete them to remove everything."
  exit 0
fi

case "$(uname -m)" in
  arm64|aarch64) ARCH=arm64 ;;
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
  BASE="${PADDY_RELEASE_BASE:-https://github.com/JesseWebDotCom/paddy/releases/latest/download}"
  say "Downloading paddy-darwin-$ARCH from $BASE"
  if [ "$DRY" = 1 ]; then
    say "  [dry run] download and check the checksum"
  else
    curl -fsSL "$BASE/paddy-darwin-$ARCH" -o "$TMP" || { say "Could not download Paddy. Check your internet connection, or pass --binary FILE." >&2; exit 1; }
    SUMS="$(curl -fsSL "$BASE/SHA256SUMS")" || { say "Could not download the checksum list, so nothing was installed." >&2; exit 1; }
    SHA="$(printf '%s\n' "$SUMS" | awk -v f="paddy-darwin-$ARCH" '$2 == f {print $1}')"
    [ -n "$SHA" ] || { say "The checksum list has no entry for paddy-darwin-$ARCH. Nothing was installed." >&2; exit 1; }
  fi
fi
if [ -n "$SHA" ] && [ "$DRY" = 0 ]; then
  GOT="$(shasum -a 256 "$TMP" | cut -d' ' -f1)"
  [ "$GOT" = "$SHA" ] || { say "The file's checksum does not match. Not installing." >&2; exit 1; }
  say "Checksum matches."
fi
say "Installing the program to $BIN"
act "mkdir -p '$(dirname "$BIN")' && install -m 0755 '$TMP' '$BIN'"
# macOS blocks programs it has not seen before when they come from a browser download; a curl download is not flagged.
act "xattr -d com.apple.quarantine '$BIN' 2>/dev/null || true"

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
  say "Writing $ENVF (readable only by you)"
  if [ "$DRY" = 1 ]; then
    say "  [dry run] write settings for ${IP:-<ip>}"
  else
    mkdir -p "$CONF"
    umask 077
    {
      echo "PADDY_PRINTER_IP=$IP"
      echo "PADDY_SERIAL=$SER"
      echo "PADDY_ACCESS_CODE=$CODE"
      echo "PADDY_MODEL=${MODEL:-${PADDY_MODEL:-P1S}}"
      [ -z "$NAME" ] || echo "PADDY_NAME=$NAME"
      echo "PADDY_LISTEN=:8080"
      echo "PADDY_DATA=$DATA"
    } > "$ENVF"
    chmod 600 "$ENVF"
  fi
fi

say "Writing the launch file $PLIST"
if [ "$DRY" = 1 ]; then
  say "  [dry run] write launch file"
else
  mkdir -p "$(dirname "$PLIST")" "$DATA"
  cat > "$PLIST" <<PLISTEOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>Label</key><string>$LABEL</string>
<key>ProgramArguments</key><array><string>/bin/sh</string><string>-c</string><string>set -a; . "$ENVF"; exec "$BIN"</string></array>
<key>RunAtLoad</key><true/>
<key>KeepAlive</key><true/>
<key>StandardOutPath</key><string>$DATA/paddy.log</string>
<key>StandardErrorPath</key><string>$DATA/paddy.log</string>
</dict></plist>
PLISTEOF
  chmod 644 "$PLIST"
fi

if [ -n "$ROOT" ] || [ "$DRY" = 1 ]; then
  say "Done (nothing started: staging or dry run)."
  exit 0
fi

launchctl bootout "gui/$(id -u)/$LABEL" 2>/dev/null || true
launchctl bootstrap "gui/$(id -u)" "$PLIST"
say "Starting Paddy..."
for _ in $(seq 1 20); do
  if curl -fsS http://127.0.0.1:8080/healthz >/dev/null 2>&1; then OK=1; break; fi
  sleep 1
done
[ "${OK:-0}" = 1 ] || { say "Paddy did not answer in 20 seconds. See why with: tail -n 30 '$DATA/paddy.log'" >&2; exit 1; }
PIN="$(cat "$DATA/pin" 2>/dev/null || true)"
say ""
say "Paddy is running."
for a in $(ipconfig getifaddr en0 2>/dev/null) $(ipconfig getifaddr en1 2>/dev/null); do say "  Open  http://$a:8080"; done
say "  Or    http://localhost:8080"
say "  PIN   ${PIN:-(see $DATA/pin)}"
say "Each screen types the PIN once. Paddy starts again each time you log in."
