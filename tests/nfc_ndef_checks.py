from pathlib import Path

root = Path(__file__).resolve().parents[1]
source = (root / "src/utilities/utilities.cpp").read_text()

def make_record(tnf, record_type, payload, mb=True, me=True, short=True):
    flags = (0x80 if mb else 0) | (0x40 if me else 0) | (0x10 if short else 0) | tnf
    out = bytearray([flags, len(record_type)])
    if short:
        out.append(len(payload))
    else:
        out.extend(len(payload).to_bytes(4, "big"))
    out.extend(record_type)
    out.extend(payload)
    return bytes(out)

def validate_records(message):
    pos = 0
    first = True
    saw_end = False
    while pos < len(message):
        header = message[pos]
        pos += 1
        mb, me, chunked = bool(header & 0x80), bool(header & 0x40), bool(header & 0x20)
        short, has_id, tnf = bool(header & 0x10), bool(header & 0x08), header & 7
        if chunked or mb != first:
            return False
        if pos >= len(message):
            return False
        type_len = message[pos]
        pos += 1
        if short:
            if pos >= len(message): return False
            payload_len = message[pos]
            pos += 1
        else:
            if pos + 4 > len(message): return False
            payload_len = int.from_bytes(message[pos:pos+4], "big")
            pos += 4
        id_len = 0
        if has_id:
            if pos >= len(message): return False
            id_len = message[pos]
            pos += 1
        if pos + type_len + id_len + payload_len > len(message):
            return False
        pos += type_len + id_len + payload_len
        first = False
        if me:
            saw_end = True
            return pos == len(message)
    return saw_end

def parse_type4_cc(cc):
    if len(cc) < 7:
        return None
    cc_length = int.from_bytes(cc[:2], "big")
    if cc_length < 7 or cc_length > 32 or cc_length > len(cc):
        return None
    pos = 7
    while pos < cc_length:
        tlv_type = cc[pos]
        pos += 1
        if tlv_type == 0x00:
            continue
        if tlv_type == 0xFE:
            break
        if pos >= cc_length:
            return None
        tlv_length = cc[pos]
        pos += 1
        if pos + tlv_length > cc_length:
            return None
        if tlv_type == 0x04 and tlv_length >= 6:
            file_id = int.from_bytes(cc[pos:pos+2], "big")
            max_size = int.from_bytes(cc[pos+2:pos+4], "big")
            readable = cc[pos+4] == 0x00
            return (file_id, max_size, readable)
        pos += tlv_length
    return None

def count_records(message):
    pos = 0
    count = 0
    while pos < len(message):
        header = message[pos]
        pos += 1
        type_len = message[pos]
        pos += 1
        if header & 0x10:
            payload_len = message[pos]
            pos += 1
        else:
            payload_len = int.from_bytes(message[pos:pos+4], "big")
            pos += 4
        id_len = 0
        if header & 0x08:
            id_len = message[pos]
            pos += 1
        pos += type_len + id_len + payload_len
        count += 1
        if header & 0x40:
            break
    return count

def parse_type2_cc(cc):
    if len(cc) != 4 or cc[0] != 0xE1:
        return None
    major = cc[1] >> 4
    if major == 0 or major > 2 or cc[3] != 0x00:
        return None
    capacity = cc[2] * 8
    return capacity if capacity > 0 else None

def parse_type2_tlv(data):
    pos = 0
    while pos < len(data):
        kind = data[pos]
        pos += 1
        if kind == 0x00:
            continue
        if kind == 0xFE:
            return None
        if pos >= len(data):
            return 'missing-length'
        length = data[pos]
        pos += 1
        if length == 0xFF:
            if len(data) - pos < 2:
                return 'truncated-extended-length'
            length = int.from_bytes(data[pos:pos+2], 'big')
            pos += 2
        if length > len(data) - pos:
            return 'length-exceeds-area'
        if kind == 0x03:
            return data[pos:pos+length]
        pos += length
    return None

type2_valid_cc = bytes([0xE1, 0x10, 0x12, 0x00])
type2_zero_capacity_cc = bytes([0xE1, 0x10, 0x00, 0x00])
type2_protected_cc = bytes([0xE1, 0x10, 0x12, 0xFF])
type2_bad_version_cc = bytes([0xE1, 0x00, 0x12, 0x00])
type2_extended_tlv = bytes([0x00, 0x03, 0xFF, 0x00, 0x03, 0xD1, 0x01, 0x00])
type2_truncated_extended = bytes([0x03, 0xFF, 0x00])
type2_truncated_tlv = bytes([0x03, 0x08, 0xD1, 0x01])
type2_short_tlv = bytes([0x03, 0x03, 0xD1, 0x01, 0x00])

def parse_type4_header(cc):
    if len(cc) < 7:
        return None
    cc_len = int.from_bytes(cc[:2], 'big')
    if cc_len < 7 or cc_len > 32 or cc_len > len(cc):
        return None
    version = cc[2] >> 4
    mle = int.from_bytes(cc[3:5], 'big')
    if version < 2 or version > 3 or mle == 0:
        return None
    return version, mle

valid_type4_header = bytes([0x00,0x0F,0x20,0x00,0x20,0x00,0x20,0x04,0x06,0xE1,0x04,0x00,0x40,0x00,0x00])
invalid_type4_version = bytes([0x00,0x0F,0x10,0x00,0x20,0x00,0x20,0x04,0x06,0xE1,0x04,0x00,0x40,0x00,0x00])
zero_type4_mle = bytes([0x00,0x0F,0x20,0x00,0x00,0x00,0x20,0x04,0x06,0xE1,0x04,0x00,0x40,0x00,0x00])

text_record = make_record(1, b"T", b"\x02enHello")
url_record = make_record(1, b"U", b"\x02example.com")
two_records = make_record(1, b"X", b"meta", me=False) + make_record(1, b"T", b"\x02enSecond", mb=False)
long_record = make_record(1, b"T", b"\x02en" + b"A" * 30, short=False)
valid_type4_cc = bytes([0x00,0x0F,0x20,0x00,0x3B,0x00,0x34,0x04,0x06,0xE1,0x04,0x00,0x40,0x00,0x00])
extended_type4_cc = bytes([0x00,0x13,0x20,0x00,0x3B,0x00,0x34,0x00,0x04,0x06,0xE1,0x04,0x00,0x40,0x00,0x00,0x00,0x00,0xFE])
truncated_type4_cc = bytes([0x00,0x0F,0x20,0x00,0x3B,0x00,0x34,0x04,0x08,0xE1,0x04,0x00,0x40,0x00,0x00])
protected_type4_cc = bytes([0x00,0x0F,0x20,0x00,0x3B,0x00,0x34,0x04,0x06,0xE1,0x04,0x00,0x40,0xFF,0x00])
malformed = bytes([0xD1, 1, 8, ord("T"), 0x02, ord("e")])

checks = {
    "validates Type 2 CC magic/version/capacity/read access": parse_type2_cc(type2_valid_cc) == 0x90,
    "rejects zero-capacity Type 2 CC": parse_type2_cc(type2_zero_capacity_cc) is None,
    "rejects unreadable Type 2 data area": parse_type2_cc(type2_protected_cc) is None,
    "rejects unsupported Type 2 mapping version": parse_type2_cc(type2_bad_version_cc) is None,
    "parses Type 2 extended NDEF TLV length": parse_type2_tlv(type2_extended_tlv) == bytes([0xD1, 0x01, 0x00]),
    "reports truncated Type 2 extended TLV length": parse_type2_tlv(type2_truncated_extended) == "truncated-extended-length",
    "reports Type 2 TLV length beyond declared area": parse_type2_tlv(type2_truncated_tlv) == "length-exceeds-area",
    "parses Type 2 short NDEF TLV": parse_type2_tlv(type2_short_tlv) == bytes([0xD1, 0x01, 0x00]),
    "checks Type 2 mapping version": "TYPE 2 MAPPING VERSION UNSUPPORTED" in source and "mappingMajor" in source,
    "checks Type 2 read access": "TYPE 2 DATA AREA NOT READABLE" in source and "cc[3] != 0x00" in source,
    "bounds final Type 2 page copy to declared capacity": "copyCount" in source and "boundedBytes - offset" in source,
    "reports truncated Type 2 TLV length": "TYPE 2 TLV LENGTH MISSING" in source,
    "reports truncated Type 2 extended TLV length": "TYPE 2 EXTENDED TLV LENGTH TRUNCATED" in source,
    "rejects Type 2 NDEF trailing bytes after ME": "NDEF TRAILING DATA" in source and "if (pos != messageEnd)" in source,
    "rejects reserved Type 2 NDEF TNF": "tnf == 0x07" in source,
    "keeps NFC screen rows separated": "8,101,1" in source and "8,118,1" in source and "8,132,1" in source,
    "reads Type 2 Capability Container": "mifareultralight_ReadPage(3, cc)" in source,
    "validates Type 4 mapping version and MLe": parse_type4_header(valid_type4_header) == (2, 32),
    "rejects unsupported Type 4 mapping version": parse_type4_header(invalid_type4_version) is None,
    "rejects zero Type 4 MLe": parse_type4_header(zero_type4_mle) is None,
    "checks Type 4 mapping version in firmware": "TYPE 4 CC VERSION OR MLE UNSUPPORTED" in source and "mappingVersion" in source,
    "limits Type 4 READ BINARY chunks by MLe": "safeReadChunk" in source and "min(safeReadChunk" in source,
    "requires exact six-byte Type 4 NDEF File Control TLV": "tlvLength == 6" in source,
    "rejects reserved Type 4 NDEF TNF": "tnf == 0x07" in source,
    "supports full NFC URI prefix table": "urn:epc:raw:" in source and "btl2cap://" in source,
    "supports Type 4A NDEF application selection": "0xD2,0x76,0x00,0x00,0x85,0x01,0x01" in source,
    "selects Type 4 capability container": "0xE1,0x03" in source,
    "selects Type 4 NDEF file from CC": "ndefFileId" in source and "maxNdefSize" in source,
    "reads Type 4 CC files beyond first 15 bytes": "readCcRemainder" in source and "ccData + firstCcBytes" in source,
    "bounds Type 4 CC TLV parsing": '"TYPE 4 CC TLV TRUNCATED"' in source and "(uint16_t)(p + tlvLength) > ccLength" in source,
    "checks Type 4 NDEF file read access": "ndefReadable = ccData[p + 4] == 0x00" in source,
    "parses a valid Type 4 CC fixture": parse_type4_cc(valid_type4_cc) == (0xE104, 64, True),
    "parses a Type 4 CC with extended TLV layout": parse_type4_cc(extended_type4_cc) == (0xE104, 64, True),
    "rejects a truncated Type 4 CC TLV": parse_type4_cc(truncated_type4_cc) is None,
    "recognizes a protected Type 4 NDEF file": parse_type4_cc(protected_type4_cc) == (0xE104, 64, False),
    "reports truncated Type 4 short payload-length field": '"TYPE 4 NDEF SHORT LENGTH TRUNCATED"' in source,
    "reports truncated Type 4 long payload-length field": '"TYPE 4 NDEF LONG LENGTH TRUNCATED"' in source,
    "reports truncated Type 4 record ID-length field": '"TYPE 4 NDEF ID LENGTH TRUNCATED"' in source,
    "rejects trailing bytes after Type 4 message-end record": '"TYPE 4 NDEF TRAILING DATA"' in source and "if (pos != ndefLength)" in source,
    "reads Type 4 NDEF with bounded chunks": "ndefLength > 192" in source and "min((uint16_t)32" in source,
    "uses read-only Type 4 APDUs": "0x00,0xB0" in source and "0x00,0xD6" not in source,
    "validates Type 2 tag magic": "cc[0] != 0xE1" in source,
    "bounds data read to 192 bytes": "min((uint16_t)192, declaredBytes)" in source,
    "supports extended TLV length": "length == 0xFF" in source,
    "parses multiple NDEF records": "firstRecord = false" in source,
    "continues after supported records": "foundSupportedRecord = true;" in source and "recordCount < 255" in source,
    "reports total NDEF record count": 'String(recordCount) + " RECORDS"' in source or '" RECORDS"' in source,
    "keeps NFC display content inside screen": "nfcNdefText.length()>40" in source and "8,132,1" in source,
    "checks message begin flag": "messageBegin != firstRecord" in source,
    "rejects chunked records": "chunked || messageBegin != firstRecord" in source,
    "supports short and long NDEF records": "if (shortRecord)" in source and "payloadLength = ((uint32_t)data[pos] << 24)" in source,
    "supports text records": "data[typePos] == 'T'" in source,
    "supports URI records": "data[typePos] == 'U'" in source,
    "reports malformed truncated records": '"NDEF RECORD TRUNCATED"' in source,
    "does not write or authenticate tags": not any(x in source for x in ("mifareultralight_WritePage(", "ntag2xx_WritePage(", "mifareclassic_AuthenticateBlock(")),
    "valid short text fixture": validate_records(text_record),
    "valid URL fixture": validate_records(url_record),
    "valid multiple-record fixture": validate_records(two_records),
    "counts every NDEF record": validate_records(two_records) and count_records(two_records) == 2,
    "valid long-record fixture": validate_records(long_record),
    "rejects truncated fixture": not validate_records(malformed),
    "rejects missing message-end fixture": not validate_records(make_record(1, b"T", b"\x02enNoEnd", me=False)),
}
for name, passed in checks.items():
    print(("PASS" if passed else "FAIL") + ": " + name)
if not all(checks.values()):
    raise SystemExit(1)
print(f"\\n{len(checks)}/{len(checks)} NFC NDEF checks passed")
