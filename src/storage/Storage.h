#ifndef STORAGE_H
#define STORAGE_H

#include <libpq-fe.h>
#include <QFile>
#include <stdexcept>
#include <string>
#include "array.h"
#include "models/Target.h"
#include "models/ScanRecord.h"
#include "models/ScanResult.h"

using namespace std;

class SqlError : public runtime_error {
private:
  string state;

public:
  SqlError(const string& message, const string& state)
    : runtime_error(message), state(state) {}

  const string& getState() const {
    return state;
  }
};

class Storage {
private:
  PGconn* connection;
  char sessionKey[65] = {};

  void checkUnlocked() const;
  void checkTarget(const Target& target) const;
  string readQuery(const string& fileName) const;

  PGresult* executeQuery(const string& fileName, int count = 0, const char* const* params = nullptr) const;

  void executeCommand(const string& fileName, int count = 0, const char* const* params = nullptr) const;
  int insertRow(const string& fileName, int count, const char* const* params) const;

  string toHex(const string& value) const;
  string fromHex(const string& value) const;
  int hexDigit(char ch) const;

  string packHeaders(const Array<HttpHeader>& headers) const;
  Array<HttpHeader> unpackHeaders(const string& value) const;
  string readField(const string& value, size_t& pos) const;

  int saveScanRecord(const Target& target, const ScanSettings& settings, const ScanReport& report, const string& startedAt);
  int saveResponse(int scanId, const ScanResult& page);
  void saveFinding(int responseId, const Finding& finding);
  Array<Finding> loadFindings(int responseId) const;
  Array<ScanResult> loadResponses(int scanId) const;

public:
  explicit Storage(const string& connectionInfo);
  ~Storage();

  Storage(const Storage&) = delete;
  Storage& operator=(const Storage&) = delete;

  bool isConnected() const;
  void reconnect() { PQreset(connection); }
  string getError() const;

  bool hasPassphrase() const;
  bool createPassphrase(const string& password);
  bool verifyPassphrase(const string& password) const;
  bool unlock(const string& password);
  bool isUnlocked() const;
  void lock();

  int addTarget(const Target& target);
  Array<Target> loadTargets() const;
  void updateTarget(const Target& target);
  void deleteTarget(int id);

  int saveScan(const Target& target, const ScanSettings& settings, const ScanReport& report, const string& startedAt);
  Array<ScanRecord> loadHistory() const;
  ScanReport loadScan(int scanId) const;
};

#endif