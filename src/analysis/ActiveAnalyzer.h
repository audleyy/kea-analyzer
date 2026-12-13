#ifndef ACTIVEANALYZER_H
#define ACTIVEANALYZER_H

#include "models/ScanResult.h"
#include "models/ScanSettings.h"

using namespace std;

class ActiveAnalyzer {
private:
  struct Parameter {
    string name;
    size_t start;
    size_t length;
  };

  string header(const HttpResponse& response, const string& name) const;
  bool isLocal(const string& origin) const;
  bool isInputParameter(const string& name) const;
  Array<Parameter> parameters(const string& url) const;
  bool probe(const string& url, const string& origin, const ScanSettings& settings, ScanProgress& progress, HttpResponse& response, bool cors = false) const;

  bool sameResponse(const HttpResponse& first, const HttpResponse& second) const;
  bool comparable(const HttpResponse& response) const;
  bool confirmSql(const HttpResponse& baseline, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress) const;
  bool isHtml(const HttpResponse& response) const;
  size_t tagEnd(const string& html, size_t pos) const;
  bool containsMarkup(const string& html, const string& marker) const;

  void checkCors(ScanResult& page, const string& origin, const ScanSettings& settings, ScanProgress& progress);
  void checkSql(ScanResult& page, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress);
  void checkXss(ScanResult& page, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress);
  void checkRedirect(ScanResult& page, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress);

public:
  string manualXssUrl(const string& url, const string& name) const;
  void analyze(ScanResult& page, const string& origin, const ScanSettings& settings, ScanProgress& progress);
};

#endif
