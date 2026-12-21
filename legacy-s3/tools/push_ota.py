"""Push firmware to Petey over Wi-Fi from a chosen source address.

espota binds only its TCP listener to --host_ip. Its UDP invitation follows the
workstation's route table, and the board takes its return address from whichever
interface that invitation happened to leave by. On a dual-homed machine the two
can disagree, and then the board dials an address that does not lead back here
and times out. That failure is indistinguishable from a firewall drop, which is
exactly how it was misdiagnosed on 2026-09-14: this workstation has Ethernet and
Wi-Fi on two different physical networks that both use 192.168.1.0/24, and the
board is only on the Wi-Fi one.

Binding the UDP sockets as well makes the address the board captures the same
address that actually reaches this machine. Everything else is espota's own
protocol, loaded from the installed framework rather than reimplemented here.
"""
from pathlib import Path
import argparse
import importlib.util
import os
import socket
import sys


def load_espota(explicit):
    candidates = []
    if explicit:
        candidates.append(Path(explicit))
    core = os.environ.get('PLATFORMIO_CORE_DIR', 'C:/pio/petey')
    candidates += sorted(Path(core).glob('packages/framework-arduinoespressif32*/tools/espota.py'))
    candidates += sorted(Path.home().glob('.platformio/packages/framework-arduinoespressif32*/tools/espota.py'))
    for path in candidates:
        if path.is_file():
            spec = importlib.util.spec_from_file_location('espota', path)
            module = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(module)
            return module, path
    raise SystemExit('Could not find espota.py; pass --espota with its path.')


def bind_udp_to(source):
    """Make every new IPv4 UDP socket leave by `source`.

    espota creates its UDP sockets in two places and binds neither. Rather than
    edit a vendored framework file that the next platform update would replace,
    the socket factory itself is what gets replaced, and only for UDP: the TCP
    listener still binds itself exactly as espota intends.
    """
    original = socket.socket

    class SourceBoundSocket(original):
        def __init__(self, family=socket.AF_INET, type=socket.SOCK_STREAM, proto=0, fileno=None):
            super().__init__(family, type, proto, fileno)
            if family == socket.AF_INET and type == socket.SOCK_DGRAM and fileno is None:
                self.bind((source, 0))

    socket.socket = SourceBoundSocket
    return original


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--address', required=True, help="Petey's address or petey.local")
    parser.add_argument('--image', required=True, help='firmware.bin to send')
    parser.add_argument('--password', required=True, help='PETEY_OTA_PASSWORD')
    parser.add_argument('--source', help="this machine's address on Petey's network; required when dual-homed")
    parser.add_argument('--port', type=int, default=3232, help="Petey's update port")
    parser.add_argument('--host-port', type=int, default=45000, help='port Petey connects back to')
    parser.add_argument('--espota', help='path to espota.py')
    parser.add_argument('--timeout', type=int, default=10, help='seconds to wait for Petey')
    args = parser.parse_args()

    if not Path(args.image).is_file():
        raise SystemExit(f'No such image: {args.image}')

    espota, path = load_espota(args.espota)
    print(f'Using {path}')
    # serve() reads two module globals that only espota's own main() sets.
    espota.TIMEOUT = args.timeout
    espota.PROGRESS = True
    source = args.source or '0.0.0.0'
    if args.source:
        bind_udp_to(args.source)
        print(f'Invitation and image both leave from {args.source}.')
    else:
        print('No --source given; the invitation follows the route table. On a '
              'dual-homed machine that may teach Petey the wrong return address.')

    return espota.serve(args.address, source, args.port, args.host_port,
                        args.password, False, args.image, espota.FLASH)


if __name__ == '__main__':
    sys.exit(main())
