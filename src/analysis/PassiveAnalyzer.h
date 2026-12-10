#ifndef PASSIVEANALYZER_H
#define PASSIVEANALYZER_H

#include "models/HttpResponse.h"
#include "models/Finding.h"

using namespace std;

class PassiveAnalyzer {
private:
  string lower(string text);
  string trim(const string& text);
  bool hasDirective(const string& value, const string& name);
  void checkCookie(const string& value, bool https, Array<Finding>& findings);

public:
  Array<Finding> analyze(const HttpResponse& response);
  string databaseError(const HttpResponse& response);
};

#endif
