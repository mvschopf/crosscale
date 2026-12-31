"""Prints microlink_test_server.h: what the test build uses instead of Tailscale's servers.

usage: server_header.py HOST NOISE_PUBLIC_KEY_HEX CA_PEM
"""

import struct
import sys

from cryptography import x509
from cryptography.hazmat.primitives.serialization import Encoding, PublicFormat

host, public_key, ca_path = sys.argv[1:]
with open(ca_path, "rb") as pem:
    ca = x509.load_pem_x509_certificate(pem.read())
# ESP-IDF 5.5's certificate bundle: a table with the offset of each certificate,
# then its name length, key length, name and key. Here there is one certificate.
name = ca.subject.public_bytes()
key = ca.public_key().public_bytes(Encoding.DER, PublicFormat.SubjectPublicKeyInfo)
bundle = struct.pack("<LHH", 4, len(name), len(key)) + name + key
data = ",".join(str(byte) for byte in bundle)
print(f"""#pragma once
#include <esp_crt_bundle.h>
#include <stdint.h>

#define CONFIG_ML_CTRL_HOST "{host}"
#define CONFIG_ML_CTRL_NOISE_PUBKEY_HEX "{public_key}"

// The relay's certificate is checked against the test network's invented
// authority instead of the public ones. The check itself stays on.
static const uint8_t __attribute__((aligned(4))) TEST_RELAY_CA[] = {{{data}}};
static inline esp_err_t test_relay_attach(void *conf) {{
  esp_err_t result = esp_crt_bundle_set(TEST_RELAY_CA, sizeof(TEST_RELAY_CA));
  return result == ESP_OK ? esp_crt_bundle_attach(conf) : result;
}}
#define esp_crt_bundle_attach test_relay_attach""")
