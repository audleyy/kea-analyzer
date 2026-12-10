#ifndef SCANENGINE_H
#define SCANENGINE_H

#include "models/ScanResult.h"
#include "models/ScanSettings.h"

using namespace std;

class ScanEngine {
public:
  ScanReport scan(const string& url, const ScanSettings& settings, ScanProgress& progress);
};

#endif
