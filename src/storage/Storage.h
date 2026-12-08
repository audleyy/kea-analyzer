#ifndef STORAGE_H
#define STORAGE_H

#include <postgresql/libpq-fe.h>
#include <string>

using namespace std;

class Storage {
private:
  PGconn* connection;

public:
  explicit Storage(const string& connectionInfo);
  ~Storage();

  Storage(const Storage&);
  Storage& operator=(const Storage&);

  bool isConnected() const;
  string getError() const;
};

#endif