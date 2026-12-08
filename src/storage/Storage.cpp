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
  return connection != nullptr && PQstatus(connection) == CONNECTION_OK;
}

string Storage::getError() const {
  return PQerrorMessage(connection);
}

string Storage::readQuery(const string& fileName) const {
  QFile file(QString::fromStdString(":/sql/" + fileName));

  if (!file.open(QIODevice::ReadOnly)) {
    throw runtime_error("Не удалось открыть SQL-файл");
  }

  string query = file.readAll().toStdString();

  if (file.error() != QFileDevice::NoError || query.empty()) {
    throw runtime_error("Не удалось прочитать SQL-файл");
  }

  return query;
}

PGresult* Storage::executeQuery(const string& fileName, int count, const char* const* params) const {
  if (!isConnected()) {
    throw runtime_error("Нет соединения с PostgreSQL");
  }

  string query = readQuery(fileName);

  PGresult* result = PQexecParams(connection, query.c_str(), count, nullptr, params, nullptr, nullptr, 0);

  if (result == nullptr || (PQresultStatus(result) != PGRES_TUPLES_OK && PQresultStatus(result) != PGRES_COMMAND_OK)) {
    PQclear(result);

    throw runtime_error("Ошибка выполнения SQL-запроса");
  }

  return result;
}

bool Storage::hasPassphrase() const {
  PGresult* result = executeQuery("hasPassphrase.sql");

  bool exists = PQntuples(result) > 0;

  PQclear(result);

  return exists;
}

bool Storage::createPassphrase(const string& password) {
  if (password.empty() || password.find('\0') != string::npos) {
    return false;
  }

  const char* params[] = {password.c_str()};

  PGresult* result = executeQuery("createPassphrase.sql", 1, params);

  bool success = PQntuples(result) == 1;

  PQclear(result);

  return success;
}