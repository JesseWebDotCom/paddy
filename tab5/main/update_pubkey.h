/* The public key that signed Tab5 updates are checked against (ECDSA P-256, PEM). Empty until the signing key exists; then the
 * publisher (tools/publish-firmware.sh, key in the Mac keychain) signs "paddy-tab5|<version>|<size>|<sha256>" and the Tab5
 * checks the manifest's "sig" (hex DER) here. Today a bad or missing signature is only logged and reported in the boot report
 * ("update_sig"), so a signing mistake can never lock a Tab5 out of updates; enforcing it is one flag in ota.c. */
#pragma once
static const char UPDATE_PUBKEY_PEM[] = "";
