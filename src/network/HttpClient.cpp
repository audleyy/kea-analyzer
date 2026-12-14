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

struct TransferData {
  HttpResponse& response;
  size_t headerBytes = 0;
  size_t bodyBytes = 0;
  bool headersComplete = false;
  bool contentTypeSeen = false;
};

int checkCancelled(void* userData, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
  const ScanProgress* progress = (const ScanProgress*)userData;
  return progress->isCancelled() ? 1 : 0;
}

size_t readHeader(char* data, size_t size, size_t count, void* userData) {
  size_t bytes = size * count;
  TransferData* transfer = (TransferData*)userData;
  HttpResponse* response = &transfer->response;

  if (bytes > 64 * 1024 - transfer->headerBytes) return 0;
  transfer->headerBytes += bytes;

  try {
    string line(data, bytes);

    if (line.rfind("HTTP/", 0) == 0) {
      response->headers.clear();
      response->contentType.clear();
      response->body.clear();
      response->truncated = false;
      response->error.clear();
      transfer->bodyBytes = 0;
      transfer->headersComplete = false;
      transfer->contentTypeSeen = false;
      return bytes;
    }

    if (line == "\r\n" || line == "\n") {
      transfer->headersComplete = true;
      return bytes;
    }

    if (transfer->headersComplete) return bytes;

    size_t colon = line.find(':');
    if (colon == string::npos) return bytes;

    HttpHeader header;
    header.name = lower(trim(line.substr(0, colon)));
    header.value = trim(line.substr(colon + 1));

    if (header.name == "content-type") {
      if (transfer->contentTypeSeen) {
        response->contentType.clear();
        response->error = "Повторяющийся заголовок Content-Type";
      } else {
        response->contentType = header.value;
        transfer->contentTypeSeen = true;
      }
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
    type == "application/xhtml+xml" ||
    (type.size() >= 5 && type.substr(type.size() - 5) == "+json") ||
    (type.size() >= 4 && type.substr(type.size() - 4) == "+xml");
}

size_t readBody(char* data, size_t size, size_t count, void* userData) {
  size_t bytes = size * count;
  TransferData* transfer = (TransferData*)userData;
  HttpResponse* response = &transfer->response;

  try {
    size_t remaining = 1024 * 1024 - transfer->bodyBytes;
    size_t length = min(bytes, remaining);

    if (isText(response->contentType)) response->body.append(data, length);

    transfer->bodyBytes += length;

    if (length < bytes) {
      response->truncated = true;
      return length;
    }

    return bytes;
  } catch (...) {
    return 0;
  }
}

HttpResponse HttpClient::get(const string& url, int timeout, const ScanProgress* progress, bool corsProbe) {
  return request(url, "GET", timeout, progress, corsProbe ? "https://kea-check.invalid" : "");
}

HttpResponse HttpClient::request(const string& url, const string& method, int timeout, const ScanProgress* progress, const string& origin, const string& host) {
  HttpResponse response;
  response.url = url;

  if (progress != nullptr && progress->isCancelled()) {
    response.error = "Запрос отменен";
    return response;
  }

  if (timeout < 1 || timeout > 60) {
    response.error = "Недопустимый тайм-аут";
    return response;
  }

  CURL* curl = curl_easy_init();
  if (curl == nullptr) {
    response.error = "Не удалось создать CURL-объект";
    return response;
  }

  TransferData transfer{response};

  long requestTimeout = timeout;

  if (curl_easy_setopt(curl, CURLOPT_URL, url.c_str()) != CURLE_OK ||
      curl_easy_setopt(curl, CURLOPT_TIMEOUT, requestTimeout) != CURLE_OK ||
      curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L) != CURLE_OK ||
      curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L) != CURLE_OK ||
      curl_easy_setopt(curl, CURLOPT_DISALLOW_USERNAME_IN_URL, 1L) != CURLE_OK ||
      curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L) != CURLE_OK ||
      curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L) != CURLE_OK ||
      curl_easy_setopt(curl, CURLOPT_USERAGENT, "KeaAnalyzer/0.1") != CURLE_OK ||
      curl_easy_setopt(curl, CURLOPT_PROXY, "") != CURLE_OK ||
      curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https") != CURLE_OK ||
      curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, readHeader) != CURLE_OK ||
      curl_easy_setopt(curl, CURLOPT_HEADERDATA, &transfer) != CURLE_OK ||
      curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, readBody) != CURLE_OK ||
      curl_easy_setopt(curl, CURLOPT_WRITEDATA, &transfer) != CURLE_OK) {
    curl_easy_cleanup(curl);
    response.error = "Не удалось настроить HTTP-запрос";
    return response;
  }

  if (method != "GET" && curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, method.c_str()) != CURLE_OK) {
    curl_easy_cleanup(curl);
    response.error = "Не удалось задать метод запроса";
    return response;
  }

  if (progress != nullptr) {
    if (curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L) != CURLE_OK ||
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, checkCancelled) != CURLE_OK ||
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, progress) != CURLE_OK) {
      curl_easy_cleanup(curl);
      response.error = "Не удалось настроить отмену запроса";
      return response;
    }
  }

  curl_slist* headers = nullptr;

  if (!origin.empty()) headers = curl_slist_append(headers, ("Origin: " + origin).c_str());
  if (!host.empty()) headers = curl_slist_append(headers, ("Host: " + host).c_str());

  if (headers != nullptr && curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers) != CURLE_OK) {
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    response.error = "Не удалось подготовить заголовки запроса";
    return response;
  }

  CURLcode result = curl_easy_perform(curl);
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response.statusCode);
  curl_easy_getinfo(curl, CURLINFO_TOTAL_TIME, &response.requestTime);

  char* scheme = nullptr;
  if (curl_easy_getinfo(curl, CURLINFO_SCHEME, &scheme) == CURLE_OK && scheme != nullptr) {
    response.scheme = scheme;
  }

  if (result == CURLE_ABORTED_BY_CALLBACK && progress != nullptr && progress->isCancelled()) {
    response.error = "Запрос отменен";
  } else if (result != CURLE_OK && !(result == CURLE_WRITE_ERROR && response.truncated)) {
    response.error = curl_easy_strerror(result);
    response.tlsError = result == CURLE_PEER_FAILED_VERIFICATION;
  }

  curl_easy_cleanup(curl);
  curl_slist_free_all(headers);
  return response;
}
