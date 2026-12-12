#ifndef REPORTEXPORTER_H
#define REPORTEXPORTER_H

#include <string>
#include "models/ScanRecord.h"
#include "models/ScanResult.h"

using namespace std;

class ReportExporter {
private:
  string escapeHtml(const string& text) const;
  string displayUrl(const string& url) const;
  string statusText(const ScanReport& report) const;
  string scanInfo(const ScanRecord& record, const ScanReport& report) const;
  string pageInfo(const ScanResult& page) const;

public:
  string toHtml(const ScanRecord& record, const ScanReport& report) const;
};

#endif
