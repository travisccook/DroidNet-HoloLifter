// Host tests for lib/RelayOta/RelayOtaCore.h, the target side of the WCB relay OTA protocol.
// Ported from DroidNet-FlthyHPs test/host/test_ota_core.cpp (58 checks) to Unity, for the
// classic ESP32 (chip family 0) and the HoloLifter image marker.
// Copyright (c) 2026 Travis Cook. SPDX-License-Identifier: MIT
#include <unity.h>
#include <string.h>
#include <vector>
#include "RelayOtaCore.h"
#include "OtaLock.h"

using namespace relayota;

static constexpr uint8_t FAMILY = 0;        // classic ESP32: this board
static constexpr uint8_t OTHER_FAMILY = 1;  // ESP32-S3: a FlthyHPs or PSI Pro image

struct FakeFlash {
  uint32_t slot = 1966080;
  bool failBegin = false, failWrite = false, failEnd = false;
  int beginCalls = 0, writeCalls = 0, endCalls = 0, abortCalls = 0;
  std::vector<uint8_t> bytes;
  uint32_t slotSize() { return slot; }
  bool begin(uint32_t) { beginCalls++; bytes.clear(); return !failBegin; }
  bool write(const uint8_t* d, uint16_t n) {
    writeCalls++; if (failWrite) return false; bytes.insert(bytes.end(), d, d + n); return true;
  }
  bool end() { endCalls++; return !failEnd; }
  void abort() { abortCalls++; }
};

static CtrlPkt ctrl(uint8_t type, uint8_t target, uint8_t source, uint8_t family,
                    uint16_t session, uint32_t size, const char* pw = "pw") {
  CtrlPkt p; memset(&p, 0, sizeof p);
  strncpy(p.structPassword, pw, sizeof p.structPassword - 1);
  p.packetType = type; p.targetWCB = target; p.sourceWCB = source; p.chipFamily = family;
  p.sessionId = session; p.imageSize = size;
  return p;
}

// The test image: a byte pattern with g_mark written at g_markAt (none when g_mark is null).
// By default it holds this firmware's marker inside the first frame, as a real image does.
static const char* const OUR_MARK = "DROIDNET-IMAGE:HoloLifter:thingplus";
static const char* g_mark = OUR_MARK;
static uint32_t g_markAt = 100;
static uint8_t imageByte(uint32_t off) {
  if (g_mark && off >= g_markAt && off < g_markAt + strlen(g_mark)) return (uint8_t)g_mark[off - g_markAt];
  return (uint8_t)off;
}

void setUp() { g_mark = OUR_MARK; g_markAt = 100; }
void tearDown() {}

static DataPkt data(uint8_t target, uint8_t source, uint16_t session, uint32_t offset, uint16_t len,
                    const char* pw = "pw") {
  DataPkt p; memset(&p, 0, sizeof p);
  strncpy(p.structPassword, pw, sizeof p.structPassword - 1);
  p.packetType = PT_DATA; p.targetWCB = target; p.sourceWCB = source;
  p.sessionId = session; p.dataLen = len; p.fragOffset = offset;
  for (int i = 0; i < DATA_PAYLOAD; i++) p.data[i] = imageByte(offset + i);
  return p;
}
template <class P> static Reply feed(Session<FakeFlash>& s, const P& p, uint32_t now = 0) {
  return s.onPacket((const uint8_t*)&p, sizeof p, now);
}
#define MAKE FakeFlash f; Session<FakeFlash> s(f, FAMILY, 15, "pw")

static void write_all(Session<FakeFlash>& s, uint32_t size, uint16_t session = 7) {
  for (uint32_t off = 0; off < size; off += 192) {
    uint16_t n = (uint16_t)((size - off) < 192 ? (size - off) : 192);
    feed(s, data(15, 3, session, off, n));
  }
}

void test_sizes() {
  TEST_ASSERT_EQUAL(55, (int)sizeof(CtrlPkt));
  TEST_ASSERT_EQUAL(243, (int)sizeof(DataPkt));
}

void test_begin_ok() {
  MAKE;
  Reply r = feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000));
  TEST_ASSERT_TRUE(r.send && r.ack.packetType == PT_ACK && r.ack.status == ST_OK && r.ack.ackedOffset == 0);
  TEST_ASSERT_TRUE(r.ack.targetWCB == 3 && r.ack.sourceWCB == 15 && r.ack.sessionId == 7);
  TEST_ASSERT_TRUE(strcmp(r.ack.structPassword, "pw") == 0 && s.active() && !r.reboot);
}

void test_begin_wrong_family() {
  MAKE;
  Reply r = feed(s, ctrl(PT_BEGIN, 15, 3, OTHER_FAMILY, 7, 1000));
  TEST_ASSERT_TRUE(r.send && r.ack.status == ST_ERR && f.beginCalls == 0 && !s.active());
}

void test_begin_too_big_and_zero() {
  { MAKE; Reply r = feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, f.slot + 1));
    TEST_ASSERT_TRUE(r.send && r.ack.status == ST_ERR && f.beginCalls == 0 && !s.active()); }
  { MAKE; Reply r = feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 0));
    TEST_ASSERT_TRUE(r.send && r.ack.status == ST_ERR && f.beginCalls == 0 && !s.active()); }
  { MAKE; f.slot = 0; Reply r = feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 10));
    TEST_ASSERT_TRUE(r.send && r.ack.status == ST_ERR && f.beginCalls == 0); }
}

void test_begin_flash_fails() {
  MAKE; f.failBegin = true;
  Reply r = feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000));
  TEST_ASSERT_TRUE(r.send && r.ack.status == ST_ERR && !s.active());
}

void test_ignores_wrong_password_or_target() {
  { MAKE; Reply r = feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000, "nope"));
    TEST_ASSERT_TRUE(!r.send && f.beginCalls == 0 && !s.active()); }
  { MAKE; Reply r = feed(s, ctrl(PT_BEGIN, 14, 3, FAMILY, 7, 1000));
    TEST_ASSERT_TRUE(!r.send && f.beginCalls == 0); }
  { MAKE; feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000));
    Reply r = feed(s, data(15, 3, 7, 0, 192, "nope"));
    TEST_ASSERT_TRUE(!r.send && f.writeCalls == 0); }
  { MAKE; CtrlPkt p = ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000, "pwX");   // prefix of ours must not pass
    Reply r = feed(s, p); TEST_ASSERT_TRUE(!r.send); }
}

void test_ignores_other_lengths_and_ack_type() {
  MAKE;
  CtrlPkt p = ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000);
  Reply r = s.onPacket((const uint8_t*)&p, 54, 0);
  TEST_ASSERT_TRUE(!r.send && f.beginCalls == 0);
  r = feed(s, ctrl(PT_ACK, 15, 3, FAMILY, 7, 1000));
  TEST_ASSERT_TRUE(!r.send);
  r = s.onPacket(nullptr, 0, 0);
  TEST_ASSERT_TRUE(!r.send);
}

void test_data_in_order() {
  MAKE;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 384));
  Reply r = feed(s, data(15, 3, 7, 0, 192));
  TEST_ASSERT_TRUE(r.send && r.ack.status == ST_OK && r.ack.ackedOffset == 192 && r.ack.targetWCB == 3);
  TEST_ASSERT_TRUE(s.written() == 192 && f.bytes.size() == 192 && f.bytes[5] == 5);
}

void test_data_dup_and_gap() {
  MAKE;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000));
  feed(s, data(15, 3, 7, 0, 192));
  Reply r1 = feed(s, data(15, 3, 7, 0, 192));
  Reply r2 = feed(s, data(15, 3, 7, 384, 192));
  TEST_ASSERT_EQUAL(1, f.writeCalls);
  TEST_ASSERT_TRUE(r1.send && r1.ack.status == ST_OK && r1.ack.ackedOffset == 192);
  TEST_ASSERT_TRUE(r2.send && r2.ack.status == ST_OK && r2.ack.ackedOffset == 192);
}

void test_data_keepalive() {
  MAKE;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 100000), 0);
  feed(s, data(15, 3, 7, 0, 192), 0);
  for (uint32_t t = 20000; t <= 100000; t += 20000) {
    feed(s, data(15, 3, 7, 0, 192), t);          // a dup: rejected, but in-session
    s.tick(t);
  }
  TEST_ASSERT_TRUE(s.active());
}

void test_data_overrun_tears_down_and_errs() {
  MAKE;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 100));
  Reply r = feed(s, data(15, 3, 7, 0, 192));
  TEST_ASSERT_TRUE(r.send && r.ack.status == ST_ERR && r.ack.ackedOffset == 0);
  TEST_ASSERT_TRUE(f.abortCalls == 1 && !s.active());
}

void test_data_write_fail_errs() {
  MAKE; f.failWrite = true;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000));
  Reply r = feed(s, data(15, 3, 7, 0, 192));
  TEST_ASSERT_TRUE(r.send && r.ack.status == ST_ERR && !s.active() && f.abortCalls == 1);
}

void test_data_clamps_len() {
  MAKE;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000));
  feed(s, data(15, 3, 7, 0, 500));
  TEST_ASSERT_TRUE(f.bytes.size() <= 192 && s.written() == 192);
}

void test_data_no_session_errs() {
  MAKE;
  Reply r = feed(s, data(15, 3, 7, 0, 192));
  TEST_ASSERT_TRUE(r.send && r.ack.status == ST_ERR && r.ack.ackedOffset == 0 && f.writeCalls == 0);
}

void test_data_other_session_errs() {
  MAKE;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000));
  Reply r = feed(s, data(15, 3, 8, 0, 192));
  TEST_ASSERT_TRUE(r.send && r.ack.status == ST_ERR && r.ack.sessionId == 8 && s.active() && f.writeCalls == 0);
}

void test_end_ok_reboots() {
  MAKE;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 400));
  write_all(s, 400);
  TEST_ASSERT_EQUAL_UINT32(400, s.written());
  Reply r = feed(s, ctrl(PT_END, 15, 3, 0, 7, 0));
  TEST_ASSERT_TRUE(r.send && r.ack.status == ST_OK && r.ack.ackedOffset == 0 && r.reboot);
  TEST_ASSERT_TRUE(f.endCalls == 1 && !s.active());
}

void test_end_incomplete() {
  MAKE;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 400));
  feed(s, data(15, 3, 7, 0, 192));
  Reply r = feed(s, ctrl(PT_END, 15, 3, 0, 7, 0));
  TEST_ASSERT_TRUE(r.send && r.ack.status == ST_ERR && !r.reboot && f.abortCalls == 1 && f.endCalls == 0);
}

void test_end_verify_fails() {
  MAKE; f.failEnd = true;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 192));
  write_all(s, 192);
  Reply r = feed(s, ctrl(PT_END, 15, 3, 0, 7, 0));
  TEST_ASSERT_TRUE(r.send && r.ack.status == ST_ERR && r.ack.ackedOffset == 0 && !r.reboot && !s.active());
}

void test_end_resent_after_clear() {
  MAKE;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 192));
  write_all(s, 192);
  feed(s, ctrl(PT_END, 15, 3, 0, 7, 0));
  Reply r = feed(s, ctrl(PT_END, 15, 3, 0, 7, 0));
  TEST_ASSERT_TRUE(r.send && r.ack.status == ST_ERR && r.ack.ackedOffset == 0 && !r.reboot && f.endCalls == 1);
}

void test_abort_packet() {
  MAKE;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000));
  feed(s, data(15, 3, 7, 0, 192));
  Reply r = feed(s, ctrl(PT_ABORT, 15, 3, 0, 7, 0));
  TEST_ASSERT_TRUE(r.send && r.ack.status == ST_OK && r.ack.ackedOffset == 0);
  TEST_ASSERT_TRUE(f.abortCalls == 1 && !s.active());
}

void test_timeout_reaps() {
  MAKE;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000), 0);
  s.tick(29999); TEST_ASSERT_TRUE(s.active());
  s.tick(30001); TEST_ASSERT_TRUE(!s.active() && f.abortCalls == 1);
}

void test_timeout_wraps() {
  MAKE;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000), 0xFFFFF000u);
  s.tick(0x00000100u);
  TEST_ASSERT_TRUE(s.active());
}

void test_begin_supersedes() {
  MAKE;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000));
  feed(s, data(15, 3, 7, 0, 192));
  Reply r = feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 9, 500));
  TEST_ASSERT_TRUE(f.abortCalls == 1 && r.ack.status == ST_OK && r.ack.sessionId == 9 && s.active() && s.written() == 0);
}

void test_touch_restarts_idle_window() {
  MAKE;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000), 0);
  s.touch(8000);                      // the glue re-stamps after the slot erase returns
  s.tick(37999); TEST_ASSERT_TRUE(s.active());
  s.tick(38001); TEST_ASSERT_TRUE(!s.active());
  s.touch(50000); TEST_ASSERT_TRUE(!s.active()); // no-op without a session
}

void test_end_mismatched_session_offset_zero() {
  MAKE;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000));
  feed(s, data(15, 3, 7, 0, 192));
  Reply r = feed(s, ctrl(PT_END, 15, 3, 0, 8, 0));
  TEST_ASSERT_TRUE(r.send && r.ack.status == ST_ERR && r.ack.ackedOffset == 0 && !r.reboot);
  TEST_ASSERT_TRUE(s.active() && s.written() == 192);   // the live session is untouched
}

void test_abort_other_session_ignored() {
  MAKE;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000));
  feed(s, data(15, 3, 7, 0, 192));
  Reply r = feed(s, ctrl(PT_ABORT, 15, 3, 0, 8, 0));
  TEST_ASSERT_TRUE(r.send && r.ack.status == ST_OK && r.ack.ackedOffset == 0 && r.ack.sessionId == 8);
  TEST_ASSERT_TRUE(s.active() && s.written() == 192 && f.abortCalls == 0);
}

void test_marker_constant() {
  TEST_ASSERT_EQUAL_STRING("DROIDNET-IMAGE:HoloLifter:thingplus", IMAGE_MARKER);
}

// END needs this firmware's marker in the image: the chip family alone would let another
// classic-ESP32 DroidNet board's image in.
void test_end_without_marker_refused() {
  MAKE; g_mark = nullptr;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 400));
  write_all(s, 400);
  Reply r = feed(s, ctrl(PT_END, 15, 3, 0, 7, 0));
  TEST_ASSERT_TRUE(r.send && r.ack.status == ST_ERR && r.ack.ackedOffset == 0 && !r.reboot);
  TEST_ASSERT_TRUE(f.endCalls == 0 && f.abortCalls == 1 && !s.active());
}

void test_end_other_boards_marker_refused() {
  MAKE; g_mark = "DROIDNET-IMAGE:FlthyHPs:qtpys3";
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 400));
  write_all(s, 400);
  Reply r = feed(s, ctrl(PT_END, 15, 3, 0, 7, 0));
  TEST_ASSERT_TRUE(r.ack.status == ST_ERR && !r.reboot && f.endCalls == 0);
}

void test_marker_split_across_frames() {
  MAKE; g_markAt = 180;   // 12 bytes in the first frame, the rest in the second
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 400));
  write_all(s, 400);
  Reply r = feed(s, ctrl(PT_END, 15, 3, 0, 7, 0));
  TEST_ASSERT_TRUE(r.ack.status == ST_OK && r.reboot && f.endCalls == 1);
}

void test_marker_after_a_false_start() {
  MAKE; g_mark = "DROIDNET-DROIDNET-IMAGE:HoloLifter:thingplus";   // a partial match, then the marker
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 400));
  write_all(s, 400);
  Reply r = feed(s, ctrl(PT_END, 15, 3, 0, 7, 0));
  TEST_ASSERT_TRUE(r.ack.status == ST_OK && r.reboot);
}

void test_marker_scan_restarts_with_begin() {
  MAKE;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 400));
  write_all(s, 192);                               // the marker has gone by in this session...
  g_mark = nullptr;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 8, 400));  // ...and a new one supersedes it
  write_all(s, 400, 8);
  Reply r = feed(s, ctrl(PT_END, 15, 3, 0, 8, 0));
  TEST_ASSERT_TRUE(r.ack.status == ST_ERR && !r.reboot && f.endCalls == 0);
}

void test_frame_length_filter() {
  TEST_ASSERT_TRUE(isOtaFrameLength(55) && isOtaFrameLength(243));
  TEST_ASSERT_TRUE(!isOtaFrameLength(0) && !isOtaFrameLength(54) && !isOtaFrameLength(56));
  TEST_ASSERT_TRUE(!isOtaFrameLength(242) && !isOtaFrameLength(244) && !isOtaFrameLength(252) && !isOtaFrameLength(-1));
}

// The radio hook takes a frame only if it is OTA-sized AND carries an OTA packet type (20-24);
// everything else still reaches WcbNode::ingest.
void test_relay_frame_filter() {
  uint8_t buf[252]; memset(buf, 0, sizeof buf);
  for (uint8_t t = PT_BEGIN; t <= PT_ABORT; t++) {
    buf[40] = t;
    TEST_ASSERT_TRUE_MESSAGE(isRelayOtaFrame(buf, 55), "control length, OTA type");
    TEST_ASSERT_TRUE_MESSAGE(isRelayOtaFrame(buf, 243), "data length, OTA type");
  }
  buf[40] = 7;  TEST_ASSERT_FALSE(isRelayOtaFrame(buf, 55));
  buf[40] = 19; TEST_ASSERT_FALSE(isRelayOtaFrame(buf, 243));
  buf[40] = 25; TEST_ASSERT_FALSE(isRelayOtaFrame(buf, 55));
  buf[40] = PT_BEGIN;
  TEST_ASSERT_FALSE(isRelayOtaFrame(buf, 252));   // a WCB ETM frame, whatever byte 40 holds
  TEST_ASSERT_FALSE(isRelayOtaFrame(buf, 54));
  TEST_ASSERT_FALSE(isRelayOtaFrame(buf, 0));
  TEST_ASSERT_FALSE(isRelayOtaFrame(nullptr, 55));
}

// ---- lift safety (Task 3) ---------------------------------------------------

// The glue asks the loop for the lift only for a BEGIN this session would act on.
void test_wants_begin_only_for_our_authenticated_begin() {
  MAKE;
  CtrlPkt b = ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000);
  TEST_ASSERT_TRUE(s.wantsBegin((const uint8_t*)&b, sizeof b));
  CtrlPkt wrongPw = ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000, "nope");
  TEST_ASSERT_FALSE(s.wantsBegin((const uint8_t*)&wrongPw, sizeof wrongPw));
  CtrlPkt other = ctrl(PT_BEGIN, 14, 3, FAMILY, 7, 1000);
  TEST_ASSERT_FALSE(s.wantsBegin((const uint8_t*)&other, sizeof other));
  CtrlPkt end = ctrl(PT_END, 15, 3, 0, 7, 0);
  TEST_ASSERT_FALSE(s.wantsBegin((const uint8_t*)&end, sizeof end));
  DataPkt d = data(15, 3, 7, 0, 192);
  TEST_ASSERT_FALSE(s.wantsBegin((const uint8_t*)&d, sizeof d));
  TEST_ASSERT_FALSE(s.wantsBegin(nullptr, 55));
}

// BEGIN while the lift is moving: answered ERR, the flash untouched, no session.
void test_begin_refused_when_not_allowed() {
  MAKE;
  CtrlPkt b = ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000);
  Reply r = s.onPacket((const uint8_t*)&b, sizeof b, 0, false);
  TEST_ASSERT_TRUE(r.send && r.ack.status == ST_ERR && r.ack.sessionId == 7 && r.ack.targetWCB == 3);
  TEST_ASSERT_TRUE(f.beginCalls == 0 && !s.active());
}

// A refused BEGIN never tears down a session that is already running.
void test_refused_begin_leaves_live_session() {
  MAKE;
  feed(s, ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 1000));
  feed(s, data(15, 3, 7, 0, 192));
  CtrlPkt b = ctrl(PT_BEGIN, 15, 3, FAMILY, 9, 1000);
  Reply r = s.onPacket((const uint8_t*)&b, sizeof b, 0, false);
  TEST_ASSERT_TRUE(r.ack.status == ST_ERR && s.active() && s.written() == 192 && f.abortCalls == 0);
}

struct Motor { int off = 0, restore = 0; };
static OtaLock::Event serviceWith(OtaLock& l, bool safe, Motor& m, bool offConfirmed = true) {
  return l.service(safe, [&] { m.off++; return offConfirmed; }, [&] { m.restore++; });
}

// Loop side: a BEGIN asked while the lift is idle disables the motor, then grants.
void test_lock_grants_when_safe_and_disables_motor() {
  OtaLock l; Motor m;
  TEST_ASSERT_EQUAL((int)OtaLock::Ask::ASKED, (int)l.ask());
  TEST_ASSERT_TRUE(l.locked());                   // lift commands are refused from the ask on
  TEST_ASSERT_EQUAL((int)OtaLock::Event::GRANTED, (int)serviceWith(l, true, m));
  TEST_ASSERT_EQUAL(1, m.off);
  TEST_ASSERT_EQUAL(0, m.restore);
  TEST_ASSERT_EQUAL((int)OtaLock::Answer::GRANTED, (int)l.answer());
  TEST_ASSERT_TRUE(l.locked());
}

// Loop side: a BEGIN asked while the lift moves is refused and the motor is not touched.
void test_lock_refuses_while_moving() {
  OtaLock l; Motor m;
  l.ask();
  TEST_ASSERT_EQUAL((int)OtaLock::Event::REFUSED, (int)serviceWith(l, false, m));
  TEST_ASSERT_EQUAL(0, m.off);
  TEST_ASSERT_EQUAL((int)OtaLock::Answer::REFUSED, (int)l.answer());   // consumed: FREE again
  TEST_ASSERT_FALSE(l.locked());
  TEST_ASSERT_EQUAL((int)OtaLock::Ask::ASKED, (int)l.ask());
}

// Task side: with the lift held, a superseding BEGIN needs no new ask.
void test_lock_already_held() {
  OtaLock l; Motor m;
  l.ask(); serviceWith(l, true, m); l.answer();
  TEST_ASSERT_EQUAL((int)OtaLock::Ask::HELD, (int)l.ask());
}

// Session over: the loop restores the motor once, and the lift is free.
void test_lock_release_restores_motor() {
  OtaLock l; Motor m;
  l.ask(); serviceWith(l, true, m); l.answer();
  l.release();
  TEST_ASSERT_TRUE(l.locked());                   // until the loop has restored the motor
  TEST_ASSERT_EQUAL((int)OtaLock::Event::RELEASED, (int)serviceWith(l, true, m));
  TEST_ASSERT_EQUAL(1, m.restore);
  TEST_ASSERT_FALSE(l.locked());
  TEST_ASSERT_EQUAL((int)OtaLock::Event::NONE, (int)serviceWith(l, true, m));
  TEST_ASSERT_EQUAL(1, m.restore);
}

// The loop did not answer in time: the task withdraws, and a late grant restores the motor.
void test_lock_withdraw_beats_late_grant() {
  OtaLock l; Motor m;
  l.ask();
  TEST_ASSERT_TRUE(l.withdraw());
  TEST_ASSERT_FALSE(l.locked());
  TEST_ASSERT_EQUAL((int)OtaLock::Event::NONE, (int)serviceWith(l, true, m));
  TEST_ASSERT_EQUAL(0, m.off);
}

void test_lock_withdraw_after_grant_fails() {
  OtaLock l; Motor m;
  l.ask(); serviceWith(l, true, m);
  TEST_ASSERT_FALSE(l.withdraw());               // granted first: the task must use the grant
  TEST_ASSERT_EQUAL((int)OtaLock::Answer::GRANTED, (int)l.answer());
}

// An ask while a release is still pending waits (BUSY) rather than skipping the restore.
void test_lock_busy_while_releasing() {
  OtaLock l; Motor m;
  l.ask(); serviceWith(l, true, m); l.answer(); l.release();
  TEST_ASSERT_EQUAL((int)OtaLock::Ask::BUSY, (int)l.ask());
  serviceWith(l, true, m);                       // the loop restores the motor...
  TEST_ASSERT_EQUAL((int)OtaLock::Ask::ASKED, (int)l.ask());   // ...then the new ask goes through
}

// Handing the lift back: any motion is stopped before the motor driver comes back on.
// The motor driver did not confirm it is off (a lost I2C write): no grant, and the driver goes
// back to what the user last asked for.
void test_lock_refuses_when_motor_off_unconfirmed() {
  OtaLock l; Motor m;
  l.ask();
  TEST_ASSERT_EQUAL((int)OtaLock::Event::MOTOR_NOT_OFF, (int)serviceWith(l, true, m, false));
  TEST_ASSERT_EQUAL(1, m.off);
  TEST_ASSERT_EQUAL(1, m.restore);
  TEST_ASSERT_EQUAL((int)OtaLock::Answer::REFUSED, (int)l.answer());
  TEST_ASSERT_FALSE(l.locked());
}

// A BEGIN the session would refuse anyway (wrong chip family, size 0 or too big) does not ask
// the loop for the lift, so the driver is never turned off for it.
void test_wants_begin_false_for_a_begin_that_would_fail() {
  MAKE;
  CtrlPkt fam = ctrl(PT_BEGIN, 15, 3, OTHER_FAMILY, 7, 1000);
  TEST_ASSERT_FALSE(s.wantsBegin((const uint8_t*)&fam, sizeof fam));
  CtrlPkt zero = ctrl(PT_BEGIN, 15, 3, FAMILY, 7, 0);
  TEST_ASSERT_FALSE(s.wantsBegin((const uint8_t*)&zero, sizeof zero));
  CtrlPkt big = ctrl(PT_BEGIN, 15, 3, FAMILY, 7, f.slot + 1);
  TEST_ASSERT_FALSE(s.wantsBegin((const uint8_t*)&big, sizeof big));
  // ...and is still answered ERR without touching the flash.
  Reply r = feed(s, fam);
  TEST_ASSERT_TRUE(r.send && r.ack.status == ST_ERR && f.beginCalls == 0);
}

void test_release_lift_stops_motion_first() {
  int order = 0, stopAt = 0, restoreAt = 0;
  releaseLift(true, [&] { stopAt = ++order; }, [&] { restoreAt = ++order; });
  TEST_ASSERT_EQUAL(1, stopAt);
  TEST_ASSERT_EQUAL(2, restoreAt);
  order = stopAt = restoreAt = 0;
  releaseLift(false, [&] { stopAt = ++order; }, [&] { restoreAt = ++order; });
  TEST_ASSERT_EQUAL(0, stopAt);
  TEST_ASSERT_EQUAL(1, restoreAt);
}

void test_lock_answer_waits_while_pending() {
  OtaLock l;
  l.ask();
  TEST_ASSERT_EQUAL((int)OtaLock::Answer::WAITING, (int)l.answer());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_touch_restarts_idle_window);
  RUN_TEST(test_end_mismatched_session_offset_zero);
  RUN_TEST(test_abort_other_session_ignored);
  RUN_TEST(test_frame_length_filter);
  RUN_TEST(test_relay_frame_filter);
  RUN_TEST(test_marker_constant);
  RUN_TEST(test_end_without_marker_refused);
  RUN_TEST(test_end_other_boards_marker_refused);
  RUN_TEST(test_marker_split_across_frames);
  RUN_TEST(test_marker_after_a_false_start);
  RUN_TEST(test_marker_scan_restarts_with_begin);
  RUN_TEST(test_sizes);
  RUN_TEST(test_begin_ok);
  RUN_TEST(test_begin_wrong_family);
  RUN_TEST(test_begin_too_big_and_zero);
  RUN_TEST(test_begin_flash_fails);
  RUN_TEST(test_ignores_wrong_password_or_target);
  RUN_TEST(test_ignores_other_lengths_and_ack_type);
  RUN_TEST(test_data_in_order);
  RUN_TEST(test_data_dup_and_gap);
  RUN_TEST(test_data_keepalive);
  RUN_TEST(test_data_overrun_tears_down_and_errs);
  RUN_TEST(test_data_write_fail_errs);
  RUN_TEST(test_data_clamps_len);
  RUN_TEST(test_data_no_session_errs);
  RUN_TEST(test_data_other_session_errs);
  RUN_TEST(test_end_ok_reboots);
  RUN_TEST(test_end_incomplete);
  RUN_TEST(test_end_verify_fails);
  RUN_TEST(test_end_resent_after_clear);
  RUN_TEST(test_abort_packet);
  RUN_TEST(test_timeout_reaps);
  RUN_TEST(test_timeout_wraps);
  RUN_TEST(test_begin_supersedes);
  RUN_TEST(test_wants_begin_only_for_our_authenticated_begin);
  RUN_TEST(test_begin_refused_when_not_allowed);
  RUN_TEST(test_refused_begin_leaves_live_session);
  RUN_TEST(test_lock_grants_when_safe_and_disables_motor);
  RUN_TEST(test_lock_refuses_while_moving);
  RUN_TEST(test_lock_already_held);
  RUN_TEST(test_lock_release_restores_motor);
  RUN_TEST(test_lock_withdraw_beats_late_grant);
  RUN_TEST(test_lock_withdraw_after_grant_fails);
  RUN_TEST(test_lock_busy_while_releasing);
  RUN_TEST(test_lock_answer_waits_while_pending);
  RUN_TEST(test_release_lift_stops_motion_first);
  RUN_TEST(test_lock_refuses_when_motor_off_unconfirmed);
  RUN_TEST(test_wants_begin_false_for_a_begin_that_would_fail);
  return UNITY_END();
}
