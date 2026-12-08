#include "HttpClient.h"
#include <curl/curl.h>
#include <algorithm>

using namespace std;

string trim(const string& text) {
  size_t first = text.find_first_not_of(" \t\r\n");
  if (first == string::npos) return "";

  size_t last = text.find_last_not_of(" \t\r\n");

  return text.substr(first, last - first + 1);
}

string lower(string text) {
  for (char& elem : text) {
    if (elem >= 'A' && elem <= 'Z') {
      elem = elem - ('A' - 'a');
    }
  }
  return text;
}

size_t readHeader(char* data, size_t size, size_t count, void* userData) {
  size_t bytes = size * count;
  HttpResponse* response = (HttpResponse*)userData;

  try {
    string line(data, bytes);

    if (line.rfind("HTTP/", 0) == 0) {
      response->headers.clear();
      response->contentType.clear();
      response->body.clear();
      response->truncated = false;
      return bytes;
    }

    size_t colon = line.find(':');
    if (colon == string::npos) return bytes;

    HttpHeader header;
    header.name = lower(trim(line.substr(0, colon)));
    header.value = trim(line.substr(colon + 1));

    if (header.name == "content-type") {
      response->contentType = header.value;
    }

    if (header.name == "set-cookie") {
      size_t equals = header.value.find('=');
      size_t end = header.value.find(';');

      if (equals != string::npos && (end == string::npos || equals < end)) {
        string maskedValue = header.value.substr(0, equals + 1) + "[hidden]";

        if (end != string::npos) {
          maskedValue += header.value.substr(end);
        }
        
        header.value = maskedValue;
      } else {
        header.value = "[hidden]";
      }
    }

    if (header.name == "authorization" || header.name == "proxy-authorization" ||
        header.name == "cookie" || header.name == "authentication-info" ||
        header.name == "proxy-authentication-info") {
      header.value = "[hidden]";
    }

    response->headers.pushBack(header);
    return bytes;
  } catch (...) {
    return 0;
  }
}

bool isText(const string& contentType) {
  string type = lower(trim(contentType.substr(0, contentType.find(';'))));
  
  return type.rfind("text/", 0) == 0 || type == "application/json" ||
    type == "application/xml" || type == "application/javascript" ||
    (type.size() >= 5 && type.substr(type.size() - 5) == "+json") ||
    (type.size() >= 4 && type.substr(type.size() - 4) == "+xml");
}

size_t readBody(char* data, size_t size, size_t count, void* userData) {
  size_t bytes = size * count;
  HttpResponse* response = (HttpResponse*)userData;

  try {
    if (!isText(response->contentType)) return bytes;

    size_t remaining = 1024 * 1024 - response->body.size();
    size_t length = min(bytes, remaining);
    response->body.append(data, length);

    if (length < bytes) response->truncated = true;
    return bytes;
  } catch (...) {
    return 0;
  }
}

HttpResponse HttpClient::get(const string& url, int timeout) {
  HttpResponse response;
  response.url = url;

  if (timeout < 1 || timeout > 60) {
    response.error = "Недопустимый тайм-аут";
    return response;
  }

  CURL* curl = curl_easy_init();
  if (curl == nullptr) {
    response.error = "Не удалось создать CURL-объект";
    return response;
  }

  curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
  long requestTimeout = timeout;
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, requestTimeout);
  curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
  curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L);
  curl_easy_setopt(curl, CURLOPT_DISALLOW_USERNAME_IN_URL, 1L);
  curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
  curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
  curl_easy_setopt(curl, CURLOPT_USERAGENT, "KeaAnalyzer/0.1");
  curl_easy_setopt(curl, CURLOPT_PROXY, "");
  curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https");
  curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, readHeader);
  curl_easy_setopt(curl, CURLOPT_HEADERDATA, &response);
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, readBody);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);

  CURLcode result = curl_easy_perform(curl);
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response.statusCode);
  curl_easy_getinfo(curl, CURLINFO_TOTAL_TIME, &response.requestTime);

  char* scheme = nullptr;
  if (curl_easy_getinfo(curl, CURLINFO_SCHEME, &scheme) == CURLE_OK && scheme != nullptr) {
    response.scheme = scheme;
  }

  if (result != CURLE_OK) {
    response.error = curl_easy_strerror(result);
    response.tlsError = result == CURLE_PEER_FAILED_VERIFICATION;
  }

  curl_easy_cleanup(curl);
  return response;
}
