#ifndef SCANRESULT_H
#define SCANRESULT_H

#include "HttpResponse.h"
#include "Finding.h"

using namespace std;

struct ScanResult {
  HttpResponse response;
  Array<Finding> findings;
  int depth = 0;
};

struct ScanReport {
  Array<ScanResult> pages;
  bool cancelled = false;
  int activeRequests = 0;
  string error;
};

#endif
