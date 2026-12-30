// The whole firmware on the host: every move, fault and mesh line runs through setup() and loop()
// as on the lift, against a simulated motor driver, platform, encoder and switches (test/fakes).
#include "harness.h"
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

void setUp() {}
void tearDown() {}

void runFresh(void (*test)(), const char* name, const char* file, int line) {
  fflush(stdout);
  pid_t child = fork();
  if (child == 0) {
    Unity.TestFile = file;
    Unity.TestFailures = 0;            // only this test's own
    alarm(60);                         // a firmware that hangs fails its test, not the run
    UnityDefaultTestRun(test, name, line);
    fflush(stdout);
    _exit(Unity.TestFailures ? 1 : 0);
  }
  int status = 0;
  waitpid(child, &status, 0);
  Unity.NumberOfTests++;
  if (status != 0) Unity.TestFailures++;
  if (WIFSIGNALED(status)) printf("%s:%d:%s:FAIL: the firmware hung or crashed (signal %d)\n", file, line, name, WTERMSIG(status));
}

int main() {
  UNITY_BEGIN();
  runMotionTests();
  runLowerSwitchTests();
  runByHandTests();
  runHardLiftTests();
  runOtherLiftTests();
  runMeshTests();
  runUpdateTests();
  return UNITY_END();
}
