#pragma once
#include <map>
#include <string>
#include <cstring>
inline uint32_t esp_random() { static uint32_t next; return ++next; }
class Preferences {
  inline static std::map<std::string,std::string> records;
public:
  bool begin(const char *, bool = false) { return true; }
  bool isKey(const char *k) { return records.count(k); }
  bool remove(const char *k) { return records.erase(k); }
  size_t getBytesLength(const char *k) { return isKey(k) ? records.at(k).size() : 0; }
  size_t getBytes(const char *k, void *p, size_t n) {
    if (getBytesLength(k) != n) return 0;
    memcpy(p, records.at(k).data(), n);
    return n;
  }
  size_t putBytes(const char *k, const void *p, size_t n) {
    records[k].assign(static_cast<const char *>(p), n);
    return n;
  }
};
