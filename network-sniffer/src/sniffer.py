"""
Network Sniffer / Packet Analyzer
==================================
Captures, parses, and displays network packets in real time.
Supports Ethernet, IPv4, IPv6, TCP, UDP, ICMP, and ARP.
Requires root/administrator privileges for raw socket access.
"""

import os
import sys
import socket
import struct
import time
import datetime
import threading
import signal
from collections import Counter

try:
    import colorama
    colorama.init()
    HAS_COLOR = True
except ImportError:
    HAS_COLOR = False

# --------------- Protocol Constants ---------------

ETH_P_ALL = 0x0003
ETHERTYPE_IPV4 = 0x0800
ETHERTYPE_IPV6 = 0x86DD
ETHERTYPE_ARP = 0x0806

IPPROTO_TCP = 6
IPPROTO_UDP = 17
IPPROTO_ICMP = 1

# --------------- Utility ---------------

def color(text: str, ansi_code: str) -> str:
    """Wrap text in an ANSI color code if colorama is available."""
    if HAS_COLOR:
        return f"{ansi_code}{text}\033[0m"
    return text

def mac_to_str(mac_bytes: bytes) -> str:
    """Convert 6-byte MAC address to human-readable format."""
    return ":".join(f"{b:02x}" for b in mac_bytes)

def ip_to_str(ip_bytes: bytes) -> str:
    """Convert 4-byte IPv4 address to dotted-decimal string."""
    return ".".join(str(b) for b in ip_bytes)

def hex_dump(data: bytes, max_bytes: int = 64) -> str:
    """Return a hex + ASCII dump of byte data."""
    show = data[:max_bytes]
    parts = []
    for i in range(0, len(show), 16):
        chunk = show[i:i + 16]
        hex_part = " ".join(f"{b:02x}" for b in chunk)
        ascii_part = "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)
        parts.append(f"{i:04x}  {hex_part:<48}  {ascii_part}")
    return "\n".join(parts)

# --------------- Packet Parsers ---------------

def parse_ethernet(data: bytes) -> dict:
    """Parse Ethernet frame header."""
    if len(data) < 14:
        return None
    eth = {
        "dst_mac": mac_to_str(data[:6]),
        "src_mac": mac_to_str(data[6:12]),
        "ethertype": struct.unpack("!H", data[12:14])[0],
        "payload": data[14:],
    }
    return eth

def parse_ipv4(data: bytes) -> dict:
    """Parse IPv4 header."""
    if len(data) < 20:
        return None
    version_ihl = data[0]
    ihl = (version_ihl & 0x0F) * 4
    ip = {
        "version": (version_ihl >> 4) & 0x0F,
        "tos": data[1],
        "total_length": struct.unpack("!H", data[2:4])[0],
        "identification": struct.unpack("!H", data[4:6])[0],
        "flags_fragment": struct.unpack("!H", data[6:8])[0],
        "ttl": data[8],
        "protocol": data[9],
        "header_checksum": struct.unpack("!H", data[10:12])[0],
        "src_ip": ip_to_str(data[12:16]),
        "dst_ip": ip_to_str(data[16:20]),
        "payload": data[ihl:] if ihl < len(data) else b"",
    }
    return ip

def parse_ipv6(data: bytes) -> dict:
    """Parse IPv6 header."""
    if len(data) < 40:
        return None
    ipv6 = {
        "version": (data[0] >> 4) & 0x0F,
        "traffic_class": ((data[0] & 0x0F) << 4) | ((data[1] >> 4) & 0x0F),
        "flow_label": struct.unpack("!I", bytes([data[1] & 0x0F]) + data[2:5])[0],
        "payload_length": struct.unpack("!H", data[4:6])[0],
        "next_header": data[6],
        "hop_limit": data[7],
        "src_ip": ":".join(f"{data[i]:02x}{data[i+1]:02x}" for i in range(8, 24, 2)),
        "dst_ip": ":".join(f"{data[i]:02x}{data[i+1]:02x}" for i in range(24, 40, 2)),
        "payload": data[40:],
    }
    return ipv6

def parse_arp(data: bytes) -> dict:
    """Parse ARP packet."""
    if len(data) < 28:
        return None
    htype = struct.unpack("!H", data[0:2])[0]
    ptype = struct.unpack("!H", data[2:4])[0]
    hlen = data[4]
    plen = data[5]
    oper = struct.unpack("!H", data[6:8])[0]
    arp = {
        "hardware_type": htype,
        "protocol_type": ptype,
        "hardware_len": hlen,
        "protocol_len": plen,
        "operation": "request" if oper == 1 else "reply",
        "sender_mac": mac_to_str(data[8:14]),
        "sender_ip": ip_to_str(data[14:18]),
        "target_mac": mac_to_str(data[18:24]),
        "target_ip": ip_to_str(data[24:28]),
    }
    return arp

def parse_tcp(data: bytes) -> dict:
    """Parse TCP segment header."""
    if len(data) < 20:
        return None
    data_offset = (data[12] >> 4) * 4
    tcp = {
        "src_port": struct.unpack("!H", data[0:2])[0],
        "dst_port": struct.unpack("!H", data[2:4])[0],
        "seq_num": struct.unpack("!I", data[4:8])[0],
        "ack_num": struct.unpack("!I", data[8:12])[0],
        "data_offset": data_offset,
        "flags": {
            "urg": bool(data[13] & 0x20),
            "ack": bool(data[13] & 0x10),
            "psh": bool(data[13] & 0x08),
            "rst": bool(data[13] & 0x04),
            "syn": bool(data[13] & 0x02),
            "fin": bool(data[13] & 0x01),
        },
        "window": struct.unpack("!H", data[14:16])[0],
        "checksum": struct.unpack("!H", data[16:18])[0],
        "urgent_pointer": struct.unpack("!H", data[18:20])[0],
        "payload": data[data_offset:] if data_offset < len(data) else b"",
    }
    return tcp

def parse_udp(data: bytes) -> dict:
    """Parse UDP datagram header."""
    if len(data) < 8:
        return None
    udp = {
        "src_port": struct.unpack("!H", data[0:2])[0],
        "dst_port": struct.unpack("!H", data[2:4])[0],
        "length": struct.unpack("!H", data[4:6])[0],
        "checksum": struct.unpack("!H", data[6:8])[0],
        "payload": data[8:],
    }
    return udp

def parse_icmp(data: bytes) -> dict:
    """Parse ICMP header."""
    if len(data) < 4:
        return None
    icmp = {
        "type": data[0],
        "code": data[1],
        "checksum": struct.unpack("!H", data[2:4])[0],
        "payload": data[4:],
    }
    return icmp

# --------------- Packet Display ---------------

def format_packet(packet: dict) -> str:
    """Format a parsed packet dict into a human-readable string."""
    lines = []
    ts = packet.get("timestamp", "")
    proto = packet.get("protocol", "Unknown")
    length = packet.get("length", 0)

    if proto == "ARP":
        arp = packet["arp"]
        lines.append(f"[{ts}] {color('ARP', '\033[1;35m')} ({length} bytes)")
        lines.append(f"  {arp['operation']}: {arp['sender_ip']} ({arp['sender_mac']}) -> "
                     f"{arp['target_ip']} ({arp['target_mac']})")
        return "\n".join(lines)

    eth = packet.get("ethernet", {})
    src_mac = eth.get("src_mac", "??")
    dst_mac = eth.get("dst_mac", "??")

    if proto in ("TCP", "UDP"):
        trans = packet.get("transport", {})
        src_port = trans.get("src_port", "?")
        dst_port = trans.get("dst_port", "?")
        colors = {"TCP": "\033[1;32m", "UDP": "\033[1;33m", "ICMP": "\033[1;36m", "IPv6": "\033[1;34m"}
        c = colors.get(proto, "\033[1;37m")
        lines.append(f"[{ts}] {color(f'{proto}', c)} {packet['net']['src_ip']}:{src_port} "
                     f"-> {packet['net']['dst_ip']}:{dst_port} ({length} bytes)")
        if proto == "TCP":
            flags = "/".join(k.upper() for k, v in trans.get("flags", {}).items() if v)
            if flags:
                lines.append(f"  Flags: [{flags}]  Seq: {trans['seq_num']}  "
                             f"Ack: {trans['ack_num']}  Win: {trans['window']}")
        lines.append(f"  {src_mac} -> {dst_mac}")
    elif proto == "ICMP":
        icmp = packet.get("transport", {})
        lines.append(f"[{ts}] {color('ICMP', '\033[1;36m')} type={icmp.get('type','?')} "
                     f"code={icmp.get('code','?')} ({length} bytes)")
        lines.append(f"  {packet['net']['src_ip']} -> {packet['net']['dst_ip']}")
    elif proto == "IPv6":
        lines.append(f"[{ts}] {color('IPv6', '\033[1;34m')} ({length} bytes)")
        lines.append(f"  {packet['net']['src_ip']} -> {packet['net']['dst_ip']}")

    return "\n".join(lines)

# --------------- Packet Capture ---------------

class PacketSniffer:
    """
    Captures and analyzes network packets on a specified interface.
    Supports filtering, statistics, and PCAP file export.
    """

    def __init__(self, interface: str = None, bpf_filter: str = "",
                 output_file: str = None, count_only: bool = False):
        self.interface = interface
        self.bpf_filter = bpf_filter.lower() if bpf_filter else ""
        self.output_file = output_file
        self.count_only = count_only
        self.running = True
        self.stats = Counter()
        self.packet_count = 0
        self.pcap_file = None
        self.start_time = time.time()

    def match_filter(self, packet: dict) -> bool:
        """Check if a parsed packet matches the BPF-style filter."""
        if not self.bpf_filter:
            return True
        proto = packet.get("protocol", "").lower()
        net = packet.get("net", {})
        trans = packet.get("transport", {})
        terms = self.bpf_filter.split()
        for term in terms:
            if term in ("tcp", "udp", "icmp", "arp", "ipv6"):
                if term.upper() != proto:
                    return False
            elif term.startswith("port"):
                try:
                    port = int(terms[terms.index(term) + 1]) if terms.index(term) + 1 < len(terms) else -1
                except (ValueError, IndexError):
                    continue
                if trans.get("src_port") != port and trans.get("dst_port") != port:
                    return False
            elif term.startswith("host"):
                try:
                    host = terms[terms.index(term) + 1] if terms.index(term) + 1 < len(terms) else ""
                except IndexError:
                    continue
                if net.get("src_ip") != host and net.get("dst_ip") != host:
                    return False
        return True

    def process_packet(self, data: bytes) -> dict:
        """Parse raw packet bytes into a structured dict."""
        now = datetime.datetime.now()
        ts = now.strftime("%H:%M:%S.%f")[:-3]
        packet = {
            "timestamp": ts,
            "length": len(data),
            "protocol": "Unknown",
        }
        eth = parse_ethernet(data)
        if eth is None:
            return packet
        packet["ethernet"] = eth
        payload = eth["payload"]
        etype = eth["ethertype"]

        if etype == ETHERTYPE_IPV4:
            ip = parse_ipv4(payload)
            if ip is None:
                return packet
            packet["protocol"] = {IPPROTO_TCP: "TCP", IPPROTO_UDP: "UDP", IPPROTO_ICMP: "ICMP"}.get(
                ip["protocol"], "IPv4"
            )
            packet["net"] = {"src_ip": ip["src_ip"], "dst_ip": ip["dst_ip"]}
            trans_payload = ip["payload"]
            if ip["protocol"] == IPPROTO_TCP:
                tcp = parse_tcp(trans_payload)
                if tcp:
                    packet["transport"] = tcp
            elif ip["protocol"] == IPPROTO_UDP:
                udp = parse_udp(trans_payload)
                if udp:
                    packet["transport"] = udp
            elif ip["protocol"] == IPPROTO_ICMP:
                icmp = parse_icmp(trans_payload)
                if icmp:
                    packet["transport"] = icmp
        elif etype == ETHERTYPE_IPV6:
            ipv6 = parse_ipv6(payload)
            if ipv6 is None:
                return packet
            packet["protocol"] = "IPv6"
            packet["net"] = {"src_ip": ipv6["src_ip"], "dst_ip": ipv6["dst_ip"]}
        elif etype == ETHERTYPE_ARP:
            arp = parse_arp(payload)
            if arp:
                packet["protocol"] = "ARP"
                packet["arp"] = arp

        return packet

    def start(self) -> None:
        """Start the packet capture loop."""
        if os.name == "nt":
            sniffer_socket = socket.socket(socket.AF_INET, socket.SOCK_RAW, socket.IPPROTO_IP)
            sniffer_socket.bind((self.interface or "0.0.0.0", 0))
            sniffer_socket.setsockopt(socket.IPPROTO_IP, socket.IP_HDRINCL, 1)
            sniffer_socket.ioctl(socket.SIO_RCVALL, socket.RCVALL_ON)
        else:
            sniffer_socket = socket.socket(socket.AF_PACKET, socket.SOCK_RAW, socket.ntohs(ETH_P_ALL))
            if self.interface:
                sniffer_socket.bind((self.interface, 0))

        if self.output_file:
            self._open_pcap()

        print(f"[*] Sniffer started on {self.interface or 'all interfaces'}")
        print(f"[*] Filter: {self.bpf_filter or 'none'}")
        print("[*] Press Ctrl+C to stop\n")

        signal.signal(signal.SIGINT, lambda s, f: self.stop())

        try:
            while self.running:
                data, addr = sniffer_socket.recvfrom(65535)
                packet = self.process_packet(data)
                if not self.match_filter(packet):
                    continue
                self.packet_count += 1
                self.stats[packet["protocol"]] += 1
                if self.count_only:
                    self._print_stats()
                else:
                    print(format_packet(packet))
                    if packet.get("transport", {}).get("payload"):
                        payload = packet["transport"]["payload"]
                    elif packet.get("net", {}).get("payload"):
                        payload = packet["net"]["payload"]
                    else:
                        payload = b""
                    if payload:
                        print(hex_dump(payload))
                    print()
                if self.pcap_file:
                    self._write_pcap(data)
        except Exception as e:
            if self.running:
                print(f"[!] Capture error: {e}")
        finally:
            self._cleanup(sniffer_socket)

    def stop(self) -> None:
        """Stop the capture loop."""
        self.running = False

    def _print_stats(self) -> None:
        """Print real-time statistics."""
        elapsed = time.time() - self.start_time
        rate = self.packet_count / elapsed if elapsed > 0 else 0
        sys.stdout.write(f"\rPackets: {self.packet_count} | Rate: {rate:.1f} pkt/s | "
                         f"Proto: {dict(self.stats.most_common(5))}   ")
        sys.stdout.flush()

    def _open_pcap(self) -> None:
        """Open a PCAP file for writing."""
        self.pcap_file = open(self.output_file, "wb")
        magic_number = 0xa1b2c3d4
        version_major = 2
        version_minor = 4
        thiszone = 0
        sigfigs = 0
        snaplen = 65535
        network = 1
        header = struct.pack("IHHiIII", magic_number, version_major,
                             version_minor, thiszone, sigfigs, snaplen, network)
        self.pcap_file.write(header)

    def _write_pcap(self, data: bytes) -> None:
        """Write a packet to the PCAP file."""
        ts = time.time()
        ts_sec = int(ts)
        ts_usec = int((ts - ts_sec) * 1_000_000)
        incl_len = len(data)
        pkt_header = struct.pack("IIII", ts_sec, ts_usec, incl_len, incl_len)
        self.pcap_file.write(pkt_header)
        self.pcap_file.write(data)

    def _cleanup(self, sock: socket.socket) -> None:
        """Close socket and PCAP file, print final stats."""
        sock.close()
        if self.pcap_file:
            self.pcap_file.close()
            print(f"[*] Packets saved to {self.output_file}")
        elapsed = time.time() - self.start_time
        print(f"\n[*] Capture stopped. {self.packet_count} packets in {elapsed:.1f}s")
        print(f"[*] Protocol breakdown: {dict(self.stats.most_common())}")


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description="Network Sniffer / Packet Analyzer")
    parser.add_argument("--interface", "-i", type=str, default=None,
                        help="Network interface to capture on")
    parser.add_argument("--filter", "-f", type=str, default="",
                        help="BPF-style filter (e.g., 'tcp', 'port 80', 'host 1.2.3.4')")
    parser.add_argument("--output", "-o", type=str, default=None,
                        help="Output PCAP file path")
    parser.add_argument("--count-only", "-c", action="store_true",
                        help="Only show packet count (no detail)")
    args = parser.parse_args()

    if os.name != "nt" and os.geteuid() != 0:
        print("[!] Root privileges required for raw packet capture.")
        print("    Run with: sudo python sniffer.py ...")
        sys.exit(1)

    sniffer = PacketSniffer(
        interface=args.interface,
        bpf_filter=args.filter,
        output_file=args.output,
        count_only=args.count_only,
    )
    sniffer.start()
