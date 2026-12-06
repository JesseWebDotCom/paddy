/* The public key that signed Tab5 updates are checked against (ECDSA P-256, PEM). The private half lives only in the Mac login
 * keychain (item "paddy-tab5-signing-key", account "paddy-ota"); tools/publish-firmware.sh signs "paddy-tab5|<version>|<size>|<sha256>"
 * with it and the Tab5 checks the manifest's "sig" (hex DER) against this key. A bad or missing signature is only logged and reported
 * in the boot report ("update_sig") until ENFORCE_UPDATE_SIGNATURE is switched on in ota.c. Rotating the key: see TAB5.md,
 * "Update signing key". */
#pragma once
static const char UPDATE_PUBKEY_PEM[] =
    "-----BEGIN PUBLIC KEY-----\n"
    "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAERROoetFHh9cH8I+uHyzDakgCBeku\n"
    "RIFH5mUghLNboGJQ7NkxC5whwuLfPrS8l+t/bsLNO1PLVIDFpJjboQbatA==\n"
    "-----END PUBLIC KEY-----\n";
