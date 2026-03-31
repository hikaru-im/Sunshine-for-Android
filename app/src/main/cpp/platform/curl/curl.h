/**
 * Fake curl/curl.h — stub header to remove cURL dependency on Android.
 *
 * Only defines the types, constants, and function declarations that
 * httpcommon.cpp actually uses. Implementations live in fake_curl.cpp.
 */
#pragma once

#include <cstddef>
#include <cstdio>

// Opaque handle types
typedef void CURL;
typedef void CURLU;

// CURLcode enum
typedef int CURLcode;
#define CURLE_OK 0

// CURLUcode enum
typedef int CURLUcode;
#define CURLUE_OK 0

// curl_easy_setopt option constants
typedef int CURLoption;
#define CURLOPTTYPE_LONG 0
#define CURLOPTTYPE_OBJECTPOINT 10000
#define CURLOPTTYPE_FUNCTIONPOINT 20000

#define CURLOPT_SSLVERSION (CURLOPTTYPE_LONG + 84)
#define CURLOPT_URL (CURLOPTTYPE_OBJECTPOINT + 2)
#define CURLOPT_WRITEFUNCTION (CURLOPTTYPE_FUNCTIONPOINT + 11)
#define CURLOPT_WRITEDATA (CURLOPTTYPE_OBJECTPOINT + 1)

// SSL version constants
#define CURL_SSLVERSION_TLSv1_2 4

// URL API constants
typedef int CURLUPart;
#define CURLUPART_URL 0
#define CURLUPART_HOST 1

// Function declarations
extern "C" {
CURL *curl_easy_init();
void curl_easy_cleanup(CURL *curl);
CURLcode curl_easy_setopt(CURL *curl, CURLoption option, ...);
CURLcode curl_easy_perform(CURL *curl);
char *curl_easy_escape(CURL *curl, const char *url, int length);
void curl_free(void *ptr);

CURLU *curl_url();
CURLUcode curl_url_set(CURLU *handle, CURLUPart part, const char *data, unsigned int flags);
CURLUcode curl_url_get(CURLU *handle, CURLUPart part, char **data, unsigned int flags);
void curl_url_cleanup(CURLU *handle);
}
