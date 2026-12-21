"""Create the LAN bridge identity and matching ignored firmware settings."""
import argparse
from datetime import datetime, timedelta, timezone
import ipaddress
import json
from pathlib import Path
import secrets

from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.x509.oid import ExtendedKeyUsageOID, NameOID


def subject(name):
    return x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, name)])


def certificate(name, public_key, issuer, now):
    return (x509.CertificateBuilder().subject_name(name).issuer_name(issuer)
            .public_key(public_key).serial_number(x509.random_serial_number())
            .not_valid_before(now - timedelta(days=1)).not_valid_after(now + timedelta(days=1095)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('host', type=ipaddress.IPv4Address)
    parser.add_argument('--port', type=int, default=9443)
    args = parser.parse_args()
    if not args.host.is_private or args.host.is_unspecified or not 1024 <= args.port <= 65535:
        parser.error('Use a private LAN IP and a port from 1024 to 65535.')

    root = Path(__file__).resolve().parents[2]
    data = root / 'build-ring'
    header = root / 'include/RingSecrets.h'
    data.mkdir(mode=0o700, exist_ok=True)
    config = data / 'bridge.json'
    ca_pem = data / 'ca.pem'
    if config.exists():
        existing = json.loads(config.read_text(encoding='utf-8'))
        if existing['host'] != str(args.host) or existing['port'] != args.port:
            parser.error('Bridge identity already exists at a different address. Preserve it before provisioning a new address.')
        token = existing['accessToken']
    else:
        now = datetime.now(timezone.utc)
        ca_key = ec.generate_private_key(ec.SECP256R1())
        ca_name = subject('Petey Ring bridge CA')
        ca = (certificate(ca_name, ca_key.public_key(), ca_name, now)
              .add_extension(x509.BasicConstraints(ca=True, path_length=0), critical=True)
              .sign(ca_key, hashes.SHA256()))
        key = ec.generate_private_key(ec.SECP256R1())
        name = 'petey-ring.local'
        cert = (certificate(subject(name), key.public_key(), ca_name, now)
                .add_extension(x509.BasicConstraints(ca=False, path_length=None), critical=True)
                .add_extension(x509.SubjectAlternativeName([x509.DNSName(name), x509.IPAddress(args.host)]), critical=False)
                .add_extension(x509.ExtendedKeyUsage([ExtendedKeyUsageOID.SERVER_AUTH]), critical=False)
                .sign(ca_key, hashes.SHA256()))
        ca_pem.write_bytes(ca.public_bytes(serialization.Encoding.PEM))
        (data / 'cert.pem').write_bytes(cert.public_bytes(serialization.Encoding.PEM))
        (data / 'key.pem').write_bytes(key.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8,
                                                        serialization.NoEncryption()))
        token = secrets.token_hex(32)
        config.write_text(json.dumps({'host': str(args.host), 'port': args.port, 'accessToken': token}), encoding='utf-8')
    header.write_text(f'#pragma once\n#define PETEY_RING_URL "https://{args.host}:{args.port}"\n'
                      f'#define PETEY_RING_TOKEN "{token}"\n#define PETEY_RING_CA \\\n'
                      + ' \\\n'.join(json.dumps(line) for line in ca_pem.read_text(encoding='ascii').splitlines(keepends=True))
                      + '\n', encoding='ascii')
    print(f'Ring bridge ready for pairing at https://{args.host}:{args.port}')


if __name__ == '__main__':
    main()
