#ifndef ACTIVEANALYZER_H
#define ACTIVEANALYZER_H

#include "models/ScanResult.h"
#include "models/ScanSettings.h"

using namespace std;

class ActiveAnalyzer {
private:
  string header(const HttpResponse& response, const string& name) const;
  bool isLocal(const string& origin) const;
  bool checkParameter(const string& url, string& name, string& value, string& prefix) const;
  bool probe(const string& url, const string& origin, const ScanSettings& settings,
             ScanProgress& progress, HttpResponse& response, bool cors = false) const;

public:
  void analyze(ScanResult& page, const string& origin, const ScanSettings& settings, ScanProgress& progress);
};

#endif
