#pragma once
#include <SPI.h>
#include <NMEA2000_mcp.h>
#include <N2kMessages.h>
#include "Pins.h"

#ifndef BW_CAN_MHZ
#define BW_CAN_MHZ 16
#endif
#if BW_CAN_MHZ != 16 && BW_CAN_MHZ != 8
#error "BW_CAN_MHZ must match an 8 or 16 MHz MCP2515 crystal"
#endif
#if !defined(BW_CAN_UNIQUE) || !defined(BW_CAN_MFG) || !defined(BW_CAN_PRODUCT)
#error "Set the verified CAN identity fields in docs/gateway-build.md before enabling BW_CAN"
#endif
static_assert(BW_CAN_UNIQUE > 0 && BW_CAN_UNIQUE < 0x200000UL, "Expected a unique 21-bit serial");
static_assert(BW_CAN_MFG > 0 && BW_CAN_MFG < 2047, "Check the manufacturer code");
static_assert(BW_CAN_PRODUCT > 0 && BW_CAN_PRODUCT < 65535UL, "Check the product code");

class MegaCan : private tNMEA2000_mcp {
  static const uint8_t cs = Pins05::canCS;
  uint8_t rxBudget = 0;

  // With no ISR the pinned driver sends wait_sent frames via trySend on
  // TXB2, never waiting. Keep address claim, heartbeat and fast packets there.
  bool CANSendFrame(unsigned long id, uint8_t len, const uint8_t *data, bool) override {
    return tNMEA2000_mcp::CANSendFrame(id, len, data, true);
  }

  bool CANGetFrame(unsigned long &id, uint8_t &len, uint8_t *data) override {
    if (!rxBudget) return false;
    --rxBudget;
    return tNMEA2000_mcp::CANGetFrame(id, len, data) && len <= 8;
  }

  // The pinned driver's non-fast path uses TXB0 first. Only this class uses
  // that path and only when TXB0 is free. Never cancel management traffic.
  static bool windPending() {
    SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
    digitalWrite(cs, LOW);
    SPI.transfer(MCP_READ);
    SPI.transfer(MCP_TXB0CTRL);
    const uint8_t flags = SPI.transfer(0);
    digitalWrite(cs, HIGH);
    SPI.endTransaction();
    return flags & MCP_TXB_TXREQ_M;
  }

 public:
  MegaCan() : tNMEA2000_mcp(cs, BW_CAN_MHZ == 16 ? MCP_16MHz : MCP_8MHz, 0xff) {}

  bool open() {
    // The pinned driver's CANOpen() is idempotent. Reset the MCP once here
    // before the stack's delayed open scheduler, even if millis() is still 0.
    if (!tNMEA2000_mcp::CANOpen()) return false;
    static const unsigned long pgns[] PROGMEM = {130306UL, 0};
    char serial[11];
    ultoa(BW_CAN_UNIQUE, serial, 10);
    SetN2kCANMsgBufSize(3);
    SetN2kCANSendFrameBufSize(24);
    SetProductInformation(serial, BW_CAN_PRODUCT, "WindBridge05", "0.5", "Mega", 1, 0xffff, 0);
    SetDeviceInformation(BW_CAN_UNIQUE, 132, 25, BW_CAN_MFG);
    SetMode(tNMEA2000::N2km_NodeOnly, 35);
    EnableForward(false);
    ExtendTransmitMessages(pgns);
    // MCP reset has startup delays. Do not retry failed opens in the loop.
    return Open();
  }

  void poll() {
    rxBudget = 4;
    ParseMessages();
  }

  bool ready() { return IsReadyToSend() && !IsAddressClaimStarted(0); }

  bool send(uint8_t sid, float mps, float degrees) {
    if (GetN2kSource() > 251 || windPending()) return false;
    tN2kMsg msg;
    const bool available = sid != 0xff;
    SetN2kPGN130306(msg, sid, available ? mps : N2kDoubleNA,
                    available ? DegToRad(degrees) : N2kDoubleNA, N2kWind_Apparent);
    // A global, single-frame PDU2 PGN. Use the claimed source and submit
    // directly to the non-waiting driver, bypassing the stack's retry FIFO.
    const uint32_t id = (uint32_t(msg.Priority) << 26) | (msg.PGN << 8) | GetN2kSource();
    return tNMEA2000_mcp::CANSendFrame(id, msg.DataLen, msg.Data, false);
  }

  bool cancel() {
    if (!windPending()) return false;
    SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
    digitalWrite(cs, LOW);
    SPI.transfer(MCP_BITMOD);
    SPI.transfer(MCP_TXB0CTRL);
    SPI.transfer(MCP_TXB_TXREQ_M);
    SPI.transfer(0);
    digitalWrite(cs, HIGH);
    SPI.endTransaction();
    return true;
  }
};
