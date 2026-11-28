#ifndef SCANENGINE_H
#define SCANENGINE_H

#include "models/ScanResult.h"

using namespace std;

class ScanEngine {
public:
  ScanResult scan(const string& url, int timeout);
};

#endif
