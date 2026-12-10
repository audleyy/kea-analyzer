#ifndef HTTPCLIENT_H
#define HTTPCLIENT_H

#include "models/HttpResponse.h"
#include "models/ScanSettings.h"

using namespace std;

class HttpClient {
public:
  HttpResponse get(const string& url, int timeout, const ScanProgress* progress = nullptr, bool corsProbe = false);
};

#endif
