// Stands in for a FreeRTOS queue.
#ifndef FAKE_FREERTOS_QUEUE_H
#define FAKE_FREERTOS_QUEUE_H
#include <deque>
#include <string>
#include <string.h>
#include "FreeRTOS.h"
struct FakeQueue { size_t depth, size; std::deque<std::string> items; };
typedef FakeQueue* QueueHandle_t;
inline QueueHandle_t xQueueCreate(size_t depth, size_t size) { return new FakeQueue{depth, size, {}}; }
inline BaseType_t xQueueSend(QueueHandle_t q, const void* item, uint32_t) {
  if (q->items.size() >= q->depth) return pdFALSE;
  q->items.emplace_back((const char*)item, q->size);
  return pdTRUE;
}
inline BaseType_t xQueueReceive(QueueHandle_t q, void* out, uint32_t) {
  if (q->items.empty()) return pdFALSE;
  memcpy(out, q->items.front().data(), q->size);
  q->items.pop_front();
  return pdTRUE;
}
#endif
