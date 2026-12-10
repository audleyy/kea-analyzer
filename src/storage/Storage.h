#ifndef STORAGE_H
#define STORAGE_H

#include <libpq-fe.h>
#include <QFile>
#include <stdexcept>
#include <string>
#include "array.h"
#include "models/Target.h"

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

public:
  explicit Storage(const string& connectionInfo);
  ~Storage();

  Storage(const Storage&) = delete;
  Storage& operator=(const Storage&) = delete;

  bool isConnected() const;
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
};

#endif