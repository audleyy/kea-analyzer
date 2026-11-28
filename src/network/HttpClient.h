#ifndef HTTPCLIENT_H
#define HTTPCLIENT_H

#include "models/HttpResponse.h"

using namespace std;

class HttpClient {
public:
  HttpResponse get(const string& url, int timeout);
};

#endif
