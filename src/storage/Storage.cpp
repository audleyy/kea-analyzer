#include "Storage.h"

Storage::Storage(const string& connectionInfo) {
  connection = PQconnectdb(connectionInfo.c_str());
}

Storage::~Storage() {
  if (connection != nullptr) {
    PQfinish(connection);
  }
}

bool Storage::isConnected() const {
  return connection != nullptr &&
    PQstatus(connection) == CONNECTION_OK;
}

string Storage::getError() const {
  return PQerrorMessage(connection);
}