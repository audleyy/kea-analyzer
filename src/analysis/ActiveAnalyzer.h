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

  int budget = 0;

  string header(const HttpResponse& response, const string& name);
  bool isLocal(const string& origin);
  bool isInputParameter(const string& name);
  bool isPathParameter(const string& name);
  bool isRedirectParameter(const string& name);
  bool isUrlValue(const string& value);
  Array<Parameter> parameters(const string& url);
  string inject(const string& url, const Parameter& parameter, const string& value);
  bool probe(const string& url, const string& origin, const ScanSettings& settings, ScanProgress& progress, HttpResponse& response, const string& method = "GET", const string& originHeader = "", const string& host = "");
  bool repeat(const string& url, const string& origin, const ScanSettings& settings, ScanProgress& progress, const HttpResponse& expected, const string& method = "GET", const string& originHeader = "", const string& host = "");
  bool repeatRaw(const string& url, const string& origin, const ScanSettings& settings, ScanProgress& progress, const HttpResponse& expected);
  void add(ScanResult& page, const string& category, const string& title, const string& evidence);

  bool sameResponse(const HttpResponse& first, const HttpResponse& second);
  bool comparable(const HttpResponse& response);
  bool sqlPair(const HttpResponse& baseline, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress, const string& truthy, const string& falsy);
  string confirmSql(const HttpResponse& baseline, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress);
  bool confirmError(const HttpResponse& baseline, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress);

  string type(const HttpResponse& response);
  bool isHtml(const HttpResponse& response);
  bool isJson(const HttpResponse& response);
  size_t tagEnd(const string& html, size_t pos);
  bool containsMarkup(const string& html, const string& marker);
  bool reflected(const HttpResponse& baseline, const Parameter& parameter, const string& payload, const string& marker, const string& origin, const ScanSettings& settings, ScanProgress& progress);
  string unionPayload(size_t columns, const string& marker);

  bool externalLocation(const HttpResponse& response);
  bool isRedirectStatus(const HttpResponse& response);
  bool containsWord(const string& value, const string& word);
  bool passwdMarkers(const string& body);

  void checkCors(ScanResult& page, const string& origin, const ScanSettings& settings, ScanProgress& progress);
  void checkSql(ScanResult& page, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress);
  void checkXss(ScanResult& page, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress);
  void checkRedirect(ScanResult& page, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress);
  void checkTraversal(ScanResult& page, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress);
  void checkSsti(ScanResult& page, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress);
  void checkSsrf(ScanResult& page, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress);
  void checkMethods(ScanResult& page, const string& origin, const ScanSettings& settings, ScanProgress& progress);
  void checkHost(ScanResult& page, const string& origin, const ScanSettings& settings, ScanProgress& progress);

public:
  string manualXssUrl(const string& url, const string& name, const string& title);
  void analyze(ScanResult& page, const string& origin, const ScanSettings& settings, ScanProgress& progress);
};

#endif
