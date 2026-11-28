#include "ScanEngine.h"
#include "network/HttpClient.h"
#include "analysis/PassiveAnalyzer.h"

using namespace std;

ScanResult ScanEngine::scan(const string& url, int timeout) {
  HttpClient client;
  PassiveAnalyzer analyzer;
  ScanResult result;

  result.response = client.get(url, timeout);
  result.findings = analyzer.analyze(result.response);

  return result;
}
