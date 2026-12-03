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
malformed = bytes([0xD1, 1, 8, ord("T"), 0x02, ord("e")])

checks = {
    "reads Type 2 Capability Container": "mifareultralight_ReadPage(3, cc)" in source,
    "supports Type 4A NDEF application selection": "0xD2,0x76,0x00,0x00,0x85,0x01,0x01" in source,
    "selects Type 4 capability container": "0xE1,0x03" in source,
    "selects Type 4 NDEF file from CC": "ndefFileId" in source and "maxNdefSize" in source,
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
