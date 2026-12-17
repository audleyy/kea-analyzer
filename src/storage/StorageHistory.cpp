#include "Storage.h"

#include <charconv>
#include <cmath>

using namespace std;

string formatRequestTime(double seconds) {
  if (!isfinite(seconds) || seconds < 0) throw runtime_error("Некорректное время запроса");

  char buffer[64];
  to_chars_result result = to_chars(buffer, buffer + sizeof(buffer), seconds);
  if (result.ec != errc()) throw runtime_error("Не удалось записать время запроса");

  return string(buffer, result.ptr);
}

double parseRequestTime(const string& text) {
  double seconds = 0;
  const char* end = text.data() + text.size();
  from_chars_result result = from_chars(text.data(), end, seconds);

  if (result.ec != errc() || result.ptr != end || !isfinite(seconds) || seconds < 0) {
    throw runtime_error("Некорректное время запроса в истории");
  }

  return seconds;
}

void Storage::executeCommand(const string& fileName, int count, const char* const* params) const {
  PGresult* result = executeQuery(fileName, count, params);
  PQclear(result);
}

int Storage::insertRow(const string& fileName, int count, const char* const* params) const {
  PGresult* result = executeQuery(fileName, count, params);
  int id;

  try {
    if (PQntuples(result) != 1 || PQgetisnull(result, 0, 0)) {
      throw runtime_error("Не удалось получить идентификатор записи");
    }

    id = stoi(PQgetvalue(result, 0, 0));
  } catch (...) {
    PQclear(result);
    throw;
  }

  PQclear(result);

  return id;
}

string Storage::toHex(const string& value) const {
  string result;
  const char* digits = "0123456789abcdef";

  result.reserve(value.size() * 2);

  for (unsigned char ch : value) {
    result += digits[ch / 16];
    result += digits[ch % 16];
  }

  return result;
}

int Storage::hexDigit(char ch) const {
  if (ch >= '0' && ch <= '9') return ch - '0';
  if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
  if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;

  throw runtime_error("Некорректные данные хранилища");
}

string Storage::fromHex(const string& value) const {
  if (value.size() % 2 != 0) throw runtime_error("Некорректные данные хранилища");

  string result;
  result.reserve(value.size() / 2);

  for (size_t i = 0; i < value.size(); i += 2) {
    unsigned char ch = hexDigit(value[i]) * 16 + hexDigit(value[i + 1]);

    result += ch;
  }

  return result;
}

string Storage::packHeaders(const Array<HttpHeader>& headers) const {
  string result;

  for (size_t i = 0; i < headers.length(); i++) {
    const HttpHeader& header = headers.get(i);

    result += to_string(header.name.size()) + ":" + header.name;
    result += to_string(header.value.size()) + ":" + header.value;
  }

  return result;
}

string Storage::readField(const string& value, size_t& pos) const {
  size_t colon = value.find(':', pos);

  if (colon == string::npos || colon == pos) {
    throw runtime_error("Некорректный формат заголовков");
  }

  string number = value.substr(pos, colon - pos);

  if (number.find_first_not_of("0123456789") != string::npos) {
    throw runtime_error("Некорректная длина заголовка");
  }

  size_t length = stoul(number);
  pos = colon + 1;

  if (length > value.size() - pos) {
    throw runtime_error("Некорректная длина заголовка");
  }

  string field = value.substr(pos, length);
  pos += length;

  return field;
}

Array<HttpHeader> Storage::unpackHeaders(const string& value) const {
  Array<HttpHeader> headers;
  size_t pos = 0;

  while (pos < value.size()) {
    HttpHeader header;
    header.name = readField(value, pos);
    header.value = readField(value, pos);

    headers.pushBack(header);
  }

  return headers;
}

int Storage::saveScanRecord(const Target& target, const ScanSettings& settings, const ScanReport& report, const string& startedAt) {
  string targetId = to_string(target.id);
  string depth = to_string(settings.depth);
  string timeout = to_string(settings.timeout);
  string maxPages = to_string(settings.maxPages);
  string delay = to_string(settings.delay);
  string activeRequests = to_string(report.activeRequests);
  string error = toHex(report.error);

  string status = "completed";

  if (!report.error.empty()) status = "failed";
  else if (report.cancelled) status = "cancelled";

  const char* params[] = {
    targetId.c_str(), target.name.c_str(), target.url.c_str(), startedAt.c_str(),
    status.c_str(), depth.c_str(), timeout.c_str(), maxPages.c_str(), delay.c_str(),
    settings.active ? "true" : "false", activeRequests.c_str(), sessionKey, error.c_str()
  };

  return insertRow("addScan.sql", 13, params);
}

int Storage::saveResponse(int scanId, const ScanResult& page) {
  const HttpResponse& response = page.response;

  string id = to_string(scanId);
  string url = toHex(response.url);
  string code = to_string(response.statusCode);
  string time = formatRequestTime(response.requestTime);
  string contentType = toHex(response.contentType);
  string headers = toHex(packHeaders(response.headers));
  string body = toHex(response.body);
  string error = toHex(response.error);
  string depth = to_string(page.depth);

  const char* params[] = {
    id.c_str(), url.c_str(), response.scheme.c_str(), code.c_str(), time.c_str(),
    contentType.c_str(), headers.c_str(), body.c_str(), error.c_str(),
    response.truncated ? "true" : "false", response.tlsError ? "true" : "false",
    depth.c_str(), sessionKey
  };

  return insertRow("addResponse.sql", 13, params);
}

void Storage::saveFinding(int responseId, const Finding& finding) {
  string id = to_string(responseId);
  string category = toHex(finding.category);
  string title = toHex(finding.title);
  string evidence = toHex(finding.evidence);

  const char* params[] = {
    id.c_str(), category.c_str(), title.c_str(), evidence.c_str(),
    finding.method.c_str(), sessionKey
  };

  executeCommand("addFinding.sql", 6, params);
}

int Storage::saveScan(const Target& target, const ScanSettings& settings, const ScanReport& report, const string& startedAt) {
  checkUnlocked();
  checkTarget(target);

  if (target.id <= 0 || startedAt.empty()) throw runtime_error("Некорректные данные проверки");

  executeCommand("beginTransaction.sql");

  int scanId;

  try {
    scanId = saveScanRecord(target, settings, report, startedAt);

    for (size_t i = 0; i < report.pages.length(); i++) {
      const ScanResult& page = report.pages.get(i);
      int responseId = saveResponse(scanId, page);

      for (size_t j = 0; j < page.findings.length(); j++) {
        saveFinding(responseId, page.findings.get(j));
      }
    }

    executeCommand("commitTransaction.sql");
  } catch (...) {
    try {
      executeCommand("rollbackTransaction.sql");
    } catch (...) {
    }

    throw;
  }

  return scanId;
}

Array<ScanRecord> Storage::loadHistory() const {
  checkUnlocked();

  const char* params[] = {sessionKey};
  PGresult* result = executeQuery("loadHistory.sql", 1, params);

  Array<ScanRecord> records;

  try {
    for (int i = 0; i < PQntuples(result); i++) {
      ScanRecord record;

      record.id = stoi(PQgetvalue(result, i, 0));
      record.target.id = stoi(PQgetvalue(result, i, 1));
      record.target.name = PQgetvalue(result, i, 2);
      record.target.url = PQgetvalue(result, i, 3);

      record.startedAt = PQgetvalue(result, i, 4);
      record.finishedAt = PQgetvalue(result, i, 5);
      record.status = PQgetvalue(result, i, 6);

      record.settings.depth = stoi(PQgetvalue(result, i, 7));
      record.settings.timeout = stoi(PQgetvalue(result, i, 8));
      record.settings.maxPages = stoi(PQgetvalue(result, i, 9));
      record.settings.delay = stoi(PQgetvalue(result, i, 10));
      record.settings.active = string(PQgetvalue(result, i, 11)) == "t";

      record.activeRequests = stoi(PQgetvalue(result, i, 12));
      record.pages = stoi(PQgetvalue(result, i, 13));
      record.findings = stoi(PQgetvalue(result, i, 14));

      records.pushBack(record);
    }
  } catch (...) {
    PQclear(result);
    throw;
  }

  PQclear(result);

  return records;
}

Array<Finding> Storage::loadFindings(int responseId) const {
  string id = to_string(responseId);
  const char* params[] = {id.c_str(), sessionKey};

  PGresult* result = executeQuery("loadFindings.sql", 2, params);
  Array<Finding> findings;

  try {
    for (int i = 0; i < PQntuples(result); i++) {
      Finding finding;

      finding.category = fromHex(PQgetvalue(result, i, 0));
      finding.title = fromHex(PQgetvalue(result, i, 1));
      finding.evidence = fromHex(PQgetvalue(result, i, 2));
      finding.method = PQgetvalue(result, i, 3);

      findings.pushBack(finding);
    }
  } catch (...) {
    PQclear(result);
    throw;
  }

  PQclear(result);

  return findings;
}

Array<ScanResult> Storage::loadResponses(int scanId) const {
  string id = to_string(scanId);
  const char* params[] = {id.c_str(), sessionKey};

  PGresult* result = executeQuery("loadResponses.sql", 2, params);
  Array<ScanResult> pages;

  try {
    for (int i = 0; i < PQntuples(result); i++) {
      ScanResult page;
      HttpResponse& response = page.response;

      int responseId = stoi(PQgetvalue(result, i, 0));
      response.url = fromHex(PQgetvalue(result, i, 1));
      response.scheme = PQgetvalue(result, i, 2);
      response.statusCode = stol(PQgetvalue(result, i, 3));
      response.requestTime = parseRequestTime(PQgetvalue(result, i, 4));
      response.contentType = fromHex(PQgetvalue(result, i, 5));

      response.headers = unpackHeaders(fromHex(PQgetvalue(result, i, 6)));
      response.body = fromHex(PQgetvalue(result, i, 7));
      response.error = fromHex(PQgetvalue(result, i, 8));

      response.truncated = string(PQgetvalue(result, i, 9)) == "t";
      response.tlsError = string(PQgetvalue(result, i, 10)) == "t";
      page.depth = stoi(PQgetvalue(result, i, 11));

      page.findings = loadFindings(responseId);

      pages.pushBack(page);
    }
  } catch (...) {
    PQclear(result);
    throw;
  }

  PQclear(result);

  return pages;
}

ScanReport Storage::loadScan(int scanId) const {
  checkUnlocked();

  if (scanId <= 0) throw runtime_error("Некорректный идентификатор проверки");

  string id = to_string(scanId);
  const char* params[] = {id.c_str(), sessionKey};

  PGresult* result = executeQuery("loadScan.sql", 2, params);
  ScanReport report;

  try {
    if (PQntuples(result) != 1) throw runtime_error("Проверка не найдена");

    string status = PQgetvalue(result, 0, 0);

    report.cancelled = status == "cancelled";
    report.activeRequests = stoi(PQgetvalue(result, 0, 1));
    report.error = fromHex(PQgetvalue(result, 0, 2));

    if (status != "completed" && status != "cancelled" && report.error.empty()) {
      report.error = "Проверка завершилась с ошибкой";
    }
  } catch (...) {
    PQclear(result);
    throw;
  }

  PQclear(result);

  report.pages = loadResponses(scanId);

  return report;
}
