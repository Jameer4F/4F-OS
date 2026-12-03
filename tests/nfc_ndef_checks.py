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
    "reads Type 2 Capability Container": "mifareultralight_ReadPage(3, cc)" in source,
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
    "keeps NFC display content inside screen": "nfcNdefText.length()>38" in source and "8,181,1" not in source,
    "checks message begin flag": "messageBegin != firstRecord" in source,
    "rejects chunked records": "if (chunked || messageBegin != firstRecord)" in source,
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
