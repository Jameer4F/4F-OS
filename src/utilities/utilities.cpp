#include "utilities.h"
#include "../ui/glass.h"
#include "board_config.h"
#include <WiFi.h>
#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <NimBLEDevice.h>
#include <Adafruit_PN532.h>
#include <IRrecv.h>
#include <IRutils.h>
#include <cstring>
namespace {
enum Page:uint8_t{HUB,WIFI_PAGE,BT_PAGE,NFC_PAGE,IR_PAGE,CC_PAGE,NRF_PAGE,SD_PAGE,SETTINGS_PAGE};
Page page=HUB; int cursor=0; bool opened=false,scanActive=false,sdReady=false; int networkCount=-1;
enum SettingsView:uint8_t{SETTINGS_MENU,DEVICE_INFO_VIEW,MODULE_STATUS_VIEW,CONTROLS_VIEW};
SettingsView settingsView=SETTINGS_MENU; int settingsCursor=0; String statusText="SELECT A UTILITY"; String fileNames[16]; bool fileIsDir[16]{}; uint32_t fileSizes[16]{}; uint8_t fileCount=0;
String sdCurrentPath="/"; bool sdViewingText=false; String sdPreview="";
constexpr uint8_t BLE_LIMIT=5;
struct BleEntry { char key[18]; char name[25]; int rssi; };
BleEntry bleEntries[BLE_LIMIT]{};
uint8_t bleCount=0;
NimBLEScan* bleScanner=nullptr;
bool bleInitialized=false;
Adafruit_PN532 nfc(Board::PN532_IRQ, Board::PN532_RESET, &Wire);
bool nfcReady=false;
bool nfcTagPresent=false;
uint32_t nfcLastPoll=0;
String nfcUidText="NO TAG READ";
String nfcNdefText="NDEF NOT READ";
String nfcNdefStatus="PLACE A TYPE 2 OR TYPE 4A TAG";
constexpr uint16_t IR_CAPTURE_MAX=160;
IRrecv* irReceiver=nullptr;
decode_results irResults;
uint16_t irDurations[IR_CAPTURE_MAX]{};
uint16_t irDurationCount=0;
bool irReady=false;
bool irCaptured=false;
uint32_t irLastPoll=0;
bool cc1101Checked=false;
bool cc1101Present=false;
bool nrf24Checked=false;
bool nrf24Responding=false;
uint8_t nrf24Status=0xFF;
String nrf24Diagnostic="NOT CHECKED";
uint8_t cc1101Partnum=0xFF, cc1101Version=0xFF;
String cc1101Status="NOT CHECKED";
String irStatus="IR RECEIVER NOT STARTED";
String irProtocol="UNKNOWN";
portMUX_TYPE bleMux=portMUX_INITIALIZER_UNLOCKED;
class LocalBleCallbacks final : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* device) override {
    if (!device) return;
    const std::string address=device->getAddress().toString();
    const std::string advertisedName=device->getName();
    portENTER_CRITICAL(&bleMux);
    int slot=-1;
    for (uint8_t i=0;i<bleCount;i++) if (strncmp(bleEntries[i].key,address.c_str(),sizeof(bleEntries[i].key))==0) { slot=i; break; }
    if (slot<0 && bleCount<BLE_LIMIT) slot=bleCount++;
    if (slot>=0) {
      strncpy(bleEntries[slot].key,address.c_str(),sizeof(bleEntries[slot].key)-1);
      bleEntries[slot].key[sizeof(bleEntries[slot].key)-1]='\0';
      const char* label=advertisedName.empty()?"(unnamed device)":advertisedName.c_str();
      strncpy(bleEntries[slot].name,label,sizeof(bleEntries[slot].name)-1);
      bleEntries[slot].name[sizeof(bleEntries[slot].name)-1]='\0';
      bleEntries[slot].rssi=device->getRSSI();
    }
    portEXIT_CRITICAL(&bleMux);
  }
} bleCallbacks;
void startBleScan() {
  if (!bleInitialized) {
    NimBLEDevice::init("");
    bleScanner=NimBLEDevice::getScan();
    bleScanner->setScanCallbacks(&bleCallbacks,false);
    bleScanner->setActiveScan(false); // passive advertisements only
    bleScanner->setInterval(100);
    bleScanner->setWindow(60);
    bleScanner->setMaxResults(0); // keep only our small in-memory display list
    bleInitialized=true;
  }
  portENTER_CRITICAL(&bleMux); bleCount=0; memset(bleEntries,0,sizeof(bleEntries)); portEXIT_CRITICAL(&bleMux);
  cursor=0;
  scanActive=bleScanner->start(15000,false,true);
  statusText=scanActive?"PASSIVE BLE SCAN - 15 SEC":"BLE SCAN START FAILED";
}
void stopBleScan() { if (bleScanner && bleScanner->isScanning()) bleScanner->stop(); scanActive=false; }
// Read-only CC1101 status-register probe. No strobe commands, configuration writes,
// packet handling, or RF transmission are issued by this diagnostic.
uint8_t readCc1101StatusRegister(uint8_t address) {
  SPI.beginTransaction(SPISettings(500000, MSBFIRST, SPI_MODE0));
  digitalWrite(Board::CC1101_CS, LOW);
  // CC1101 signals CHIP_RDYn by holding MISO high while its SPI interface is busy.
  // Bound the wait so an absent module cannot stall the UI indefinitely.
  const uint32_t waitStart = millis();
  while (digitalRead(Board::DISPLAY_MISO) == HIGH && millis() - waitStart < 20) delayMicroseconds(10);
  uint8_t value = 0xFF;
  if (digitalRead(Board::DISPLAY_MISO) == LOW) {
    SPI.transfer((address & 0x3F) | 0xC0); // status register read
    value = SPI.transfer(0x00);
  }
  digitalWrite(Board::CC1101_CS, HIGH);
  SPI.endTransaction();
  return value;
}
void checkCc1101() {
  // Explicitly deselect all devices sharing the SPI bus before probing the CC1101.
  pinMode(Board::CC1101_CS, OUTPUT);
  pinMode(Board::NRF24_CS, OUTPUT);
  pinMode(Board::SD_CS, OUTPUT);
  pinMode(Board::DISPLAY_CS, OUTPUT);
  digitalWrite(Board::CC1101_CS, HIGH);
  digitalWrite(Board::NRF24_CS, HIGH);
  digitalWrite(Board::SD_CS, HIGH);
  digitalWrite(Board::DISPLAY_CS, HIGH);
  // The display/SD share this SPI bus; initialize the documented bus pins.
  SPI.begin(Board::DISPLAY_SCLK, Board::DISPLAY_MISO, Board::DISPLAY_MOSI);
  delay(2);
  cc1101Partnum = readCc1101StatusRegister(0x30);
  cc1101Version = readCc1101StatusRegister(0x31);
  cc1101Checked = true;
  // A floating/unresponsive bus commonly returns 0xFF. Avoid claiming detection
  // solely from arbitrary register values; show the raw bytes for diagnosis.
  cc1101Present = (cc1101Partnum != 0xFF && cc1101Version != 0xFF);
  cc1101Status = cc1101Present ? "STATUS REGISTERS RESPOND" : "NO VALID RESPONSE";
}
// Read-only nRF24 STATUS-register probe. R_REGISTER is read-only; CE is held low
// and no payload, transmit, retry, or configuration-write command is issued.
uint8_t readNrf24Status() {
  // Keep every other device on the shared SPI bus deselected.
  pinMode(Board::NRF24_CE, OUTPUT);
  digitalWrite(Board::NRF24_CE, LOW);
  pinMode(Board::NRF24_CS, OUTPUT);
  pinMode(Board::CC1101_CS, OUTPUT);
  pinMode(Board::SD_CS, OUTPUT);
  pinMode(Board::DISPLAY_CS, OUTPUT);
  digitalWrite(Board::NRF24_CS, HIGH);
  digitalWrite(Board::CC1101_CS, HIGH);
  digitalWrite(Board::SD_CS, HIGH);
  digitalWrite(Board::DISPLAY_CS, HIGH);
  SPI.begin(Board::DISPLAY_SCLK, Board::DISPLAY_MISO, Board::DISPLAY_MOSI);
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  digitalWrite(Board::NRF24_CS, LOW);
  const uint8_t status = SPI.transfer(0x07); // R_REGISTER | STATUS
  SPI.transfer(0xFF); // clock out remaining response; no write command
  digitalWrite(Board::NRF24_CS, HIGH);
  SPI.endTransaction();
  return status;
}
void checkNrf24() {
  nrf24Status = readNrf24Status();
  nrf24Checked = true;
  // Preserve raw status for diagnosis. 0xFF/0x00 usually indicate an
  // unresponsive or floating bus; only call other values a response.
  nrf24Responding = (nrf24Status != 0xFF && nrf24Status != 0x00);
  nrf24Diagnostic = nrf24Responding ? "STATUS REGISTER RESPONDS" : "NO VALID RESPONSE";
}
void initIr() {
  if (!irReceiver) irReceiver=new IRrecv(Board::IR_RX, 1024, 50, true);
  irReceiver->enableIRIn();
  irReady=true;
  irCaptured=false;
  irDurationCount=0;
  irStatus="LISTENING - PRESS REMOTE BUTTON";
  irLastPoll=0;
}
void pollIr() {
  if (!irReady || !irReceiver || millis()-irLastPoll<20) return;
  irLastPoll=millis();
  if (!irReceiver->decode(&irResults)) return;
  irDurationCount=0;
  const uint16_t available=irResults.rawlen>1 ? irResults.rawlen-1 : 0;
  const uint16_t limit=min((uint16_t)IR_CAPTURE_MAX,available);
  for (uint16_t i=1;i<=limit;i++) {
    uint32_t us=(uint32_t)irResults.rawbuf[i]*kRawTick;
    irDurations[irDurationCount++]=(uint16_t)min(us,(uint32_t)65535);
  }
  irProtocol=typeToString(irResults.decode_type).c_str();
  irCaptured=irDurationCount>0;
  irStatus=irCaptured?String("CAPTURED ")+String(irDurationCount)+" TIMINGS":"NO USABLE SIGNAL";
  irReceiver->resume();
}
void initNfc() {
  Wire.begin(Board::I2C_SDA, Board::I2C_SCL);
  nfc.begin();
  const uint32_t version=nfc.getFirmwareVersion();
  if (!version) { nfcReady=false; statusText="PN532 NOT RESPONDING"; return; }
  nfcReady=nfc.SAMConfig();
  if (nfcReady) {
    nfc.setPassiveActivationRetries(0x01); // short, bounded polling window
    statusText="READY - PLACE YOUR TAG";
  } else statusText="PN532 INIT FAILED";
  nfcTagPresent=false;
  nfcUidText="NO TAG READ";
  nfcLastPoll=0;
}
// Read a bounded NDEF TLV from NFC Forum Type 2 tags only.
// This path performs read commands only; it does not authenticate or write.
bool readType2Ndef(String &displayText, String &resultStatus) {
  // Type 2 Capability Container: magic, mapping version, data-area size, read/write access.
  uint8_t cc[4] = {0};
  if (!nfc.mifareultralight_ReadPage(3, cc)) {
    resultStatus = "TYPE 2 CC READ FAILED";
    return false;
  }
  if (cc[0] != 0xE1) {
    resultStatus = "NOT A TYPE 2 NDEF TAG";
    return false;
  }
  const uint8_t mappingMajor = cc[1] >> 4;
  if (mappingMajor == 0 || mappingMajor > 2) {
    resultStatus = "TYPE 2 MAPPING VERSION UNSUPPORTED";
    return false;
  }
  if (cc[3] != 0x00) {
    resultStatus = "TYPE 2 DATA AREA NOT READABLE";
    return false;
  }
  const uint16_t declaredBytes = (uint16_t)cc[2] * 8;
  const uint16_t boundedBytes = min((uint16_t)192, declaredBytes);
  if (boundedBytes == 0) {
    resultStatus = "EMPTY TYPE 2 DATA AREA";
    return false;
  }

  uint8_t data[192] = {0};
  const uint16_t pageCount = (boundedBytes + 3) / 4;
  for (uint16_t page = 0; page < pageCount; ++page) {
    uint8_t block[4] = {0};
    if (!nfc.mifareultralight_ReadPage((uint8_t)(4 + page), block)) {
      resultStatus = "TYPE 2 READ INCOMPLETE";
      return false;
    }
    const uint16_t offset = page * 4;
    const uint8_t copyCount = (uint8_t)min((uint16_t)4, (uint16_t)(boundedBytes - offset));
    memcpy(data + offset, block, copyCount);
  }

  uint16_t pos = 0;
  uint16_t messageLength = 0;
  bool foundTlv = false;
  while (pos < boundedBytes) {
    const uint8_t type = data[pos++];
    if (type == 0x00) continue; // NULL TLV
    if (type == 0xFE) break;    // Terminator TLV
    if (pos >= boundedBytes) {
      resultStatus = "TYPE 2 TLV LENGTH MISSING";
      return false;
    }
    uint16_t length = data[pos++];
    if (length == 0xFF) {
      if ((uint16_t)(boundedBytes - pos) < 2) {
        resultStatus = "TYPE 2 EXTENDED TLV LENGTH TRUNCATED";
        return false;
      }
      length = ((uint16_t)data[pos] << 8) | data[pos + 1];
      pos += 2;
    }
    if (length > (uint16_t)(boundedBytes - pos)) {
      resultStatus = "TYPE 2 TLV EXCEEDS READ LIMIT";
      return false;
    }
    if (type == 0x03) {
      messageLength = length;
      foundTlv = true;
      break;
    }
    pos += length;
  }
  if (!foundTlv) {
    resultStatus = "NO NDEF MESSAGE FOUND";
    return false;
  }
  if (messageLength == 0) {
    resultStatus = "EMPTY NDEF MESSAGE";
    return false;
  }

  const uint16_t messageEnd = pos + messageLength;
  bool firstRecord = true;
  bool sawMessageEnd = false;
  bool foundSupportedRecord = false;
  uint8_t recordCount = 0;
  while (pos < messageEnd) {
    if (messageEnd - pos < 2) {
      resultStatus = "NDEF RECORD HEADER TRUNCATED";
      return false;
    }
    const uint8_t header = data[pos++];
    const bool messageBegin = (header & 0x80) != 0;
    const bool messageEndFlag = (header & 0x40) != 0;
    const bool chunked = (header & 0x20) != 0;
    const bool shortRecord = (header & 0x10) != 0;
    const bool hasId = (header & 0x08) != 0;
    const uint8_t tnf = header & 0x07;
    if (chunked || messageBegin != firstRecord || tnf == 0x07) {
      resultStatus = "UNSUPPORTED OR INVALID NDEF RECORD";
      return false;
    }
    const uint8_t typeLength = data[pos++];
    uint32_t payloadLength = 0;
    if (shortRecord) {
      if (pos >= messageEnd) {
        resultStatus = "NDEF SHORT LENGTH TRUNCATED";
        return false;
      }
      payloadLength = data[pos++];
    } else {
      if (messageEnd - pos < 4) {
        resultStatus = "NDEF LONG LENGTH TRUNCATED";
        return false;
      }
      payloadLength = ((uint32_t)data[pos] << 24) | ((uint32_t)data[pos + 1] << 16) |
                      ((uint32_t)data[pos + 2] << 8) | data[pos + 3];
      pos += 4;
    }
    uint8_t idLength = 0;
    if (hasId) {
      if (pos >= messageEnd) {
        resultStatus = "NDEF ID LENGTH TRUNCATED";
        return false;
      }
      idLength = data[pos++];
    }
    if ((uint32_t)pos + typeLength + idLength + payloadLength > messageEnd) {
      resultStatus = "NDEF RECORD TRUNCATED";
      return false;
    }
    const uint16_t typePos = pos;
    pos += typeLength + idLength;
    const uint16_t payloadPos = pos;

    if (tnf == 0x01 && typeLength == 1 && data[typePos] == 'T' && payloadLength >= 1) {
      const uint8_t textStatus = data[payloadPos];
      if (textStatus & 0x80) {
        resultStatus = "UTF-16 NDEF TEXT NOT SUPPORTED";
        return false;
      }
      const uint8_t languageLength = textStatus & 0x3F;
      if ((uint32_t)1 + languageLength > payloadLength) {
        resultStatus = "INVALID NDEF TEXT RECORD";
        return false;
      }
      const uint16_t textPos = payloadPos + 1 + languageLength;
      const uint32_t textLength = payloadLength - 1 - languageLength;
      if (!foundSupportedRecord) {
        displayText = "";
        for (uint32_t i = 0; i < textLength && i < 60; ++i) {
          const uint8_t c = data[textPos + i];
          if (c >= 0x20 || c >= 0x80) displayText += (char)c;
        }
        if (!displayText.length()) displayText = "(EMPTY TEXT)";
        resultStatus = "NDEF TEXT";
        foundSupportedRecord = true;
      }
    }

    if (tnf == 0x01 && typeLength == 1 && data[typePos] == 'U' && payloadLength >= 1) {
      static const char* prefixes[] = {
        "", "http://www.", "https://www.", "http://", "https://",
        "tel:", "mailto:", "ftp://anonymous:anonymous@", "ftp://ftp.",
        "ftps://", "sftp://", "smb://", "nfs://", "ftp://",
        "dav://", "news:", "telnet://", "imap:", "rtsp://",
        "urn:", "pop:", "sip:", "sips:", "tftp:", "btspp://",
        "btl2cap://", "btgoep://", "tcpobex://", "irdaobex://",
        "file://", "urn:epc:id:", "urn:epc:tag:", "urn:epc:pat:",
        "urn:epc:raw:", "urn:epc:", "urn:nfc:"
      };
      if (!foundSupportedRecord) {
        const uint8_t prefix = data[payloadPos];
        displayText = prefix < (sizeof(prefixes) / sizeof(prefixes[0])) ? String(prefixes[prefix]) : String("");
        for (uint32_t i = 1; i < payloadLength && displayText.length() < 80; ++i) {
          const uint8_t c = data[payloadPos + i];
          if (c >= 0x20 && c <= 0x7E) displayText += (char)c;
        }
        resultStatus = "NDEF URI";
        foundSupportedRecord = true;
      }
    }

    pos += payloadLength;
    firstRecord = false;
    if (recordCount < 255) ++recordCount;
    if (messageEndFlag) {
      sawMessageEnd = true;
      break;
    }
  }
  if (!sawMessageEnd) {
    resultStatus = "NDEF END RECORD MISSING";
    return false;
  }
  if (pos != messageEnd) {
    resultStatus = "NDEF TRAILING DATA";
    return false;
  }
  if (foundSupportedRecord) {
    resultStatus += String(" / ") + String(recordCount) + " RECORDS";
    return true;
  }
  resultStatus = String("NDEF ") + String(recordCount) + " RECORDS - NO TEXT OR URL";
  displayText = "OTHER RECORD TYPE";
  return true;
}

bool nfcApdu(const uint8_t *command, uint8_t commandLength, uint8_t *response, uint8_t &responseLength) {
  responseLength = 40;
  return nfc.inDataExchange(const_cast<uint8_t*>(command), commandLength, response, &responseLength) &&
         responseLength >= 2 && response[responseLength - 2] == 0x90 &&
         response[responseLength - 1] == 0x00;
}

// Read-only NFC Forum Type 4A NDEF access using standard SELECT/READ BINARY APDUs.
// The PN532 library's inDataExchange sends APDUs to the already selected ISO14443A tag.
bool readType4Ndef(String &displayText, String &resultStatus) {
  uint8_t response[40] = {0};
  uint8_t responseLength = sizeof(response);
  const uint8_t selectApp[] = {0x00,0xA4,0x04,0x00,0x07,0xD2,0x76,0x00,0x00,0x85,0x01,0x01,0x00};
  if (!nfcApdu(selectApp,sizeof(selectApp),response,responseLength)) {
    resultStatus = "TYPE 4 NDEF APP NOT FOUND";
    return false;
  }
  const uint8_t selectCc[] = {0x00,0xA4,0x00,0x0C,0x02,0xE1,0x03};
  responseLength = sizeof(response);
  if (!nfcApdu(selectCc,sizeof(selectCc),response,responseLength)) {
    resultStatus = "TYPE 4 CC FILE NOT FOUND";
    return false;
  }
  const uint8_t readCc[] = {0x00,0xB0,0x00,0x00,0x0F};
  responseLength = sizeof(response);
  if (!nfcApdu(readCc,sizeof(readCc),response,responseLength) || responseLength < 17) {
    resultStatus = "TYPE 4 CC READ FAILED";
    return false;
  }
  const uint16_t ccLength = ((uint16_t)response[0] << 8) | response[1];
  if (ccLength < 7 || ccLength > 32) {
    resultStatus = "TYPE 4 CC LENGTH UNSUPPORTED";
    return false;
  }
  const uint8_t mappingVersion = response[2];
  const uint16_t maxReadLength = ((uint16_t)response[3] << 8) | response[4];
  if ((mappingVersion >> 4) < 2 || (mappingVersion >> 4) > 3 || maxReadLength == 0) {
    resultStatus = "TYPE 4 CC VERSION OR MLE UNSUPPORTED";
    return false;
  }
  uint8_t ccData[32] = {0};
  const uint16_t firstCcBytes = min((uint16_t)15, ccLength);
  memcpy(ccData, response, firstCcBytes);
  if (ccLength > firstCcBytes) {
    const uint8_t remaining = (uint8_t)(ccLength - firstCcBytes);
    const uint8_t readCcRemainder[] = {0x00,0xB0,0x00,0x0F,remaining};
    responseLength = sizeof(response);
    if (!nfcApdu(readCcRemainder,sizeof(readCcRemainder),response,responseLength) ||
        responseLength < remaining + 2) {
      resultStatus = "TYPE 4 CC READ INCOMPLETE";
      return false;
    }
    memcpy(ccData + firstCcBytes, response, remaining);
  }

  uint16_t ndefFileId = 0;
  uint16_t maxNdefSize = 0;
  bool ndefReadable = false;
  for (uint16_t p = 7; p < ccLength;) {
    const uint8_t tlvType = ccData[p++];
    if (tlvType == 0x00) continue; // NULL TLV
    if (tlvType == 0xFE) break;    // Terminator TLV
    if (p >= ccLength) {
      resultStatus = "TYPE 4 CC TLV TRUNCATED";
      return false;
    }
    const uint8_t tlvLength = ccData[p++];
    if ((uint16_t)(p + tlvLength) > ccLength) {
      resultStatus = "TYPE 4 CC TLV TRUNCATED";
      return false;
    }
    if (tlvType == 0x04 && tlvLength == 6) {
      ndefFileId = ((uint16_t)ccData[p] << 8) | ccData[p + 1];
      maxNdefSize = ((uint16_t)ccData[p + 2] << 8) | ccData[p + 3];
      ndefReadable = ccData[p + 4] == 0x00;
      break;
    }
    p += tlvLength;
  }
  if (!ndefFileId || maxNdefSize < 2) {
    resultStatus = "TYPE 4 NDEF FILE NOT DECLARED";
    return false;
  }
  if (!ndefReadable) {
    resultStatus = "TYPE 4 NDEF FILE NOT READABLE";
    return false;
  }
  const uint8_t selectNdef[] = {0x00,0xA4,0x00,0x0C,0x02,(uint8_t)(ndefFileId >> 8),(uint8_t)ndefFileId};
  responseLength = sizeof(response);
  if (!nfcApdu(selectNdef,sizeof(selectNdef),response,responseLength)) {
    resultStatus = "TYPE 4 NDEF FILE SELECT FAILED";
    return false;
  }
  const uint8_t readLength[] = {0x00,0xB0,0x00,0x00,0x02};
  responseLength = sizeof(response);
  if (!nfcApdu(readLength,sizeof(readLength),response,responseLength) || responseLength < 4) {
    resultStatus = "TYPE 4 NDEF LENGTH READ FAILED";
    return false;
  }
  const uint16_t ndefLength = ((uint16_t)response[0] << 8) | response[1];
  if (!ndefLength || ndefLength > 192 || ndefLength + 2 > maxNdefSize) {
    resultStatus = "TYPE 4 NDEF SIZE UNSUPPORTED";
    return false;
  }
  uint8_t message[192] = {0};
  uint16_t offset = 0;
  const uint16_t safeReadChunk = min((uint16_t)32, maxReadLength);
  while (offset < ndefLength) {
    const uint8_t amount = (uint8_t)min(safeReadChunk,(uint16_t)(ndefLength-offset));
    const uint16_t fileOffset = offset + 2;
    const uint8_t readChunk[] = {0x00,0xB0,(uint8_t)(fileOffset >> 8),(uint8_t)fileOffset,amount};
    responseLength = sizeof(response);
    if (!nfcApdu(readChunk,sizeof(readChunk),response,responseLength) || responseLength < amount + 2) {
      resultStatus = "TYPE 4 NDEF DATA READ FAILED";
      return false;
    }
    memcpy(message + offset,response,amount);
    offset += amount;
  }

  uint16_t pos = 0;
  bool firstRecord = true;
  bool sawEnd = false;
  bool found = false;
  uint8_t records = 0;
  while (pos < ndefLength) {
    const uint8_t header = message[pos++];
    const bool mb = (header & 0x80) != 0;
    const bool me = (header & 0x40) != 0;
    const bool chunked = (header & 0x20) != 0;
    const bool sr = (header & 0x10) != 0;
    const bool il = (header & 0x08) != 0;
    const uint8_t tnf = header & 7;
    if (chunked || mb != firstRecord || tnf == 0x07 || pos >= ndefLength) {
      resultStatus = "TYPE 4 NDEF RECORD INVALID";
      return false;
    }
    const uint8_t typeLength = message[pos++];
    uint32_t payloadLength = 0;
    if (sr) {
      if (pos >= ndefLength) { resultStatus = "TYPE 4 NDEF SHORT LENGTH TRUNCATED"; return false; }
      payloadLength = message[pos++];
    } else {
      if (pos + 4 > ndefLength) { resultStatus = "TYPE 4 NDEF LONG LENGTH TRUNCATED"; return false; }
      payloadLength = ((uint32_t)message[pos] << 24) | ((uint32_t)message[pos+1] << 16) |
                      ((uint32_t)message[pos+2] << 8) | message[pos+3];
      pos += 4;
    }
    uint8_t idLength = 0;
    if (il) {
      if (pos >= ndefLength) { resultStatus = "TYPE 4 NDEF ID LENGTH TRUNCATED"; return false; }
      idLength = message[pos++];
    }
    if ((uint32_t)pos + typeLength + idLength + payloadLength > ndefLength) {
      resultStatus = "TYPE 4 NDEF RECORD TRUNCATED";
      return false;
    }
    const uint16_t typePos = pos;
    pos += typeLength + idLength;
    const uint16_t payloadPos = pos;
    if (!found && tnf == 1 && typeLength == 1 && message[typePos] == 'T' && payloadLength >= 1) {
      const uint8_t status = message[payloadPos];
      const uint8_t langLength = status & 0x3F;
      if ((status & 0x80) || 1U + langLength > payloadLength) {
        resultStatus = "TYPE 4 TEXT ENCODING UNSUPPORTED";
        return false;
      }
      displayText = "";
      for (uint32_t i = 1U + langLength; i < payloadLength && displayText.length() < 76; ++i) {
        const uint8_t c = message[payloadPos+i];
        if (c >= 0x20 || c >= 0x80) displayText += (char)c;
      }
      resultStatus = "TYPE 4 NDEF TEXT";
      found = true;
    } else if (!found && tnf == 1 && typeLength == 1 && message[typePos] == 'U' && payloadLength >= 1) {
      static const char* uriPrefixes[] = {
        "", "http://www.", "https://www.", "http://", "https://", "tel:", "mailto:",
        "ftp://anonymous:anonymous@", "ftp://ftp.", "ftps://", "sftp://", "smb://",
        "nfs://", "ftp://", "dav://", "news:", "telnet://", "imap:", "rtsp://",
        "urn:", "pop:", "sip:", "sips:", "tftp:", "btspp://", "btl2cap://",
        "btgoep://", "tcpobex://", "irdaobex://", "file://", "urn:epc:id:",
        "urn:epc:tag:", "urn:epc:pat:", "urn:epc:raw:", "urn:epc:", "urn:nfc:"
      };
      const uint8_t prefix = message[payloadPos];
      displayText = prefix < (sizeof(uriPrefixes) / sizeof(uriPrefixes[0])) ? String(uriPrefixes[prefix]) : String("");
      for (uint32_t i=1;i<payloadLength && displayText.length()<76;i++) {
        const uint8_t c=message[payloadPos+i];
        if (c>=0x20 && c<=0x7E) displayText+=(char)c;
      }
      resultStatus = "TYPE 4 NDEF URI";
      found = true;
    }
    pos += payloadLength;
    firstRecord = false;
    if (records < 255) ++records;
    if (me) { sawEnd = true; break; }
  }
  if (!sawEnd) {
    resultStatus = "TYPE 4 NDEF END MISSING";
    return false;
  }
  if (pos != ndefLength) {
    resultStatus = "TYPE 4 NDEF TRAILING DATA";
    return false;
  }
  if (!found) displayText = "OTHER NDEF RECORD";
  resultStatus += String(" / ") + String(records) + " RECORDS";
  return true;
}

void pollNfc() {
  if (!nfcReady || millis()-nfcLastPoll<300) return;
  nfcLastPoll=millis();
  uint8_t uid[7]={0};
  uint8_t uidLength=0;
  if (nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A,uid,&uidLength,80)) {
    String value;
    for (uint8_t i=0;i<uidLength;i++) {
      if (uid[i]<0x10) value+='0';
      value+=String(uid[i],HEX);
      if (i+1<uidLength) value+=':';
    }
    value.toUpperCase();
    nfcUidText=value;
    if (!nfcTagPresent) {
      nfcNdefText="NDEF NOT READ";
      nfcNdefStatus="READING NDEF...";
      if (!readType2Ndef(nfcNdefText,nfcNdefStatus)) {
        String type4Text, type4Status;
        if (readType4Ndef(type4Text,type4Status)) {
          nfcNdefText=type4Text;
          nfcNdefStatus=type4Status;
        } else if (nfcNdefStatus=="NOT A TYPE 2 NDEF TAG" ||
                   nfcNdefStatus=="TYPE 2 CC READ FAILED") {
          nfcNdefText=type4Text;
          nfcNdefStatus=type4Status;
        }
      }
    }
    nfcTagPresent=true;
    statusText="TAG READ - UID + NDEF CHECK";
  } else {
    nfcTagPresent=false;
    if (nfcUidText=="NO TAG READ") statusText="READY - PLACE YOUR TAG";
    else statusText="TAG REMOVED - READY";
  }
}
const char* items[]={"WI-FI DISCOVERY","BLUETOOTH","NFC TAG READER","IR REMOTE","CC1101 STATUS","NRF24 STATUS","SD CARD","UTILITY SETTINGS"};
void header(TFT_eSPI&t,const char*title){GlassUI::header(t,title);}
void scanWifi(){WiFi.mode(WIFI_STA);WiFi.disconnect(false,false);networkCount=-1;scanActive=true;if(WiFi.scanNetworks(true,true)==WIFI_SCAN_FAILED){scanActive=false;statusText="SCAN START FAILED";}else statusText="SCANNING LOCAL WI-FI...";}
String sdBaseName(const char* raw){String name=String(raw);int slash=name.lastIndexOf('/');if(slash>=0)name=name.substring(slash+1);return name;}
void listSdDirectory(){
  fileCount=0;
  if(!sdReady)return;
  File dir=SD.open(sdCurrentPath.c_str(),FILE_READ);
  if(!dir || !dir.isDirectory()){if(dir)dir.close();statusText="FOLDER OPEN FAILED";return;}
  File entry=dir.openNextFile();
  while(entry && fileCount<16){
    String name=sdBaseName(entry.name());
    if(name.length()){
      fileNames[fileCount]=name;
      fileIsDir[fileCount]=entry.isDirectory();
      fileSizes[fileCount]=entry.isDirectory()?0:entry.size();
      ++fileCount;
    }
    entry.close();
    entry=dir.openNextFile();
  }
  dir.close();
  cursor=0;
  statusText=String(fileCount)+" ITEMS / READ ONLY";
}
bool sdTextExtension(const String &name){
  String lower=name;lower.toLowerCase();
  return lower.endsWith(".txt")||lower.endsWith(".md")||lower.endsWith(".csv")||
         lower.endsWith(".json")||lower.endsWith(".log")||lower.endsWith(".ini")||
         lower.endsWith(".cfg")||lower.endsWith(".xml");
}
void openSdSelection(){
  if(cursor<0||cursor>=fileCount)return;
  String path=sdCurrentPath;
  if(path!="/")path+="/";
  path+=fileNames[cursor];
  if(fileIsDir[cursor]){
    if(sdCurrentPath.length()+fileNames[cursor].length()+1>96){statusText="FOLDER PATH LIMIT";return;}
    if(sdCurrentPath!="/")sdCurrentPath+="/";
    sdCurrentPath+=fileNames[cursor];
    listSdDirectory();
    return;
  }
  if(!sdTextExtension(fileNames[cursor])){statusText="PREVIEW SUPPORTS TEXT FILES";return;}
  File file=SD.open(path.c_str(),FILE_READ);
  if(!file||file.isDirectory()){if(file)file.close();statusText="FILE OPEN FAILED";return;}
  sdPreview="";
  const size_t limit=384;
  while(file.available()&&sdPreview.length()<limit){
    int ch=file.read();if(ch<0)break;
    if(ch==0){sdPreview="[BINARY CONTENT NOT PREVIEWED]";break;}
    sdPreview+=(char)ch;
  }
  file.close();
  if(sdPreview.length()==limit)sdPreview+="\n[PREVIEW LIMITED]";
  sdViewingText=true;
  cursor=0;
  statusText="READ-ONLY TEXT PREVIEW";
}
void sdGoParent(){
  if(sdCurrentPath=="/")return;
  int slash=sdCurrentPath.lastIndexOf('/');
  if(slash<=0)sdCurrentPath="/";
  else sdCurrentPath=sdCurrentPath.substring(0,slash);
  listSdDirectory();
}
}
void Utilities::begin(){page=HUB;cursor=0;opened=true;scanActive=false;networkCount=-1;sdReady=false;settingsView=SETTINGS_MENU;settingsCursor=0;}
bool Utilities::isOpen(){return opened;}
void Utilities::move(int d){
int bleVisible=0;
if(page==BT_PAGE){portENTER_CRITICAL(&bleMux);bleVisible=bleCount;portEXIT_CRITICAL(&bleMux);}
int sdPages=max(1,((int)sdPreview.length()+195)/196);
if(page==SETTINGS_PAGE){if(settingsView==SETTINGS_MENU)settingsCursor=(settingsCursor+d+3)%3;return;}
 int n=page==HUB?8:page==WIFI_PAGE&&networkCount>0?min(networkCount,5):page==BT_PAGE&&bleVisible>0?bleVisible:page==SD_PAGE&&sdViewingText?sdPages:page==SD_PAGE&&fileCount>0?fileCount:1;
cursor=(cursor+d+n)%n;
}
void Utilities::select(){if(page==SETTINGS_PAGE){if(settingsView==SETTINGS_MENU){settingsView=settingsCursor==0?DEVICE_INFO_VIEW:settingsCursor==1?MODULE_STATUS_VIEW:CONTROLS_VIEW;cursor=0;}return;}if(page==IR_PAGE){if(!irReady)initIr();else{irCaptured=false;irDurationCount=0;irStatus="LISTENING - PRESS REMOTE BUTTON";}return;}if(page==CC_PAGE){checkCc1101();statusText=cc1101Status;return;}if(page==NRF_PAGE){checkNrf24();statusText=nrf24Diagnostic;return;}if(page==NFC_PAGE){if(!nfcReady)initNfc();else{nfcTagPresent=false;nfcUidText="NO TAG READ";nfcNdefText="NDEF NOT READ";nfcNdefStatus="PLACE A TYPE 2 OR TYPE 4A TAG";statusText="READY - PLACE YOUR TAG";}return;}if(page==BT_PAGE){if(scanActive){stopBleScan();statusText="SCAN STOPPED";}else startBleScan();return;}if(page==SD_PAGE){if(sdReady){if(sdViewingText){statusText="USE BACK TO RETURN TO FILES";}else openSdSelection();}return;}if(page!=HUB)return;switch(cursor){case 0:page=WIFI_PAGE;scanWifi();break;case 1:page=BT_PAGE;startBleScan();break;case 2:page=NFC_PAGE;initNfc();break;case 3:page=IR_PAGE;initIr();statusText=irStatus;break;case 4:page=CC_PAGE;statusText="CHECKING CC1101...";checkCc1101();statusText=cc1101Status;break;case 5:page=NRF_PAGE;statusText="CHECKING NRF24...";checkNrf24();statusText=nrf24Diagnostic;break;case 6:page=SD_PAGE;pinMode(Board::CC1101_CS,OUTPUT);pinMode(Board::NRF24_CS,OUTPUT);pinMode(Board::DISPLAY_CS,OUTPUT);digitalWrite(Board::CC1101_CS,HIGH);digitalWrite(Board::NRF24_CS,HIGH);digitalWrite(Board::DISPLAY_CS,HIGH);SPI.begin(Board::DISPLAY_SCLK,Board::DISPLAY_MISO,Board::DISPLAY_MOSI);sdReady=SD.begin(Board::SD_CS,SPI);sdCurrentPath="/";sdViewingText=false;sdPreview="";if(sdReady)listSdDirectory();else statusText="SD MOUNT FAILED";break;case 7:page=SETTINGS_PAGE;statusText="SAFE UTILITY SETTINGS";break;}cursor=0;}
void Utilities::back(){
  if(page==SETTINGS_PAGE){if(settingsView!=SETTINGS_MENU){settingsView=SETTINGS_MENU;settingsCursor=0;}else{page=HUB;cursor=0;}return;}
  if(page==HUB){opened=false;return;}
  if(page==WIFI_PAGE){WiFi.scanDelete();scanActive=false;}
  if(page==BT_PAGE)stopBleScan();
  if(page==IR_PAGE&&irReceiver){irReceiver->disableIRIn();irReady=false;}
  if(page==SD_PAGE){
    if(sdViewingText){sdViewingText=false;sdPreview="";statusText="READ-ONLY FILE LIST";}
    else if(sdCurrentPath!="/"){sdGoParent();return;}
    else{page=HUB;cursor=0;return;}
    cursor=0;return;
  }
  page=HUB;cursor=0;
}
void Utilities::tick(){
if(page==WIFI_PAGE&&scanActive){int n=WiFi.scanComplete();if(n>=0){networkCount=n;scanActive=false;statusText=String(n)+" NETWORKS FOUND";}else if(n==WIFI_SCAN_FAILED){scanActive=false;statusText="SCAN FAILED";}}
if(page==NFC_PAGE)pollNfc();
if(page==IR_PAGE)pollIr();
if(page==BT_PAGE&&scanActive&&bleScanner&&!bleScanner->isScanning()){
  scanActive=false; portENTER_CRITICAL(&bleMux); uint8_t found=bleCount; portEXIT_CRITICAL(&bleMux);
  statusText=String(found)+" BLE DEVICES FOUND";
}
}
void Utilities::draw(TFT_eSPI&t){if(page==HUB){header(t,"SELECT MODULE");for(int i=0;i<8;i++){int y=45+i*13;GlassUI::glassButton(t,5,y-1,t.width()-10,16,i==cursor);if(i==cursor)t.setTextColor(TFT_WHITE,0x294B);else t.setTextColor(GlassUI::MUTED,TFT_BLACK);t.drawString(String(i==cursor?"> ":"  ")+items[i],10,y,1);}t.setTextColor(GlassUI::PURPLE,TFT_BLACK);t.drawString("ROTATE: MOVE  PRESS: OPEN",8,t.height()-13,1);return;}
const char*title=page==WIFI_PAGE?"WI-FI":page==BT_PAGE?"BLUETOOTH":page==NFC_PAGE?"NFC":page==IR_PAGE?"INFRARED":page==CC_PAGE?"CC1101":page==NRF_PAGE?"NRF24":page==SD_PAGE?"SD CARD":"SETTINGS / STATUS";header(t,title);t.setTextColor(TFT_WHITE,TFT_BLACK);
if(page==SETTINGS_PAGE){
 if(settingsView==SETTINGS_MENU){const char* options[]={"DEVICE INFORMATION","MODULE STATUS","CONTROLS / ABOUT"};for(int i=0;i<3;i++){int y=61+i*25;GlassUI::glassButton(t,5,y-2,t.width()-10,21,i==settingsCursor);if(i==settingsCursor)t.setTextColor(TFT_WHITE,0x294B);else t.setTextColor(GlassUI::TEXT,TFT_BLACK);t.drawString(String(i==settingsCursor?"> ":"  ")+options[i],10,y,2);}t.setTextColor(GlassUI::PURPLE,TFT_BLACK);t.drawString("ROTATE: MOVE  PRESS: OPEN",8,t.height()-13,1);}
 else if(settingsView==DEVICE_INFO_VIEW){t.setTextColor(GlassUI::PURPLE,TFT_BLACK);t.drawString("ESP32-S3 DEVICE",8,51,1);t.setTextColor(TFT_WHITE,TFT_BLACK);t.drawString(String("CHIP: ")+ESP.getChipModel(),8,67,1);t.drawString(String("CPU: ")+String(ESP.getCpuFreqMHz())+" MHz",8,82,1);t.drawString(String("FLASH: ")+String(ESP.getFlashChipSize()/1048576)+" MB",8,97,1);t.drawString(String("PSRAM: ")+String(ESP.getPsramSize()/1048576)+" MB",8,112,1);t.drawString(String("FREE HEAP: ")+String(ESP.getFreeHeap()/1024)+" KB",8,127,1);t.drawString(String("SDK: ")+ESP.getSdkVersion(),8,142,1);t.setTextColor(GlassUI::PURPLE,TFT_BLACK);t.drawString("BACK: SETTINGS",8,t.height()-13,1);}
 else if(settingsView==MODULE_STATUS_VIEW){t.setTextColor(TFT_WHITE,TFT_BLACK);t.drawString(String("SD CARD: ")+(sdReady?"MOUNTED":"NOT MOUNTED"),8,53,1);t.drawString(String("PN532 NFC: ")+(nfcReady?"READY":"NOT CHECKED / OFFLINE"),8,69,1);t.drawString(String("BLE: ")+(bleInitialized?"INITIALIZED":"NOT STARTED"),8,85,1);t.drawString(String("IR RX: ")+(irReady?"LISTENING":"NOT ACTIVE"),8,101,1);t.drawString(String("CC1101: ")+(cc1101Checked?cc1101Status:"NOT CHECKED"),8,117,1);t.drawString(String("NRF24: ")+(nrf24Checked?nrf24Diagnostic:"NOT CHECKED"),8,133,1);t.setTextColor(GlassUI::PURPLE,TFT_BLACK);t.drawString("BACK: SETTINGS",8,t.height()-13,1);}
 else {t.setTextColor(TFT_WHITE,TFT_BLACK);t.drawString("ROTATE ENCODER: MOVE",8,58,1);t.drawString("PRESS ENCODER: SELECT",8,76,1);t.drawString("USER BUTTON: BACK",8,94,1);t.drawString("UTILITIES ARE LOCAL-FIRST",8,116,1);t.drawString("RADIO PAGES: STATUS ONLY",8,132,1);t.setTextColor(GlassUI::PURPLE,TFT_BLACK);t.drawString("BACK: SETTINGS",8,t.height()-13,1);}
 return;
}
if(page==NFC_PAGE){
  t.setTextColor(TFT_WHITE,TFT_BLACK);
  t.drawString(nfcReady?"PN532 READY - PLACE TAG":"CHECK PN532 CONNECTION",8,53,1);
  t.setTextColor(GlassUI::PURPLE,TFT_BLACK);
  t.drawString(nfcTagPresent?"TAG UID:":(nfcUidText=="NO TAG READ"?"TAG STATUS:":"LAST UID:"),8,69,1);
  t.setTextColor(TFT_WHITE,TFT_BLACK);
  t.drawString(nfcUidText.substring(0,24),8,82,1);
  t.setTextColor(GlassUI::PURPLE,TFT_BLACK);
  t.drawString(nfcNdefStatus.substring(0,40),8,101,1);
  t.setTextColor(TFT_WHITE,TFT_BLACK);
  t.drawString(nfcNdefText.substring(0,40),8,118,1);
  t.drawString(nfcNdefText.length()>40?nfcNdefText.substring(40,80):"",8,132,1);
  t.setTextColor(GlassUI::MUTED,TFT_BLACK);
  t.drawString("TYPE 2 / TYPE 4A - READ ONLY",8,t.height()-13,1);
  return;
}
if(page==BT_PAGE){
  BleEntry snapshot[BLE_LIMIT]{}; uint8_t count=0;
  portENTER_CRITICAL(&bleMux); count=bleCount; memcpy(snapshot,bleEntries,sizeof(snapshot)); portEXIT_CRITICAL(&bleMux);
  if(count==0){t.drawString(scanActive?"LISTENING FOR BLE...":"NO DEVICES FOUND",8,59,2);}
  for(int i=0;i<count;i++){
    int y=53+i*19;
    if(i==cursor){GlassUI::glassButton(t,5,y-1,t.width()-10,17,true);t.setTextColor(TFT_WHITE,0x294B);}else t.setTextColor(GlassUI::TEXT,TFT_BLACK);
    String label=String(snapshot[i].name).substring(0,17)+" "+String(snapshot[i].rssi)+"dBm";
    t.drawString(label,9,y,1);
  }
  t.setTextColor(GlassUI::PURPLE,TFT_BLACK);t.drawString(scanActive?"PRESS: STOP SCAN":"PRESS: SCAN AGAIN",8,t.height()-25,1);
  t.setTextColor(GlassUI::MUTED,TFT_BLACK);t.drawString("PASSIVE / LOCAL / NO CONNECT",8,t.height()-13,1);
  return;
}
if(page==CC_PAGE){
  t.setTextColor(TFT_WHITE,TFT_BLACK);
  t.drawString(cc1101Checked?cc1101Status:"NOT CHECKED",8,55,1);
  t.setTextColor(GlassUI::PURPLE,TFT_BLACK);
  t.drawString(String("PARTNUM: 0x")+String(cc1101Partnum,HEX),8,82,2);
  t.drawString(String("VERSION: 0x")+String(cc1101Version,HEX),8,108,2);
  t.setTextColor(GlassUI::MUTED,TFT_BLACK);
  t.drawString("READ-ONLY SPI DIAGNOSTICS",8,t.height()-25,1);
  t.drawString("NO RF TRANSMIT / NO CONFIG",8,t.height()-13,1);
  return;
}
if(page==NRF_PAGE){
  t.setTextColor(TFT_WHITE,TFT_BLACK);
  t.drawString(nrf24Checked?nrf24Diagnostic:"NOT CHECKED",8,55,1);
  t.setTextColor(GlassUI::PURPLE,TFT_BLACK);
  t.drawString(String("STATUS: 0x")+String(nrf24Status,HEX),8,83,2);
  t.setTextColor(GlassUI::MUTED,TFT_BLACK);
  t.drawString("READ-ONLY SPI DIAGNOSTICS",8,t.height()-25,1);
  t.drawString("PRESS: CHECK AGAIN / NO TX",8,t.height()-13,1);
  return;
}
if(page==IR_PAGE){
  t.setTextColor(TFT_WHITE,TFT_BLACK);
  t.drawString(irReady?"POINT YOUR OWN REMOTE":"IR RECEIVER OFF",8,55,1);
  t.setTextColor(GlassUI::PURPLE,TFT_BLACK);
  t.drawString(irStatus.substring(0,25),8,79,2);
  t.setTextColor(GlassUI::TEXT,TFT_BLACK);
  t.drawString(String("PROTOCOL: ")+irProtocol.substring(0,15),8,108,1);
  t.drawString(String("TIMINGS: ")+String(irDurationCount),8,126,1);
  t.setTextColor(GlassUI::MUTED,TFT_BLACK);
  t.drawString("LEARN ONLY / NO TRANSMIT",8,t.height()-25,1);
  t.drawString("PRESS: LEARN AGAIN",8,t.height()-13,1);
  return;
}
if(page==WIFI_PAGE&&networkCount>=0){for(int i=0;i<min(networkCount,5);i++){int y=55+i*19;if(i==cursor){t.fillRoundRect(5,y-1,t.width()-10,17,3,0x294B);t.setTextColor(TFT_WHITE,0x294B);}else t.setTextColor(GlassUI::TEXT,TFT_BLACK);String ssid=WiFi.SSID(i);if(!ssid.length())ssid="<hidden network>";t.drawString(ssid.substring(0,27),10,y,1);}}
else if(page==SD_PAGE&&sdReady){
  if(sdViewingText){
    t.setTextColor(GlassUI::PURPLE,TFT_BLACK);t.drawString("TEXT PREVIEW / READ ONLY",8,51,1);
    int start=min((int)sdPreview.length(),cursor*196);int row=0;
    if(cursor>0){int nextLine=sdPreview.indexOf('\n',start);if(nextLine>=0)start=nextLine+1;}
    while(start<(int)sdPreview.length()&&row<7){
      int end=sdPreview.indexOf('\n',start);if(end<0)end=sdPreview.length();
      String line=sdPreview.substring(start,end);
      while(line.length()>28&&row<7){t.setTextColor(TFT_WHITE,TFT_BLACK);t.drawString(line.substring(0,28),8,68+row*17,1);line=line.substring(28);++row;}
      if(row<7){t.setTextColor(TFT_WHITE,TFT_BLACK);t.drawString(line,8,68+row*17,1);++row;}
      start=end+1;
    }
    if(sdPreview.length()==0)t.drawString("(EMPTY FILE)",8,70,1);
    t.setTextColor(GlassUI::PURPLE,TFT_BLACK);
    t.drawString("ROTATE: SCROLL  BACK: FILES",8,t.height()-13,1);
  }else{
    t.setTextColor(GlassUI::PURPLE,TFT_BLACK);t.drawString(sdCurrentPath.substring(0,27),8,50,1);
    int first=max(0,min(cursor-4,(int)fileCount-5));
    for(int i=first;i<min((int)fileCount,first+5);i++){
      int y=68+(i-first)*17;
      if(i==cursor){GlassUI::glassButton(t,5,y-1,t.width()-10,16,true);t.setTextColor(TFT_WHITE,0x294B);}else t.setTextColor(GlassUI::TEXT,TFT_BLACK);
      String label=(fileIsDir[i]?"[DIR] ":"[FILE] ")+fileNames[i];
      if(!fileIsDir[i])label+=" "+String(fileSizes[i])+"B";
      t.drawString(label.substring(0,29),9,y,1);
    }
    t.setTextColor(GlassUI::MUTED,TFT_BLACK);
    t.drawString("PRESS: OPEN / BACK: UP",8,t.height()-13,1);
  }
}
else{t.drawString(statusText,8,58,2);t.setTextColor(GlassUI::MUTED,TFT_BLACK);if(page==NFC_PAGE)t.drawString("UID READING ENABLED / NDEF LATER",8,88,1);if(page==IR_PAGE)t.drawString("LEARN YOUR OWN REMOTES ONLY",8,88,1);if(page==CC_PAGE)t.drawString("DIAGNOSTICS ONLY - NO TX/REPLAY",8,88,1);if(page==NRF_PAGE)t.drawString("DIAGNOSTICS ONLY - NO PACKET TX",8,88,1);}
t.setTextColor(GlassUI::PURPLE,TFT_BLACK);t.drawString("USER BUTTON: BACK",8,t.height()-13,1);}
