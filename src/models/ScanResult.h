#ifndef SCANRESULT_H
#define SCANRESULT_H

#include "HttpResponse.h"
#include "Finding.h"

using namespace std;

struct ScanResult {
  HttpResponse response;
  Array<Finding> findings;
};

#endif
