#ifndef STORAGE_H
#define STORAGE_H

#include <postgresql/libpq-fe.h>
#include <QFile>
#include <stdexcept>
#include <string>

using namespace std;

class Storage {
private:
  PGconn* connection;

  string readQuery(const string& fileName) const;

  PGresult* executeQuery(const string& fileName, int count = 0, const char* const* params = nullptr) const;

public:
  explicit Storage(const string& connectionInfo);
  ~Storage();

  Storage(const Storage&);
  Storage& operator=(const Storage&);

  bool isConnected() const;
  string getError() const;

  bool hasPassphrase() const;
  bool createPassphrase(const string& password);
};

#endif