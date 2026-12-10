#ifndef SCANRECORD_H
#define SCANRECORD_H

#include "Target.h"
#include "ScanSettings.h"

using namespace std;

struct ScanRecord {
  int id = 0;
  Target target;
  string startedAt;
  string finishedAt;
  string status;
  ScanSettings settings;
  int activeRequests = 0;
  int pages = 0;
  int findings = 0;
};

#endif
