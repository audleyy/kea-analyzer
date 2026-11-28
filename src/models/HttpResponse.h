#ifndef HTTPRESPONSE_H
#define HTTPRESPONSE_H

#include <string>
#include "array.h"

using namespace std;

struct HttpHeader {
  string name;
  string value;
};

struct HttpResponse {
  string url;
  string scheme;
  long statusCode = 0;
  double requestTime = 0;
  string contentType;
  Array<HttpHeader> headers;
  string body;
  bool truncated = false;
  bool tlsError = false;
  string error;
};

#endif
