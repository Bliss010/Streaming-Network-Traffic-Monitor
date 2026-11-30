"""
caida_to_csv.py
Convert a CAIDA .anon.pcap.gz file (or just the first part of one) into our CSV format:

    timestamp,src_ip,dst_ip,dst_port,protocol,bytes,label

Uses only the Python standard library (no installs needed).
CAIDA traffic has no attack labels, so label is always 0.

Usage:
    python caida_to_csv.py part.pcap.gz caida_sample.csv
    python caida_to_csv.py part.pcap.gz caida_100k.csv --max 100000
"""

import argparse
import gzip
import ipaddress
import struct
import sys
import zlib

# Link types we know how to read
DLT_EN10MB = 1      # Ethernet
DLT_RAW = {12, 14, 101, 228, 229}  # raw IP (IPv4 or IPv6)


def open_capture(path):
    """Open a .pcap or .pcap.gz file. Partial .gz files are fine."""
    if path.endswith(".gz"):
        return gzip.open(path, "rb")
    return open(path, "rb")


def read_exact(f, n):
    """Read n bytes. Return None if the file ends (or a partial .gz runs out)."""
    try:
        data = f.read(n)
    except (EOFError, zlib.error, OSError):
        return None
    if data is None or len(data) < n:
        return None
    return data


def parse_ip(packet):
    """Return (src, dst, proto, dst_port) from a raw IP packet, or None."""
    if len(packet) < 1:
        return None
    version = packet[0] >> 4

    if version == 4 and len(packet) >= 20:
        ihl = (packet[0] & 0x0F) * 4
        proto = packet[9]
        src = str(ipaddress.IPv4Address(packet[12:16]))
        dst = str(ipaddress.IPv4Address(packet[16:20]))
        payload = packet[ihl:]
    elif version == 6 and len(packet) >= 40:
        proto = packet[6]
        src = str(ipaddress.IPv6Address(packet[8:24]))
        dst = str(ipaddress.IPv6Address(packet[24:40]))
        payload = packet[40:]
    else:
        return None

    dst_port = 0
    if proto in (6, 17) and len(payload) >= 4:   # TCP or UDP
        dst_port = struct.unpack("!H", payload[2:4])[0]
    return src, dst, proto, dst_port


def convert(in_path, out_path, max_packets):
    f = open_capture(in_path)
    header = read_exact(f, 24)
    if header is None:
        sys.exit("Error: file is empty or not a pcap file.")

    magic = header[:4]
    if magic in (b"\xd4\xc3\xb2\xa1", b"\x4d\x3c\xb2\xa1"):
        endian = "<"
    elif magic in (b"\xa1\xb2\xc3\xd4", b"\xa1\xb2\x3c\x4d"):
        endian = ">"
    else:
        sys.exit("Error: not a classic pcap file (pcapng is not supported).")
    nanosecond = magic in (b"\x4d\x3c\xb2\xa1", b"\xa1\xb2\x3c\x4d")
    linktype = struct.unpack(endian + "I", header[20:24])[0]

    if linktype != DLT_EN10MB and linktype not in DLT_RAW:
        sys.exit(f"Error: unsupported link type {linktype}.")

    written = skipped = 0
    with open(out_path, "w", newline="") as out:
        out.write("timestamp,src_ip,dst_ip,dst_port,protocol,bytes,label\n")
        while max_packets is None or written < max_packets:
            rec = read_exact(f, 16)
            if rec is None:
                break
            ts_sec, ts_frac, cap_len, orig_len = struct.unpack(endian + "IIII", rec)
            data = read_exact(f, cap_len)
            if data is None:
                break  # last packet was cut off by the partial download

            if linktype == DLT_EN10MB:
                if len(data) < 14:
                    skipped += 1
                    continue
                ethertype = struct.unpack("!H", data[12:14])[0]
                offset = 14
                if ethertype == 0x8100 and len(data) >= 18:   # VLAN tag
                    ethertype = struct.unpack("!H", data[16:18])[0]
                    offset = 18
                if ethertype not in (0x0800, 0x86DD):
                    skipped += 1
                    continue
                packet = data[offset:]
            else:
                packet = data

            parsed = parse_ip(packet)
            if parsed is None:
                skipped += 1
                continue
            src, dst, proto, dport = parsed
            frac = f"{ts_frac:09d}" if nanosecond else f"{ts_frac:06d}"
            out.write(f"{ts_sec}.{frac},{src},{dst},{dport},{proto},{orig_len},0\n")
            written += 1

    f.close()
    print(f"Done: wrote {written:,} records to {out_path} (skipped {skipped:,} non-IP packets).")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description="Convert a CAIDA pcap(.gz) to our CSV format.")
    p.add_argument("input", help="CAIDA .anon.pcap.gz file (a partial download is fine)")
    p.add_argument("output", help="CSV file to write")
    p.add_argument("--max", type=int, default=None, help="stop after this many records")
    args = p.parse_args()
    convert(args.input, args.output, args.max)
