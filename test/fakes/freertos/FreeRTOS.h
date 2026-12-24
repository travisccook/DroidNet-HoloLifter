// Stands in for FreeRTOS: tasks are started in name only (a test calls what they would call).
#ifndef FAKE_FREERTOS_H
#define FAKE_FREERTOS_H
#include <stdint.h>
typedef int BaseType_t;
typedef void* TaskHandle_t;
#define pdPASS 1
#define pdTRUE 1
#define pdFALSE 0
#define pdMS_TO_TICKS(ms) (ms)
inline int fakeTasksRefused = 0;   // the next task starts that fail (out of memory)
inline BaseType_t xTaskCreatePinnedToCore(void (*)(void*), const char*, uint32_t, void*, int, TaskHandle_t*, int) {
  if (fakeTasksRefused > 0) { fakeTasksRefused--; return pdFALSE; }
  return pdPASS;
}
inline void vTaskDelay(uint32_t) {}
inline void vTaskDelete(TaskHandle_t) {}
inline unsigned uxTaskGetStackHighWaterMark(TaskHandle_t) { return 0; }
#endif
