// Generated from test/fixtures/lift-guard-cases.json by tools/gen_guard_cases.py: do not edit.
// Included by test_lift_guard.cpp only. A check, reboot or store step carries the previous step's time.

enum class StepKind : uint8_t { LINE, TICK, REBOOT, STORE, CHECK, END };
struct StepLift { lift::State state; int32_t pos; bool homed, upper, lower, fan; };
struct CaseCheck { int16_t guard; int64_t hw, riseFloor, fanFloor, permN; int8_t foreignStop; };  // -1: not checked
struct CaseStep {
  StepKind kind; uint32_t at; uint8_t from; const char* line; StepLift lift;
  const char* expectDo;          // "run" "run_end_only" "refuse" "answer" "none"
  const char* answer;            // nullptr for null
  const char* refused;           // nullptr for null
  bool storeOk; CaseCheck check;
};
struct GuardCase { const char* name; uint8_t guard; uint32_t hw; const CaseStep* steps; size_t count; };

// DC F1
static const CaseStep CASE_00_STEPS[] = {
  {StepKind::LINE, 0, 2, "#HLQDhq0001,@", {lift::State::IDLE, -13, true, false, true, false}, "run", "@V,hq0001,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 2, "#HLA1,10,hq0002,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,hq0002,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 2, "#HLF1,1", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 300, 2, "#HLU", {lift::State::IDLE, -13, true, false, true, true}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 2000, 1, "#HLF0", {lift::State::MOVING_UP, 800, true, false, false, true}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 2100, 1, "#HLD", {lift::State::MOVING_UP, 800, true, false, false, true}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 2200, 2, "#HLF0", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 2300, 2, "#HLX", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 2400, 2, "#HLD", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "run_end_only", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 4500, 2, "#HLA1,0,hq0003,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,hq0003,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 4600, 2, "#HLU", {lift::State::IDLE, -13, true, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLU node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 4700, 2, "#HLF1,1", {lift::State::IDLE, -13, true, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLF1,1 node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 4700, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 1, 1, 1, 0, 1}},
};

// RC B1
static const CaseStep CASE_01_STEPS[] = {
  {StepKind::LINE, 0, 2, "#HLQDhq0010,@", {lift::State::IDLE, -13, true, false, true, false}, "run", "@V,hq0010,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 2, "#HLA5,10,hq0011,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,hq0011,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 2, "#HLF1,5", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 5000, 2, "#HLQDhq0012,@", {lift::State::IDLE, -13, true, false, true, true}, "run", "@V,hq0012,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 5100, 2, "#HLA5,0,hq0013,@", {lift::State::IDLE, -13, true, false, true, true}, "answer", "@V,hq0013,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 5200, 2, "#HLU", {lift::State::IDLE, -13, true, false, true, true}, "refuse", nullptr, "#HL:REFUSED #HLU node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 5200, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 5, 5, 4, 0, 0}},
};

// R1-radio B1
static const CaseStep CASE_02_STEPS[] = {
  {StepKind::LINE, 0, 2, "#HLQDhq0020,@", {lift::State::IDLE, 1000, true, false, false, false}, "run", "@V,hq0020,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 2, "#HLA8,10,hq0021,@", {lift::State::IDLE, 1000, true, false, false, false}, "answer", "@V,hq0021,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 1, "#HLD", {lift::State::IDLE, 1000, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 300, 2, "#HLF0", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 400, 2, "#HLX", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 500, 2, "#HLD", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "run_end_only", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 600, 2, "#HLG500", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 3000, 2, "#HLA8,0,hq0022,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,hq0022,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 3100, 2, "#HLG800", {lift::State::IDLE, -13, true, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLG800 node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 3100, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 8, 8, 8, 0, 1}},
};

// R1-radio B2
static const CaseStep CASE_03_STEPS[] = {
  {StepKind::LINE, 0, 2, "#HLQDhq0030,@", {lift::State::IDLE, -13, true, false, true, false}, "run", "@V,hq0030,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 2, "#HLA11,10,hq0031,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,hq0031,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 1, "#HLS", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 300, 2, "#HLS", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 400, 2, "#HLF1,11", {lift::State::IDLE, -13, true, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLF1,11 node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 500, 2, "#HLU", {lift::State::IDLE, -13, true, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLU node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 500, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 11, 11, 11, 0, 1}},
};

// R1-build B1
static const CaseStep CASE_04_STEPS[] = {
  {StepKind::LINE, 0, 2, "#HLQDhq0040,@", {lift::State::IDLE, -13, true, false, true, false}, "run", "@V,hq0040,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 2, "#HLA21,10,hq0041,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,hq0041,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 2, "#HLF1,21", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 300, 1, "#HLS", {lift::State::IDLE, -13, true, false, true, true}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 400, 2, "#HLS", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 500, 2, "#HLQDhq0042,@", {lift::State::IDLE, -13, true, false, true, false}, "run", "@V,hq0042,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 600, 2, "#HLU", {lift::State::IDLE, -13, true, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLU node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 600, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 21, 21, 21, 0, 0}},
};

// R2-radio I1
static const CaseStep CASE_05_STEPS[] = {
  {StepKind::LINE, 0, 2, "#HLQDhq0208,@", {lift::State::IDLE, 0, false, false, true, false}, "run", "@V,hq0208,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 2, "#HLA31,10,hq0209,@", {lift::State::IDLE, 0, false, false, true, false}, "answer", "@V,hq0209,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 2, "#HLA30,0,hq0207,@", {lift::State::IDLE, 0, false, false, true, false}, "answer", "@V,hq0207,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 300, 2, "#HLF1,31", {lift::State::IDLE, 0, false, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 400, 2, "#HLU", {lift::State::IDLE, 0, false, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 400, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 31, 30, 30, 31, 0}},
};

// fence poll
static const CaseStep CASE_06_STEPS[] = {
  {StepKind::LINE, 0, 2, "#HLQDhq0050,@", {lift::State::IDLE, -13, true, false, true, false}, "run", "@V,hq0050,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 2, "#HLA41,10,hq0051,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,hq0051,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 2, "#HLF1,41", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 1200, 2, "#HLA41,0,hq0052,@", {lift::State::IDLE, -13, true, false, true, true}, "answer", "@V,hq0052,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 1200, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, 41, 40, 0, -1}},
  {StepKind::LINE, 1300, 2, "#HLU", {lift::State::IDLE, -13, true, false, true, true}, "refuse", nullptr, "#HL:REFUSED #HLU node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 1400, 2, "#HLF0", {lift::State::IDLE, -13, true, false, true, true}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 1500, 2, "#HLX", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 1600, 2, "#HLD", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 1600, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 41, 41, 41, 0, 0}},
};

// AR B1
static const CaseStep CASE_07_STEPS[] = {
  {StepKind::LINE, 0, 2, "#HLQDhq0060,@", {lift::State::IDLE, -13, true, false, true, false}, "run", "@V,hq0060,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 2, "#HLA51,10,hq0061,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,hq0061,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 2, "#HLU", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 1000, 1, "#HLS", {lift::State::MOVING_UP, 800, true, false, false, true}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 1100, 2, "#HLF1,51", {lift::State::STOPPED, 1000, true, false, false, false}, "refuse", nullptr, "#HL:REFUSED #HLF1,51 node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 1100, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 51, 51, 51, 0, 1}},
};

// AR I1
static const CaseStep CASE_08_STEPS[] = {
  {StepKind::LINE, 0, 2, "#HLQDhq0070,@", {lift::State::IDLE, -13, true, false, true, false}, "run", "@V,hq0070,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 2, "#HLA61,10,hq0071,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,hq0071,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 2, "#HLU", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 3000, 2, "#HLD", {lift::State::IDLE, 1500, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 6000, 2, "#HLA61,0,hq0072,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,hq0072,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::REBOOT, 6000, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 6000, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {2, 61, 61, 61, 0, 0}},
  {StepKind::LINE, 7000, 2, "#HLA61,10,hq0071,@", {lift::State::IDLE, 0, false, false, true, false}, "answer", "@V,hq0071,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 7100, 2, "#HLU", {lift::State::IDLE, 0, false, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLU node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 7200, 2, "#HLF1,61", {lift::State::IDLE, 0, false, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLF1,61 node=2", true, {-1, -1, -1, -1, -1, -1}},
};

// AR I2
static const CaseStep CASE_09_STEPS[] = {
  {StepKind::LINE, 0, 2, "#HLD", {lift::State::IDLE, 1500, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 500, 2, "#HLQDhq0080,@", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "run", "@V,hq0080,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 600, 2, "#HLA71,10,hq0081,@", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "answer", "@V,hq0081,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::TICK, 2000, 0, nullptr, {lift::State::IDLE, -13, true, false, true, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 2000, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 71, 70, -1, 71, -1}},
  {StepKind::LINE, 2100, 2, "#HLF1,71", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 2200, 2, "#HLU", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
};

// AO I1
static const CaseStep CASE_10_STEPS[] = {
  {StepKind::LINE, 0, 1, "#HLF0", {lift::State::IDLE, 1500, true, false, false, true}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 1, "#HLD", {lift::State::IDLE, 1500, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 2, "#HLQDhq0090,@", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "run", "@V,hq0090,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 300, 2, "#HLA81,10,hq0091,@", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "answer", "@V,hq0091,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 400, 1, "#HLD", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "run_end_only", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 400, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 81, 81, 81, 0, 1}},
  {StepKind::LINE, 500, 2, "#HLF1,81", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "refuse", nullptr, "#HL:REFUSED #HLF1,81 node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 600, 2, "#HLU", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "refuse", nullptr, "#HL:REFUSED #HLU node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 700, 2, "#HLA82,10,hq0092,@", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "answer", "@V,hq0092,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 700, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 81, -1, -1, -1, -1}},
};

// AO I2
static const CaseStep CASE_11_STEPS[] = {
  {StepKind::LINE, 0, 1, "#HLD", {lift::State::IDLE, 1500, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 1, "#HLS", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 2, "#HLS", {lift::State::STOPPED, 1000, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 300, 1, "#HLD", {lift::State::STOPPED, 1000, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 400, 2, "#HLS", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 400, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 90, -1, -1, 0, 1}},
};

// RW-radio I2
static const CaseStep CASE_12_STEPS[] = {
  {StepKind::LINE, 0, 2, "#HLQDhq0100,@", {lift::State::IDLE, -13, true, false, true, false}, "run", "@V,hq0100,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 1, "#HLS", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 2, "#HLA101,10,hq0101,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,hq0101,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 200, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 100, -1, -1, -1, 1}},
  {StepKind::LINE, 300, 2, "#HLF1,101", {lift::State::IDLE, -13, true, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLF1,101 node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 400, 2, "#HLU", {lift::State::IDLE, -13, true, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLU node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 500, 2, "#HLQDhq0102,@", {lift::State::IDLE, -13, true, false, true, false}, "run", "@V,hq0102,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 600, 2, "#HLA101,10,hq0103,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,hq0103,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 600, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 101, -1, -1, 101, 0}},
};

// 5.11 on the droid
static const CaseStep CASE_13_STEPS[] = {
  {StepKind::LINE, 0, 2, "#HLI", {lift::State::IDLE, 0, false, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 0, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {0, 0, -1, -1, 0, -1}},
  {StepKind::LINE, 1000, 2, "#HLAG2", {lift::State::IDLE, 0, false, false, true, false}, "none", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 1100, 2, "#HLI", {lift::State::IDLE, 0, false, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 1100, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {2, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 2000, 1, "#HLU", {lift::State::IDLE, 0, false, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLU node=1", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 3000, 2, "#HLQDq1,@", {lift::State::IDLE, 0, false, false, true, false}, "run", "@V,q1,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 4000, 2, "#HLA1,120,c1,@", {lift::State::IDLE, 0, false, false, true, false}, "answer", "@V,c1,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 5000, 1, "#HLH", {lift::State::IDLE, 0, false, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLH node=1", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 6000, 2, "#HLF1,1", {lift::State::IDLE, 0, false, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 6100, 2, "#HLU", {lift::State::IDLE, 0, false, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 30000, 1, "#HLS", {lift::State::IDLE, 1500, true, false, false, true}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 31000, 2, "#HLF1,1", {lift::State::IDLE, 1500, true, false, false, false}, "refuse", nullptr, "#HL:REFUSED #HLF1,1 node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 31100, 2, "#HLU", {lift::State::IDLE, 1500, true, false, false, false}, "refuse", nullptr, "#HL:REFUSED #HLU node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 40000, 2, "#HLA2,120,c2,@", {lift::State::IDLE, 1500, true, false, false, false}, "answer", "@V,c2,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 41000, 2, "#HLQDq2,@", {lift::State::IDLE, 1500, true, false, false, false}, "run", "@V,q2,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 42000, 2, "#HLA2,120,c3,@", {lift::State::IDLE, 1500, true, false, false, false}, "answer", "@V,c3,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 43000, 1, "#HLF0", {lift::State::IDLE, 1500, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 44000, 2, "#HLF1,2", {lift::State::IDLE, 1500, true, false, false, false}, "refuse", nullptr, "#HL:REFUSED #HLF1,2 node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 50000, 2, "#HLD", {lift::State::IDLE, 1500, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 50100, 2, "#HLA2,0,c4,@", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "answer", "@V,c4,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 55000, 2, "#HLA2,0,c5,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,c5,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 60000, 2, "#HLA2,120,c6,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,c6,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 61000, 2, "#HLR", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::REBOOT, 61000, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 70000, 2, "#HLI", {lift::State::IDLE, 0, false, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 70000, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {2, 2, 2, 2, 0, 0}},
  {StepKind::LINE, 71000, 2, "#HLA3,120,c7,@", {lift::State::IDLE, 0, false, false, true, false}, "answer", "@V,c7,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 72000, 1, "#HLD", {lift::State::IDLE, 0, false, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 73000, 2, "#HLU", {lift::State::IDLE, 0, false, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLU node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 80000, 2, "#HLQDq9,@", {lift::State::IDLE, 0, false, false, true, false}, "run", "@V,q9,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 81000, 2, "#HLA4,120,c8,@", {lift::State::IDLE, 0, false, false, true, false}, "answer", "@V,c8,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 82000, 2, "#HLZX1", {lift::State::IDLE, 0, false, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::END, 83000, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 83000, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 4, 4, 4, 0, -1}},
  {StepKind::END, 150000, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 151000, 2, "#HLF1,4", {lift::State::IDLE, 0, false, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLF1,4 node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 160000, 2, "#HLAG0", {lift::State::IDLE, 0, false, false, true, false}, "none", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 161000, 2, "#HLI", {lift::State::IDLE, 0, false, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 161000, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {0, -1, -1, -1, -1, -1}},
};

// guard off
static const CaseStep CASE_14_STEPS[] = {
  {StepKind::LINE, 0, 7, "#HLU", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 7, "#HLF1", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 7, "#HLF1,9", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 300, 2, "#HLA1,10,v1,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,v1,2", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 400, 2, "#HLA1,0,v2,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,v2,2", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 500, 1, "#HLS", {lift::State::MOVING_UP, 800, true, false, false, true}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 600, 1, "#HLD", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "run_end_only", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 600, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {0, 0, -1, -1, 0, 0}},
};

// answer 2 to another node
static const CaseStep CASE_15_STEPS[] = {
  {StepKind::LINE, 0, 1, "#HLA6,10,v1,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,v1,2", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 0, "#HLA6,10,v2,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,v2,2", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 1, "#HLA6,0,v3,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,v3,2", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 200, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 5, 5, -1, 0, -1}},
};

// gate
static const CaseStep CASE_16_STEPS[] = {
  {StepKind::LINE, 0, 1, "#HLU", {lift::State::IDLE, -13, true, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLU node=1", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 2, "#HLU", {lift::State::IDLE, -13, true, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLU node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 2, "#HLH", {lift::State::IDLE, -13, true, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLH node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 300, 2, "#HLG50", {lift::State::IDLE, 0, false, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLG50 node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 400, 2, "#HLG1000", {lift::State::IDLE, 1000, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 500, 1, "#HLG-100", {lift::State::IDLE, 1000, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 600, 2, "#HLF1", {lift::State::IDLE, -13, true, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLF1 node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 700, 0, "#HLU", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 800, 0, "#HLF1", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 900, 2, "#HLQDg1,@", {lift::State::IDLE, -13, true, false, true, false}, "run", "@V,g1,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 1000, 2, "#HLA6,10,g2,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,g2,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 1100, 1, "#HLU", {lift::State::IDLE, -13, true, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLU node=1", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 1200, 2, "#HLG800", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 1300, 2, "#HLH", {lift::State::MOVING_UP, 800, true, false, false, true}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 1400, 2, "#HLF1", {lift::State::MOVING_UP, 800, true, false, false, true}, "refuse", nullptr, "#HL:REFUSED #HLF1 node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 1500, 3, "#HLF1,6", {lift::State::MOVING_UP, 800, true, false, false, true}, "refuse", nullptr, "#HL:REFUSED #HLF1,6 node=3", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 1600, 2, "#HLF1,6", {lift::State::MOVING_UP, 800, true, false, false, true}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
};

// grant refusals
static const CaseStep CASE_17_STEPS[] = {
  {StepKind::LINE, 0, 2, "#HLQDr0,@", {lift::State::IDLE, -13, true, false, true, false}, "run", "@V,r0,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 2, "#HLA10,10,r1,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,r1,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 2, "#HLA9,10,r2,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,r2,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 300, 2, "#HLA12,10,r3,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,r3,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 400, 2, "#HLA11,10,r4,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,r4,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 500, 2, "#HLA12,10,r5,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,r5,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 600, 2, "#HLA13,10,r6,@", {lift::State::ERROR, 900, true, false, false, false}, "answer", "@V,r6,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 600, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 12, 12, -1, 0, -1}},
  {StepKind::STORE, 600, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, false, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 700, 2, "#HLA14,10,r7,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,r7,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 700, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 12, -1, -1, 0, -1}},
  {StepKind::STORE, 700, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 800, 2, "#HLA14,10,r8,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,r8,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 800, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 14, -1, -1, 14, -1}},
};

// close-ask
static const CaseStep CASE_18_STEPS[] = {
  {StepKind::LINE, 0, 2, "#HLA7,0,k1,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,k1,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 2, "#HLA8,0,k2,@", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "answer", "@V,k2,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 100, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 8, 8, 7, -1, -1}},
  {StepKind::LINE, 150, 2, "#HLF1,8", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 2, "#HLA9,10,k3,@", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "answer", "@V,k3,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 300, 2, "#HLA8,0,k4,@", {lift::State::MOVING_DOWN, -10, true, false, true, false}, "answer", "@V,k4,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 400, 2, "#HLA9,0,k5,@", {lift::State::MOVING_DOWN, -10, true, false, true, false}, "answer", "@V,k5,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 400, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, 9, 7, 0, -1}},
  {StepKind::LINE, 500, 2, "#HLF1,9", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
};

// close-ask save fails
static const CaseStep CASE_19_STEPS[] = {
  {StepKind::LINE, 0, 2, "#HLQDs0,@", {lift::State::IDLE, -13, true, false, true, false}, "run", "@V,s0,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 2, "#HLA11,10,s1,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,s1,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::STORE, 100, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, false, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 2, "#HLA12,0,s2,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,s2,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 200, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 11, 12, 10, 0, -1}},
  {StepKind::LINE, 300, 2, "#HLS", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 300, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, 12, 11, -1, -1}},
  {StepKind::STORE, 300, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 400, 2, "#HLA12,10,s3,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,s3,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
};

// expiry
static const CaseStep CASE_20_STEPS[] = {
  {StepKind::LINE, 0, 2, "#HLA1,10,e1,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,e1,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::TICK, 9999, 0, nullptr, {lift::State::IDLE, -13, true, false, true, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 9999, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, -1, 1, -1}},
  {StepKind::LINE, 10000, 2, "#HLU", {lift::State::IDLE, -13, true, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLU node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 10000, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, 1, 1, 0, -1}},
  {StepKind::LINE, 100000, 2, "#HLA2,10,e2,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,e2,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::TICK, 110000, 0, nullptr, {lift::State::IDLE, -13, true, false, true, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 110000, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, 2, 2, 0, -1}},
};

// ERROR
static const CaseStep CASE_21_STEPS[] = {
  {StepKind::LINE, 0, 2, "#HLA1,10,f1,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,f1,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::TICK, 100, 0, nullptr, {lift::State::ERROR, 900, true, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 100, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, 1, 1, 0, -1}},
  {StepKind::LINE, 200, 2, "#HLX", {lift::State::ERROR, 900, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 300, 2, "#HLU", {lift::State::IDLE, -13, true, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLU node=2", true, {-1, -1, -1, -1, -1, -1}},
};

// ERROR every pass
static const CaseStep CASE_22_STEPS[] = {
  {StepKind::LINE, 0, 2, "#HLQDer0,@", {lift::State::IDLE, -13, true, false, true, false}, "run", "@V,er0,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 2, "#HLA121,10,er1,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,er1,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 2, "#HLF1,121", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 300, 2, "#HLU", {lift::State::IDLE, -13, true, false, true, true}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::TICK, 400, 0, nullptr, {lift::State::ERROR, -13, true, false, true, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 400, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, 121, 121, 0, -1}},
  {StepKind::LINE, 500, 2, "#HLF1,121", {lift::State::ERROR, -13, true, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLF1,121 node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 600, 2, "#HLA122,10,er2,@", {lift::State::ERROR, -13, true, false, true, false}, "answer", "@V,er2,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 600, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 121, -1, -1, 0, -1}},
  {StepKind::LINE, 700, 2, "#HLA122,0,er3,@", {lift::State::ERROR, -13, true, false, true, false}, "answer", "@V,er3,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 700, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 122, 122, 121, -1, -1}},
  {StepKind::LINE, 800, 2, "#HLF1,122", {lift::State::ERROR, -13, true, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLF1,122 node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 800, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, 122, -1, -1}},
  {StepKind::LINE, 900, 2, "#HLA123,0,er4,@", {lift::State::ERROR, -13, true, false, true, false}, "answer", "@V,er4,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::TICK, 1000, 0, nullptr, {lift::State::ERROR, -13, true, false, true, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 1000, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, 123, 123, -1, -1}},
  {StepKind::LINE, 1100, 2, "#HLF1,123", {lift::State::ERROR, -13, true, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLF1,123 node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 1200, 2, "#HLU", {lift::State::ERROR, -13, true, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLU node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 1300, 2, "#HLX", {lift::State::ERROR, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 1400, 2, "#HLF1,123", {lift::State::IDLE, -13, true, false, true, false}, "refuse", nullptr, "#HL:REFUSED #HLF1,123 node=2", true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 1500, 2, "#HLA124,0,er5,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,er5,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 1600, 2, "#HLF1,124", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 1600, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, 124, 124, 123, 0, -1}},
};

// guard change
static const CaseStep CASE_23_STEPS[] = {
  {StepKind::LINE, 0, 2, "#HLA4,10,g1,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,g1,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 1, "#HLAG2", {lift::State::IDLE, -13, true, false, true, false}, "none", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 100, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {2, -1, -1, -1, 4, -1}},
  {StepKind::LINE, 200, 1, "#HLAG3", {lift::State::IDLE, -13, true, false, true, false}, "none", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 200, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {3, -1, 4, 4, 0, -1}},
  {StepKind::LINE, 300, 2, "#HLA5,10,g2,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,g2,2", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::STORE, 300, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, false, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 400, 0, "#HLAG5", {lift::State::IDLE, -13, true, false, true, false}, "none", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 400, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {3, -1, -1, -1, -1, -1}},
  {StepKind::STORE, 400, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 500, 0, "#HLAG0", {lift::State::IDLE, -13, true, false, true, false}, "none", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 500, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {0, -1, -1, -1, -1, -1}},
};

// console
static const CaseStep CASE_24_STEPS[] = {
  {StepKind::LINE, 0, 0, "#HLU", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 0, "#HLH", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 0, "#HLF1", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 300, 0, "#HLF1,3", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 400, 0, "#HLD", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 500, 0, "#HLS", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 500, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, -1, -1, 0}},
  {StepKind::LINE, 600, 0, "#HLA6,10,c1,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,c1,2", nullptr, true, {-1, -1, -1, -1, -1, -1}},
};

// foreign ask
static const CaseStep CASE_25_STEPS[] = {
  {StepKind::LINE, 0, 1, "#HLS", {lift::State::IDLE, -13, true, false, true, false}, "run", nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 1, "#HLQDliftdown", {lift::State::IDLE, -13, true, false, true, false}, "run", ";V,liftdown,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 200, 2, "#HLA6,10,y1,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,y1,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 200, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, -1, -1, 1}},
  {StepKind::LINE, 300, 2, "#HLQDy2,@", {lift::State::IDLE, -13, true, false, true, false}, "run", "@V,y2,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 400, 2, "#HLA6,10,y3,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,y3,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
};

// early stops
static const CaseStep CASE_26_STEPS[] = {
  {StepKind::LINE, 0, 2, "#HLA6,10,x1,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,x1,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::END, 100, 2, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 100, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, -1, 0, 0}},
  {StepKind::LINE, 200, 2, "#HLQDx2,@", {lift::State::IDLE, -13, true, false, true, false}, "run", "@V,x2,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 300, 2, "#HLA7,10,x3,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,x3,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::END, 400, 1, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::CHECK, 400, 0, nullptr, {lift::State::IDLE, 0, false, false, false, false}, nullptr, nullptr, nullptr, true, {-1, -1, -1, -1, 0, 1}},
  {StepKind::LINE, 500, 2, "#HLA8,10,x4,@", {lift::State::IDLE, -13, true, false, true, false}, "answer", "@V,x4,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
};

// fix 1
static const CaseStep CASE_27_STEPS[] = {
  {StepKind::LINE, 0, 5, "#HLQDd1,@", {lift::State::MOVING_DOWN, -10, true, false, true, false}, "run", "@V,d1,1", nullptr, true, {-1, -1, -1, -1, -1, -1}},
  {StepKind::LINE, 100, 5, "#HLQDd2,@", {lift::State::MOVING_DOWN, 800, true, false, false, false}, "run", "@V,d2,0", nullptr, true, {-1, -1, -1, -1, -1, -1}},
};

static const GuardCase GUARD_CASES[] = {
  {"DC F1", 2, 0, CASE_00_STEPS, sizeof(CASE_00_STEPS) / sizeof(CASE_00_STEPS[0])},
  {"RC B1", 2, 4, CASE_01_STEPS, sizeof(CASE_01_STEPS) / sizeof(CASE_01_STEPS[0])},
  {"R1-radio B1", 2, 7, CASE_02_STEPS, sizeof(CASE_02_STEPS) / sizeof(CASE_02_STEPS[0])},
  {"R1-radio B2", 2, 10, CASE_03_STEPS, sizeof(CASE_03_STEPS) / sizeof(CASE_03_STEPS[0])},
  {"R1-build B1", 2, 20, CASE_04_STEPS, sizeof(CASE_04_STEPS) / sizeof(CASE_04_STEPS[0])},
  {"R2-radio I1", 2, 30, CASE_05_STEPS, sizeof(CASE_05_STEPS) / sizeof(CASE_05_STEPS[0])},
  {"fence poll", 2, 40, CASE_06_STEPS, sizeof(CASE_06_STEPS) / sizeof(CASE_06_STEPS[0])},
  {"AR B1", 2, 50, CASE_07_STEPS, sizeof(CASE_07_STEPS) / sizeof(CASE_07_STEPS[0])},
  {"AR I1", 2, 60, CASE_08_STEPS, sizeof(CASE_08_STEPS) / sizeof(CASE_08_STEPS[0])},
  {"AR I2", 2, 70, CASE_09_STEPS, sizeof(CASE_09_STEPS) / sizeof(CASE_09_STEPS[0])},
  {"AO I1", 2, 80, CASE_10_STEPS, sizeof(CASE_10_STEPS) / sizeof(CASE_10_STEPS[0])},
  {"AO I2", 2, 90, CASE_11_STEPS, sizeof(CASE_11_STEPS) / sizeof(CASE_11_STEPS[0])},
  {"RW-radio I2", 2, 100, CASE_12_STEPS, sizeof(CASE_12_STEPS) / sizeof(CASE_12_STEPS[0])},
  {"5.11 on the droid", 0, 0, CASE_13_STEPS, sizeof(CASE_13_STEPS) / sizeof(CASE_13_STEPS[0])},
  {"guard off", 0, 0, CASE_14_STEPS, sizeof(CASE_14_STEPS) / sizeof(CASE_14_STEPS[0])},
  {"answer 2 to another node", 2, 5, CASE_15_STEPS, sizeof(CASE_15_STEPS) / sizeof(CASE_15_STEPS[0])},
  {"gate", 2, 5, CASE_16_STEPS, sizeof(CASE_16_STEPS) / sizeof(CASE_16_STEPS[0])},
  {"grant refusals", 2, 10, CASE_17_STEPS, sizeof(CASE_17_STEPS) / sizeof(CASE_17_STEPS[0])},
  {"close-ask", 2, 7, CASE_18_STEPS, sizeof(CASE_18_STEPS) / sizeof(CASE_18_STEPS[0])},
  {"close-ask save fails", 2, 10, CASE_19_STEPS, sizeof(CASE_19_STEPS) / sizeof(CASE_19_STEPS[0])},
  {"expiry", 2, 0, CASE_20_STEPS, sizeof(CASE_20_STEPS) / sizeof(CASE_20_STEPS[0])},
  {"ERROR", 2, 0, CASE_21_STEPS, sizeof(CASE_21_STEPS) / sizeof(CASE_21_STEPS[0])},
  {"ERROR every pass", 2, 120, CASE_22_STEPS, sizeof(CASE_22_STEPS) / sizeof(CASE_22_STEPS[0])},
  {"guard change", 2, 3, CASE_23_STEPS, sizeof(CASE_23_STEPS) / sizeof(CASE_23_STEPS[0])},
  {"console", 2, 5, CASE_24_STEPS, sizeof(CASE_24_STEPS) / sizeof(CASE_24_STEPS[0])},
  {"foreign ask", 2, 5, CASE_25_STEPS, sizeof(CASE_25_STEPS) / sizeof(CASE_25_STEPS[0])},
  {"early stops", 2, 5, CASE_26_STEPS, sizeof(CASE_26_STEPS) / sizeof(CASE_26_STEPS[0])},
  {"fix 1", 0, 0, CASE_27_STEPS, sizeof(CASE_27_STEPS) / sizeof(CASE_27_STEPS[0])},
};
static const size_t GUARD_CASE_COUNT = sizeof(GUARD_CASES) / sizeof(GUARD_CASES[0]);
