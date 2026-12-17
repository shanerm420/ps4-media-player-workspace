#!/usr/bin/env python3
"""Independently decode and validate the OPENGNM_GENERIC triangle PM4 dump."""
import json
import struct
import sys

PM4_TYPE3 = 3
PKT3_NOP = 0x10
PKT3_SET_PREDICATION = 0x20
PKT3_DRAW_INDEX_AUTO = 0x2D
PKT3_SET_UCONFIG_REG = 0x79
PKT3_EVENT_WRITE_EOP = 0x47
R_030908_VGT_PRIMITIVE_TYPE = 0x030908
CIK_UCONFIG_REG_OFFSET = 0x30000


def header(h):
    return {
        "raw": h,
        "type": (h >> 30) & 3,
        "count": (h >> 16) & 0x3FFF,
        "opcode": (h >> 8) & 0xFF,
        "predication": h & 1,
        "size": ((h >> 16) & 0x3FFF) + 2,
    }


def main(path):
    data = open(path, "rb").read()
    if len(data) % 4:
        raise AssertionError("PM4 length is not dword aligned")
    d = list(struct.unpack("<%dI" % (len(data) // 4), data))
    packets = []
    i = 0
    while i < len(d):
        h = header(d[i])
        if h["type"] != PM4_TYPE3:
            raise AssertionError(f"non-type-3 packet at dword {i}: 0x{d[i]:08x}")
        if i + h["size"] > len(d):
            raise AssertionError(f"truncated packet at dword {i}")
        h["offset"] = i
        h["data"] = d[i + 1:i + h["size"]]
        packets.append(h)
        i += h["size"]

    draws = [p for p in packets if p["opcode"] == PKT3_DRAW_INDEX_AUTO]
    assert len(draws) == 1, f"expected one DRAW_INDEX_AUTO, found {len(draws)}"
    draw = draws[0]
    assert draw["count"] == 1, draw
    assert draw["size"] == 3, draw
    assert draw["predication"] == 0, draw
    assert draw["data"] == [3, 2], draw
    assert draw["raw"] == 0xC0012D00, hex(draw["raw"])

    nop = packets[packets.index(draw) + 1]
    assert nop["opcode"] == PKT3_NOP, nop
    assert nop["count"] == 2 and nop["size"] == 4, nop

    primitive = []
    ucfg_off = (R_030908_VGT_PRIMITIVE_TYPE - CIK_UCONFIG_REG_OFFSET) >> 2
    for p in packets:
        if p["opcode"] == PKT3_SET_UCONFIG_REG and len(p["data"]) >= 2:
            if p["data"][0] == ucfg_off:
                primitive = p["data"][1:]
                break
    assert primitive == [4], f"VGT_PRIMITIVE_TYPE expected TRILIST(4), got {primitive}"

    assert not any(p["opcode"] == PKT3_SET_PREDICATION for p in packets)
    assert packets[-1]["opcode"] == PKT3_EVENT_WRITE_EOP, packets[-1]

    result = {
        "bytes": len(data),
        "dwords": len(d),
        "packets": len(packets),
        "draw_index_auto": {
            "offset_dwords": draw["offset"],
            "raw_header": f"0x{draw['raw']:08x}",
            "type": draw["type"],
            "opcode": draw["opcode"],
            "count": draw["count"],
            "size_dwords": draw["size"],
            "predication": draw["predication"],
            "index_count": draw["data"][0],
            "draw_initiator": draw["data"][1],
            "source_select": draw["data"][1] & 3,
        },
        "trailing_nop": {
            "offset_dwords": nop["offset"],
            "raw_header": f"0x{nop['raw']:08x}",
            "opcode": nop["opcode"],
            "count": nop["count"],
        },
        "primitive_type": {
            "register": "R_030908_VGT_PRIMITIVE_TYPE",
            "value": primitive[0],
            "name": "GNM_PT_TRILIST",
        },
        "predication_packet": False,
        "last_packet": {
            "opcode": packets[-1]["opcode"],
            "name": "PKT3_EVENT_WRITE_EOP",
        },
        "pass": True,
    }
    print(json.dumps(result, indent=2))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1] if len(sys.argv) > 1 else "scratch/triangle-generic.pm4"))
    except AssertionError as e:
        print(f"FAIL: {e}", file=sys.stderr)
        sys.exit(1)
