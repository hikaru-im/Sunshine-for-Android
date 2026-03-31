/**
 * Fake cURL implementation — stub functions for Android.
 *
 * Provides no-op implementations of all curl symbols that httpcommon.cpp references.
 * download_file, url_escape, url_get_host are all non-functional on Android
 * (they're only used for downloading game cover art from igdb.com).
 */

#include <cstring>
#include <cstdlib>

#include "curl/curl.h"

CURL *curl_easy_init() {
  return nullptr;
}

void curl_easy_cleanup(CURL *curl) {
  // No-op
}

CURLcode curl_easy_setopt(CURL *curl, CURLoption option, ...) {
  return CURLE_OK;
}

CURLcode curl_easy_perform(CURL *curl) {
  return (CURLcode)1;  // Return error so callers know download failed
}

char *curl_easy_escape(CURL *curl, const char *url, int length) {
  // Minimal percent-encoding stub
  size_t len = length > 0 ? length : std::strlen(url);
  char *escaped = (char *)malloc(len * 3 + 1);
  if (!escaped) return nullptr;

  int j = 0;
  for (int i = 0; i < (int)len; i++) {
    char c = url[i];
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
        (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
      escaped[j++] = c;
    } else {
      snprintf(escaped + j, 4, "%%%.2X", (unsigned char)c);
      j += 3;
    }
  }
  escaped[j] = '\0';
  return escaped;
}

void curl_free(void *ptr) {
  free(ptr);
}

CURLU *curl_url() {
  return nullptr;
}

CURLUcode curl_url_set(CURLU *handle, CURLUPart part, const char *data, unsigned int flags) {
  return CURLUE_OK;
}

CURLUcode curl_url_get(CURLU *handle, CURLUPart part, char **data, unsigned int flags) {
  *data = (char *)malloc(1);
  **data = '\0';
  return CURLUE_OK;
}

void curl_url_cleanup(CURLU *handle) {
  // No-op
}
