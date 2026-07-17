# Network Sniffer / Packet Analyzer

A command-line packet sniffer and analyzer built in Python using raw sockets and standard library modules. Captures, parses, and displays network packets in real time with colored output.

## Features

- **Protocol Parsing:** Ethernet, IPv4, IPv6, TCP, UDP, ICMP, ARP
- **Live Capture:** Raw socket-based packet capture on any network interface
- **Packet Filtering:** BPF-style filter expressions (e.g., `tcp`, `port 80`, `host 192.168.1.1`)
- **Colored Output:** Protocol-aware colored terminal display
- **Statistics:** Real-time packet count and protocol breakdown
- **Hex Dump:** Optional payload hex dump for detailed inspection
- **PCAP Export:** Save captured packets to `.pcap` files for Wireshark analysis

## Requirements

- Python 3.7+
- Root/administrator privileges (raw socket access)

### Linux
```bash
sudo python src/sniffer.py --interface eth0
```

### Windows (Npcap required)
```bash
python src/sniffer.py --interface "Wi-Fi"
```

## Usage

```bash
# Capture all packets on a specific interface
python src/sniffer.py --interface eth0

# Filter TCP packets on port 80
python src/sniffer.py --interface eth0 --filter "tcp and port 80"

# Save to PCAP file
python src/sniffer.py --interface eth0 --output capture.pcap

# Show packet count only (no detail)
python src/sniffer.py --interface eth0 --count-only
```

## Project Structure

```
network-sniffer/
├── src/
│   └── sniffer.py    # Packet sniffer and protocol parser
└── README.md
```
