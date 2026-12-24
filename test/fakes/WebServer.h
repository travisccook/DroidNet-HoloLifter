// Stands in for Arduino's WebServer: a test posts to it with post(), which calls the page's
// handlers as the real one does (raw body in blocks of up to 1,436 bytes, then the answer).
#ifndef FAKE_WEB_SERVER_H
#define FAKE_WEB_SERVER_H
#include <algorithm>
#include <functional>
#include <map>
#include <string>
#include "LiftWorld.h"

#define HTTP_RAW_BUFLEN 1436
enum HTTPMethod { HTTP_GET, HTTP_POST };
enum HTTPRawStatus { RAW_START, RAW_WRITE, RAW_END, RAW_ABORTED };
struct HTTPRaw { HTTPRawStatus status; size_t totalSize, currentSize; uint8_t buf[HTTP_RAW_BUFLEN]; };

class WebServer {
 public:
  explicit WebServer(int) { world.http = this; }
  void on(const char* uri, HTTPMethod, std::function<void()> done) { page_[uri] = {done, nullptr}; }
  void on(const char* uri, HTTPMethod, std::function<void()> done, std::function<void()> body) { page_[uri] = {done, body}; }
  void onNotFound(std::function<void()>) {}
  void begin() {}
  void stop() {}
  void handleClient() {}
  int  clientContentLength() { return length_; }
  HTTPRaw& raw() { return raw_; }
  void send(int code, const char*, const char* text) { code_ = code; answer = text; }

  std::string answer;
  // One POST with `body`; `dropAfter`: the connection breaks after that many bytes. The HTTP code.
  int post(const char* uri, const std::string& body, size_t dropAfter = std::string::npos) {
    Page& p = page_.at(uri);
    length_ = (int)body.size();
    code_ = 0;
    if (p.body) {
      give(p, RAW_START, body, 0, 0);
      size_t at = 0;
      while (at < std::min(body.size(), dropAfter)) {
        size_t n = std::min<size_t>(body.size() - at, HTTP_RAW_BUFLEN);
        give(p, RAW_WRITE, body, at, n);
        at += n;
      }
      if (at < body.size()) { give(p, RAW_ABORTED, body, 0, 0); return 0; }
      give(p, RAW_END, body, 0, 0);
    }
    p.done();
    return code_;
  }

 private:
  struct Page { std::function<void()> done, body; };
  void give(Page& p, HTTPRawStatus st, const std::string& body, size_t at, size_t n) {
    raw_.status = st;
    raw_.currentSize = n;
    memcpy(raw_.buf, body.data() + at, n);
    p.body();
  }
  std::map<std::string, Page> page_;
  HTTPRaw raw_ = {};
  int length_ = 0, code_ = 0;
};

#endif
